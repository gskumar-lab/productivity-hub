#include "remindersmodel.h"
#include "corepaths.h"
#include "notifier.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QProcess>
#include <QRegularExpression>
#include <QTemporaryFile>
#include <QThread>
#include <QTime>
#include <QVariantMap>
#include <algorithm>
#include <climits>
#include <csignal>
#include <sys/types.h>

RemindersModel::RemindersModel(CorePaths *paths, QObject *parent)
    : QObject(parent),
      m_paths(paths)
{
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, &RemindersModel::reload);
    m_refreshTimer.setInterval(1000);
    connect(&m_refreshTimer, &QTimer::timeout, this, &RemindersModel::tickCountdowns);

    if (m_paths) {
        connect(m_paths, &CorePaths::pathsChanged, this, &RemindersModel::reload);
        reload();
    }
}

bool RemindersModel::isPidAlive(qint64 pid)
{
    if (pid <= 0)
        return false;
    if (::kill(static_cast<pid_t>(pid), 0) != 0)
        return false;

    // Inspect /proc/<pid>/comm if available on Linux so PID reuse does not fool us.
    QFile comm(QStringLiteral("/proc/%1/comm").arg(pid));
    if (comm.open(QIODevice::ReadOnly)) {
        const QString name = QString::fromUtf8(comm.readAll()).trimmed();
        const QString selfComm = QFileInfo(QCoreApplication::applicationFilePath()).fileName().left(15);
        if ((!selfComm.isEmpty() && name == selfComm)
            || name.contains(QStringLiteral("productivity-hu"))
            || name.contains(QStringLiteral("bash"))
            || name.contains(QStringLiteral("sleep"))) {
            return true;
        }
        return false;
    }
    return true;
}

QString RemindersModel::formatRemaining(qint64 secs)
{
    const qint64 rem = qMax<qint64>(0, secs);
    const qint64 h = rem / 3600;
    const qint64 m = (rem % 3600) / 60;
    const qint64 s = rem % 60;
    QString out;
    if (h > 0)
        out += QStringLiteral("%1h ").arg(h);
    if (m > 0)
        out += QStringLiteral("%1m ").arg(m);
    out += QStringLiteral("%1s").arg(s);
    return out;
}

static QTime parseClockString(const QString &raw)
{
    QString clean = raw.trimmed().toLower();
    clean.remove(QLatin1Char(' '));
    QTime t = QTime::fromString(clean, QStringLiteral("H:mm"));
    if (!t.isValid()) t = QTime::fromString(clean, QStringLiteral("HH:mm"));
    if (!t.isValid()) t = QTime::fromString(clean, QStringLiteral("H:mm:ss"));
    if (!t.isValid()) t = QLocale::c().toTime(clean, QStringLiteral("h:mmap"));
    if (!t.isValid()) t = QLocale::c().toTime(clean, QStringLiteral("hap"));
    return t;
}

bool RemindersModel::parseReminderTime(const QString &rawInput, int *secsOut, QString *labelOut,
                                       const QDateTime &now, QString *recurrenceOut)
{
    if (secsOut) *secsOut = 0;
    if (labelOut) labelOut->clear();
    if (recurrenceOut) recurrenceOut->clear();

    const QString trimmed = rawInput.trimmed();
    if (trimmed.isEmpty())
        return false;

    const QString lowerTrimmed = trimmed.toLower();

    // Recurring interval: "every 30m", "every 1h", "every 45s"
    static const QRegularExpression everyRe(QStringLiteral("^every\\s+(\\d+)\\s*([smh])$"));
    const auto evm = everyRe.match(lowerTrimmed);
    if (evm.hasMatch()) {
        int subSecs = 0;
        QString subLabel;
        if (!parseReminderTime(evm.captured(1) + evm.captured(2), &subSecs, &subLabel, now, nullptr) || subSecs <= 0)
            return false;
        if (secsOut) *secsOut = subSecs;
        if (labelOut) *labelOut = QStringLiteral("every %1").arg(subLabel);
        if (recurrenceOut) *recurrenceOut = QStringLiteral("every %1").arg(subLabel);
        return true;
    }

    // Recurring daily / weekdays: "daily 09:00", "daily 9am", "weekdays 18:00"
    static const QRegularExpression dailyRe(QStringLiteral("^(daily|weekdays)\\s+(.+)$"));
    const auto dm = dailyRe.match(lowerTrimmed);
    if (dm.hasMatch()) {
        const QString kind = dm.captured(1);
        const QTime targetTime = parseClockString(dm.captured(2));
        if (!targetTime.isValid())
            return false;
        QDate d = now.date();
        QDateTime target(d, targetTime);
        if (now.secsTo(target) <= 0)
            target = target.addDays(1);
        if (kind == QStringLiteral("weekdays")) {
            while (target.date().dayOfWeek() > 5)
                target = target.addDays(1);
        }
        const qint64 diff = now.secsTo(target);
        if (diff <= 0 || diff > INT_MAX)
            return false;
        if (secsOut) *secsOut = static_cast<int>(diff);
        const QString hhmm = targetTime.toString(QStringLiteral("HH:mm"));
        if (labelOut) *labelOut = QStringLiteral("%1 %2").arg(kind, hhmm);
        if (recurrenceOut) *recurrenceOut = QStringLiteral("%1 %2").arg(kind, hhmm);
        return true;
    }

    // Relative day + time: "today 18:00", "tomorrow 9am", "tomorrow 14:30"
    static const QRegularExpression relDayRe(QStringLiteral("^(today|tomorrow)(?:\\s+(.+))?$"));
    const auto rdm = relDayRe.match(lowerTrimmed);
    if (rdm.hasMatch()) {
        const QString dayWord = rdm.captured(1);
        const QString timePart = rdm.captured(2).trimmed();
        const QTime targetTime = timePart.isEmpty() ? QTime(9, 0) : parseClockString(timePart);
        if (!targetTime.isValid())
            return false;
        QDate targetDate = now.date();
        if (dayWord == QStringLiteral("tomorrow"))
            targetDate = targetDate.addDays(1);
        const QDateTime target(targetDate, targetTime);
        const qint64 diff = now.secsTo(target);
        if (diff <= 0 || diff > INT_MAX)
            return false;
        if (secsOut) *secsOut = static_cast<int>(diff);
        if (labelOut) *labelOut = QStringLiteral("%1 %2").arg(dayWord, targetTime.toString(QStringLiteral("HH:mm")));
        return true;
    }

    // Explicit date (+ optional time): "2026-12-20 14:30", "2026-12-20 2:30pm", "2026-12-20"
    static const QRegularExpression isoDateTimeRe(QStringLiteral("^(\\d{4}-\\d{2}-\\d{2})(?:\\s+(.+))?$"));
    const auto idm = isoDateTimeRe.match(lowerTrimmed);
    if (idm.hasMatch()) {
        const QDate d = QDate::fromString(idm.captured(1), QStringLiteral("yyyy-MM-dd"));
        if (!d.isValid())
            return false;
        const QString timePart = idm.captured(2).trimmed();
        const QTime targetTime = timePart.isEmpty() ? QTime(9, 0) : parseClockString(timePart);
        if (!targetTime.isValid())
            return false;
        const QDateTime target(d, targetTime);
        const qint64 diff = now.secsTo(target);
        if (diff <= 0 || diff > INT_MAX)
            return false;
        if (secsOut) *secsOut = static_cast<int>(diff);
        if (labelOut) *labelOut = target.toString(QStringLiteral("yyyy-MM-dd HH:mm"));
        return true;
    }

    QString clean = trimmed;
    clean.remove(QLatin1Char(' '));
    clean = clean.toLower();

    static const QRegularExpression bareMinRe(QStringLiteral("^(\\d+)$"));
    const auto bm = bareMinRe.match(clean);
    if (bm.hasMatch()) {
        bool ok = false;
        const qint64 num = bm.captured(1).toLongLong(&ok);
        if (!ok || num <= 0 || num > INT_MAX / 60)
            return false;
        if (secsOut) *secsOut = static_cast<int>(num * 60);
        if (labelOut) *labelOut = QStringLiteral("%1m").arg(num);
        return true;
    }

    static const QRegularExpression unitRe(QStringLiteral("^(\\d+)([smh])$"));
    const auto um = unitRe.match(clean);
    if (um.hasMatch()) {
        bool ok = false;
        const qint64 num = um.captured(1).toLongLong(&ok);
        const QString unit = um.captured(2);
        int mult = 60;
        if (unit == QStringLiteral("s")) mult = 1;
        else if (unit == QStringLiteral("h")) mult = 3600;
        if (!ok || num <= 0 || num > INT_MAX / mult)
            return false;
        if (secsOut) *secsOut = static_cast<int>(num * mult);
        if (labelOut) *labelOut = QStringLiteral("%1%2").arg(num).arg(unit);
        return true;
    }

    // Wall-clock time (e.g. 14:30, 14:30:00, 2:30pm, 2pm)
    const QTime targetTime = parseClockString(clean);
    if (targetTime.isValid()) {
        QDateTime target(now.date(), targetTime);
        qint64 diff = now.secsTo(target);
        if (diff <= 0)
            diff += 86400;
        if (secsOut) *secsOut = static_cast<int>(diff);
        if (labelOut) *labelOut = trimmed;
        return true;
    }

    return false;
}

QString RemindersModel::formatFireAt(qint64 targetEpoch)
{
    const QDateTime dt = QDateTime::fromSecsSinceEpoch(targetEpoch);
    const QDate today = QDate::currentDate();
    if (dt.date() == today)
        return dt.toString(QStringLiteral("HH:mm"));
    if (dt.date() == today.addDays(1))
        return tr("Tomorrow %1").arg(dt.toString(QStringLiteral("HH:mm")));
    return dt.toString(QStringLiteral("MMM d HH:mm"));
}

void RemindersModel::appendHistoryToDir(const QString &remindersDir, const QString &message,
                                        qint64 firedAtEpoch, const QString &status,
                                        const QString &recurrence)
{
    if (remindersDir.isEmpty() || message.isEmpty())
        return;

    const QString histPath = remindersDir + QStringLiteral("/history.json");
    QJsonArray arr;
    QFile f(histPath);
    if (f.open(QIODevice::ReadOnly)) {
        const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
        if (doc.isArray())
            arr = doc.array();
        f.close();
    }

    QJsonObject obj;
    obj.insert(QStringLiteral("message"), message);
    obj.insert(QStringLiteral("firedAt"), firedAtEpoch);
    obj.insert(QStringLiteral("status"), status);
    if (!recurrence.isEmpty())
        obj.insert(QStringLiteral("recurrence"), recurrence);
    arr.prepend(obj);

    while (arr.size() > 50)
        arr.removeLast();

    CorePaths::writeFileAtomically(histPath, QJsonDocument(arr).toJson(QJsonDocument::Compact));
}

int RemindersModel::missedCount() const
{
    int count = 0;
    for (const QVariant &v : m_history) {
        if (v.toMap().value(QStringLiteral("status")).toString() == QStringLiteral("missed"))
            ++count;
    }
    return count;
}

void RemindersModel::loadHistory()
{
    if (!m_paths)
        return;
    const QString histPath = m_paths->remindersDir() + QStringLiteral("/history.json");
    QVariantList list;
    QFile f(histPath);
    if (f.open(QIODevice::ReadOnly)) {
        const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
        if (doc.isArray()) {
            const QJsonArray arr = doc.array();
            for (const QJsonValue &val : arr) {
                const QJsonObject obj = val.toObject();
                const qint64 firedAt = obj.value(QStringLiteral("firedAt")).toInteger();
                QVariantMap m;
                m.insert(QStringLiteral("message"), obj.value(QStringLiteral("message")).toString());
                m.insert(QStringLiteral("firedAt"), firedAt);
                m.insert(QStringLiteral("firedAtText"),
                         QDateTime::fromSecsSinceEpoch(firedAt).toString(QStringLiteral("MMM d, HH:mm")));
                m.insert(QStringLiteral("status"), obj.value(QStringLiteral("status")).toString());
                m.insert(QStringLiteral("recurrence"), obj.value(QStringLiteral("recurrence")).toString());
                list << m;
            }
        }
        f.close();
    }
    m_history = list;
    emit historyChanged();
}

void RemindersModel::saveHistory(const QVariantList &entries) const
{
    if (!m_paths)
        return;
    QJsonArray arr;
    for (const QVariant &v : entries) {
        const QVariantMap m = v.toMap();
        QJsonObject obj;
        obj.insert(QStringLiteral("message"), m.value(QStringLiteral("message")).toString());
        obj.insert(QStringLiteral("firedAt"), m.value(QStringLiteral("firedAt")).toLongLong());
        obj.insert(QStringLiteral("status"), m.value(QStringLiteral("status")).toString());
        const QString rec = m.value(QStringLiteral("recurrence")).toString();
        if (!rec.isEmpty())
            obj.insert(QStringLiteral("recurrence"), rec);
        arr.append(obj);
    }
    CorePaths::writeFileAtomically(m_paths->remindersDir() + QStringLiteral("/history.json"),
                                   QJsonDocument(arr).toJson(QJsonDocument::Compact));
}

static QByteArray formatJobPayload(qint64 startEpoch, qint64 secs, qint64 pid,
                                   const QString &msg, const QString &rec, const QString &kind)
{
    QString payload = QStringLiteral("%1\n%2\n%3\n%4\n").arg(startEpoch).arg(secs).arg(pid).arg(msg);
    if (!rec.isEmpty() || !kind.isEmpty()) {
        payload += rec + QLatin1Char('\n');
        if (!kind.isEmpty())
            payload += kind + QLatin1Char('\n');
    }
    return payload.toUtf8();
}

void RemindersModel::rebuildRemindersList(qint64 nowEpoch)
{
    m_reminders.clear();
    for (const Job &job : m_jobs) {
        const qint64 targetEpoch = job.startEpoch + job.secs;
        const qint64 remaining = qMax<qint64>(0, targetEpoch - nowEpoch);
        QVariantMap m;
        m.insert(QStringLiteral("id"), job.id);
        m.insert(QStringLiteral("remainingSecs"), remaining);
        m.insert(QStringLiteral("remainingText"), formatRemaining(remaining));
        m.insert(QStringLiteral("targetEpoch"), targetEpoch);
        m.insert(QStringLiteral("fireAtText"), formatFireAt(targetEpoch));
        m.insert(QStringLiteral("fireAtIso"),
                 QDateTime::fromSecsSinceEpoch(targetEpoch).toString(QStringLiteral("yyyy-MM-dd HH:mm")));
        m.insert(QStringLiteral("message"), job.message);
        m.insert(QStringLiteral("recurrence"), job.recurrence);
        m.insert(QStringLiteral("kind"), job.kind);
        m.insert(QStringLiteral("pid"), job.pid);
        m_reminders << m;
    }
    emit remindersChanged();
}

QVariantMap RemindersModel::reminderLive(int id) const
{
    const qint64 nowEpoch = QDateTime::currentSecsSinceEpoch();
    for (const Job &job : m_jobs) {
        if (job.id == id) {
            const qint64 targetEpoch = job.startEpoch + job.secs;
            const qint64 remaining = qMax<qint64>(0, targetEpoch - nowEpoch);
            QVariantMap m;
            m.insert(QStringLiteral("remainingText"), formatRemaining(remaining));
            m.insert(QStringLiteral("fireAtText"), formatFireAt(targetEpoch));
            return m;
        }
    }
    return {};
}

void RemindersModel::tickCountdowns()
{
    if (m_jobs.isEmpty()) {
        m_refreshTimer.stop();
        return;
    }
    ++m_tick;
    emit tickUpdated();
}

void RemindersModel::reload()
{
    if (!m_paths)
        return;

    m_paths->ensureDirectories();
    const QString dirPath = m_paths->remindersDir();
    if (!m_watcher.directories().contains(dirPath)) {
        if (!m_watcher.directories().isEmpty())
            m_watcher.removePaths(m_watcher.directories());
        m_watcher.addPath(dirPath);
    }

    const QHash<QString, Job> previousJobs = m_lastSeenJobs;
    m_jobs.clear();

    QDir dir(dirPath);
    const QStringList files = dir.entryList({QStringLiteral("*.job")}, QDir::Files, QDir::Name);
    const qint64 nowEpoch = QDateTime::currentSecsSinceEpoch();
    QHash<QString, Job> currentJobs;
    bool historyDirty = false;

    for (const QString &fileName : files) {
        const QString fullPath = dir.filePath(fileName);
        QFile f(fullPath);
        if (!f.open(QIODevice::ReadOnly | QIODevice::Text))
            continue;
        const QString startStr = QString::fromUtf8(f.readLine()).trimmed();
        const QString secsStr = QString::fromUtf8(f.readLine()).trimmed();
        const QString pidStr = QString::fromUtf8(f.readLine()).trimmed();
        const QString msg = QString::fromUtf8(f.readLine()).trimmed();
        const QString rec = f.atEnd() ? QString() : QString::fromUtf8(f.readLine()).trimmed();
        const QString kind = f.atEnd() ? QString() : QString::fromUtf8(f.readLine()).trimmed();
        f.close();

        bool okStart = false, okSecs = false, okPid = false;
        const qint64 startEpoch = startStr.toLongLong(&okStart);
        const qint64 secs = secsStr.toLongLong(&okSecs);
        const qint64 pid = pidStr.toLongLong(&okPid);

        if (!okStart || !okSecs || !okPid || secs <= 0 || msg.isEmpty()) {
            QFile::remove(fullPath);
            continue;
        }

        const qint64 targetEpoch = startEpoch + secs;
        const bool startingUp = (pid == 0 && (nowEpoch - startEpoch) >= 0 && (nowEpoch - startEpoch) < 10);
        qint64 effectivePid = pid;

        if (!startingUp && !isPidAlive(pid)) {
            if (targetEpoch > nowEpoch) {
                // Future reminder whose worker died (e.g. reboot): re-spawn worker transparently.
                const QString exe = QCoreApplication::applicationFilePath();
                qint64 newPid = 0;
                if (QProcess::startDetached(exe, {QStringLiteral("--reminder-worker"), fullPath},
                                            QString(), &newPid) && newPid > 0) {
                    effectivePid = newPid;
                    CorePaths::writeFileAtomically(
                        fullPath, formatJobPayload(startEpoch, secs, newPid, msg, rec, kind));
                } else {
                    continue;
                }
            } else {
                QFile::remove(fullPath);
                appendHistoryToDir(dirPath, msg, targetEpoch, QStringLiteral("missed"), rec);
                historyDirty = true;
                continue;
            }
        }

        Job job{0, fullPath, startEpoch, secs, effectivePid, msg, rec, kind};
        m_jobs << job;
        currentJobs.insert(fullPath, job);
    }

    // Sort active reminders by soonest target time first.
    std::sort(m_jobs.begin(), m_jobs.end(), [](const Job &a, const Job &b) {
        return (a.startEpoch + a.secs) < (b.startEpoch + b.secs);
    });
    for (int i = 0; i < m_jobs.size(); ++i)
        m_jobs[i].id = i + 1;

    // Detect reminders that fired and were removed by their worker while UI was open.
    for (auto it = previousJobs.constBegin(); it != previousJobs.constEnd(); ++it) {
        if (!currentJobs.contains(it.key())) {
            const Job &old = it.value();
            if (old.startEpoch + old.secs <= nowEpoch + 2) {
                emit reminderFired(old.message);
                historyDirty = true;
            }
        }
    }
    m_lastSeenJobs = currentJobs;

    if (m_jobs.isEmpty())
        m_refreshTimer.stop();
    else if (!m_refreshTimer.isActive())
        m_refreshTimer.start();

    rebuildRemindersList(nowEpoch);
    if (historyDirty || m_history.isEmpty())
        loadHistory();
}

bool RemindersModel::addReminder(const QString &timeExpr, const QString &message, const QString &kind)
{
    if (!m_paths)
        return false;

    const QString trimmedTime = timeExpr.trimmed();
    // Support k<id> cancellation shortcut from prod-reminders
    static const QRegularExpression killShortcut(QStringLiteral("^k(\\d+)$"),
                                                 QRegularExpression::CaseInsensitiveOption);
    const auto km = killShortcut.match(trimmedTime);
    if (km.hasMatch())
        return cancelReminder(km.captured(1).toInt());

    int secs = 0;
    QString label;
    QString recurrence;
    if (!parseReminderTime(trimmedTime, &secs, &label, QDateTime::currentDateTime(), &recurrence) || secs <= 0) {
        static const QRegularExpression isoCheck(QStringLiteral("^(\\d{4}-\\d{2}-\\d{2})(?:\\s+(.+))?$"));
        const auto m = isoCheck.match(trimmedTime.toLower());
        if (m.hasMatch()) {
            const QDate d = QDate::fromString(m.captured(1), QStringLiteral("yyyy-MM-dd"));
            const QTime t = m.captured(2).trimmed().isEmpty() ? QTime(9, 0) : parseClockString(m.captured(2));
            if (d.isValid() && t.isValid() && QDateTime(d, t) <= QDateTime::currentDateTime()) {
                emit errorOccurred(tr("Reminder time '%1' is in the past.").arg(trimmedTime));
                return false;
            }
        }
        emit errorOccurred(tr("Invalid time format: '%1'").arg(trimmedTime));
        return false;
    }

    QString cleanMsg = message.trimmed();
    cleanMsg.replace(QLatin1Char('\r'), QString());
    cleanMsg.replace(QLatin1Char('\n'), QStringLiteral(" - "));
    if (cleanMsg.isEmpty()) {
        emit errorOccurred(tr("Reminder message cannot be empty."));
        return false;
    }

    m_paths->ensureDirectories();
    QTemporaryFile tmp(m_paths->remindersDir() + QStringLiteral("/reminder_XXXXXX.job"));
    tmp.setAutoRemove(false);
    if (!tmp.open()) {
        emit errorOccurred(tr("Failed to create reminder job file."));
        return false;
    }
    const QString jobPath = tmp.fileName();
    tmp.close();

    const qint64 nowEpoch = QDateTime::currentSecsSinceEpoch();
    qint64 childPid = 0;
    const QString exe = QCoreApplication::applicationFilePath();

    const QString cleanKind = kind.trimmed().toLower();
    // Pre-write job file with 0 PID placeholder before spawn so short-lived CLI callers
    // don't race with reload() before the detached worker writes its own PID.
    CorePaths::writeFileAtomically(jobPath, formatJobPayload(nowEpoch, secs, 0, cleanMsg, recurrence, cleanKind));

    if (!QProcess::startDetached(exe, {QStringLiteral("--reminder-worker"), jobPath},
                                 QString(), &childPid)) {
        QFile::remove(jobPath);
        emit errorOccurred(tr("Failed to launch reminder background worker."));
        return false;
    }

    if (childPid > 0) {
        CorePaths::writeFileAtomically(
            jobPath, formatJobPayload(nowEpoch, secs, childPid, cleanMsg, recurrence, cleanKind));
    }

    m_paths->logEvent(QStringLiteral("Reminder set (%1): %2").arg(label, cleanMsg));
    Notifier::send(tr("Reminder Set"), tr("In %1: %2").arg(label, cleanMsg),
                   QStringLiteral("normal"), 3000);
    emit notice(tr("Reminder set for %1.").arg(label));
    reload();
    return true;
}

bool RemindersModel::cancelReminder(int id)
{
    for (const Job &job : m_jobs) {
        if (job.id == id) {
            m_lastSeenJobs.remove(job.filePath);
            if (job.pid > 0)
                ::kill(static_cast<pid_t>(job.pid), SIGTERM);
            QFile::remove(job.filePath);
            if (m_paths)
                m_paths->logEvent(QStringLiteral("Cancelled reminder [%1]: %2").arg(id).arg(job.message));
            Notifier::send(tr("Reminder Cancelled"),
                           tr("Cancelled: %1").arg(job.message),
                           QStringLiteral("normal"), 2500);
            emit notice(tr("Cancelled reminder [%1].").arg(id));
            reload();
            return true;
        }
    }
    emit errorOccurred(tr("Invalid reminder ID: %1").arg(id));
    return false;
}

bool RemindersModel::extendReminder(int id, int minutes)
{
    if (!m_paths || minutes <= 0)
        return false;

    for (const Job &job : m_jobs) {
        if (job.id == id) {
            const qint64 nowEpoch = QDateTime::currentSecsSinceEpoch();
            const qint64 baseTarget = qMax(nowEpoch, job.startEpoch + job.secs);
            const qint64 newTarget = baseTarget + static_cast<qint64>(minutes) * 60;
            const qint64 newSecs = qMax<qint64>(1, newTarget - nowEpoch);

            m_lastSeenJobs.remove(job.filePath);
            if (job.pid > 0)
                ::kill(static_cast<pid_t>(job.pid), SIGTERM);

            CorePaths::writeFileAtomically(
                job.filePath,
                formatJobPayload(nowEpoch, newSecs, 0, job.message, job.recurrence, job.kind));

            qint64 newPid = 0;
            const QString exe = QCoreApplication::applicationFilePath();
            if (!QProcess::startDetached(exe, {QStringLiteral("--reminder-worker"), job.filePath},
                                         QString(), &newPid)) {
                emit errorOccurred(tr("Failed to reschedule reminder worker."));
                return false;
            }
            if (newPid > 0) {
                CorePaths::writeFileAtomically(
                    job.filePath,
                    formatJobPayload(nowEpoch, newSecs, newPid, job.message, job.recurrence, job.kind));
            }

            emit notice(tr("Extended reminder [%1] by %2m (fires at %3).")
                            .arg(id).arg(minutes).arg(formatFireAt(newTarget)));
            reload();
            return true;
        }
    }
    emit errorOccurred(tr("Invalid reminder ID: %1").arg(id));
    return false;
}

bool RemindersModel::updateReminder(int id, const QString &timeExpr, const QString &message)
{
    if (!m_paths)
        return false;

    int secs = 0;
    QString label;
    if (!parseReminderTime(timeExpr, &secs, &label) || secs <= 0) {
        emit errorOccurred(tr("Invalid time format: '%1'").arg(timeExpr.trimmed()));
        return false;
    }

    QString cleanMsg = message.trimmed();
    cleanMsg.replace(QLatin1Char('\r'), QString());
    cleanMsg.replace(QLatin1Char('\n'), QStringLiteral(" - "));
    if (cleanMsg.isEmpty()) {
        emit errorOccurred(tr("Reminder message cannot be empty."));
        return false;
    }

    QString preservedKind;
    for (const Job &job : m_jobs) {
        if (job.id == id) {
            preservedKind = job.kind;
            m_lastSeenJobs.remove(job.filePath);
            if (job.pid > 0)
                ::kill(static_cast<pid_t>(job.pid), SIGTERM);
            QFile::remove(job.filePath);
            break;
        }
    }
    return addReminder(timeExpr, cleanMsg, preservedKind);
}

QVariantMap RemindersModel::taskReminderStatus(const QString &taskRaw) const
{
    QVariantMap out;
    out.insert(QStringLiteral("active"), false);
    const QString cleanedRaw = taskRaw.trimmed();
    if (cleanedRaw.isEmpty())
        return out;

    static const QRegularExpression prefixRe(QStringLiteral("^(?:\\([A-Z]\\)\\s+)?(?:\\d{4}-\\d{2}-\\d{2}\\s+)?"));
    QString stripped = cleanedRaw;
    stripped.remove(prefixRe);
    stripped = stripped.trimmed();

    const qint64 nowEpoch = QDateTime::currentSecsSinceEpoch();
    for (const Job &job : m_jobs) {
        if (job.kind != QStringLiteral("task"))
            continue;
        if (job.message == cleanedRaw || (!stripped.isEmpty() && (job.message == stripped || stripped.startsWith(job.message)))) {
            const qint64 targetEpoch = job.startEpoch + job.secs;
            const qint64 remaining = qMax<qint64>(0, targetEpoch - nowEpoch);
            out.insert(QStringLiteral("active"), true);
            out.insert(QStringLiteral("id"), job.id);
            out.insert(QStringLiteral("remainingText"), formatRemaining(remaining));
            out.insert(QStringLiteral("fireAtText"), formatFireAt(targetEpoch));
            return out;
        }
    }
    return out;
}

bool RemindersModel::rerunHistory(int index)
{
    if (index < 0 || index >= m_history.size())
        return false;
    const QVariantMap m = m_history.at(index).toMap();
    const QString msg = m.value(QStringLiteral("message")).toString();
    const QString rec = m.value(QStringLiteral("recurrence")).toString();
    return addReminder(rec.isEmpty() ? QStringLiteral("10m") : rec, msg);
}

void RemindersModel::clearHistory()
{
    m_history.clear();
    if (m_paths)
        QFile::remove(m_paths->remindersDir() + QStringLiteral("/history.json"));
    emit historyChanged();
}

void RemindersModel::acknowledgeMissed()
{
    bool changed = false;
    for (int i = 0; i < m_history.size(); ++i) {
        QVariantMap m = m_history.at(i).toMap();
        if (m.value(QStringLiteral("status")).toString() == QStringLiteral("missed")) {
            m.insert(QStringLiteral("status"), QStringLiteral("acknowledged"));
            m_history[i] = m;
            changed = true;
        }
    }
    if (changed) {
        saveHistory(m_history);
        emit historyChanged();
    }
}

QStringList RemindersModel::listLines() const
{
    QStringList lines;
    for (const QVariant &v : m_reminders) {
        const QVariantMap m = v.toMap();
        lines << QStringLiteral("[%1] ⏳ %2 left — %3")
                     .arg(m.value(QStringLiteral("id")).toInt())
                     .arg(m.value(QStringLiteral("remainingText")).toString(),
                          m.value(QStringLiteral("message")).toString());
    }
    return lines;
}

bool RemindersModel::notifySummary(bool interactiveAction) const
{
    const QStringList lines = listLines();
    if (lines.isEmpty())
        return false;

    const QString body = lines.join(QLatin1Char('\n'));
    const QString title = tr("Active Reminders (%1)").arg(lines.size());
    if (!interactiveAction)
        return Notifier::send(title, body, QStringLiteral("normal"), 0, QStringLiteral("alarm-clock"));

    const QString act = Notifier::sendWithActions(
        title, body,
        {{QStringLiteral("open"), tr("Open Menu")},
         {QStringLiteral("dismiss"), tr("Dismiss")}},
        QStringLiteral("normal"), 0, QStringLiteral("alarm-clock"));
    return act == QStringLiteral("open");
}

int RemindersModel::runWorker(const QString &jobFilePath)
{
    QFile f(jobFilePath);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text))
        return 1;
    const QString startStr = QString::fromUtf8(f.readLine()).trimmed();
    const QString secsStr = QString::fromUtf8(f.readLine()).trimmed();
    f.readLine(); // skip old pid
    const QString msg = QString::fromUtf8(f.readLine()).trimmed();
    const QString rec = f.atEnd() ? QString() : QString::fromUtf8(f.readLine()).trimmed();
    const QString kind = f.atEnd() ? QString() : QString::fromUtf8(f.readLine()).trimmed();
    f.close();

    qint64 startEpoch = startStr.toLongLong();
    qint64 secs = secsStr.toLongLong();
    if (secs <= 0 || msg.isEmpty()) {
        QFile::remove(jobFilePath);
        return 1;
    }

    const qint64 selfPid = QCoreApplication::applicationPid();
    auto writeJob = [&]() {
        CorePaths::writeFileAtomically(
            jobFilePath, formatJobPayload(startEpoch, secs, selfPid, msg, rec, kind));
    };
    writeJob();

    while (true) {
        const qint64 targetEpoch = startEpoch + secs;
        while (true) {
            const qint64 rem = targetEpoch - QDateTime::currentSecsSinceEpoch();
            if (rem <= 0)
                break;
            if (!QFileInfo::exists(jobFilePath))
                return 0;
            const unsigned long sleepSecs =
                (rem > 60) ? static_cast<unsigned long>(qMin<qint64>(rem - 30, 30)) : 1;
            QThread::sleep(sleepSecs);
        }

        if (!QFileInfo::exists(jobFilePath))
            return 0;

        appendHistoryToDir(QFileInfo(jobFilePath).dir().absolutePath(),
                           msg,
                           QDateTime::currentSecsSinceEpoch(),
                           QStringLiteral("fired"),
                           rec);

        Notifier::playSound();
        const QString action = Notifier::sendWithActions(
            QStringLiteral("🔔 Reminder"),
            msg,
            {{QStringLiteral("snooze"), QStringLiteral("Snooze 10m")},
             {QStringLiteral("dismiss"), QStringLiteral("Dismiss")}},
            QStringLiteral("critical"),
            0,
            QStringLiteral("alarm-clock-triggered"));

        if (action == QStringLiteral("snooze")) {
            if (!QFileInfo::exists(jobFilePath))
                break;
            startEpoch = QDateTime::currentSecsSinceEpoch();
            secs = 600;
            writeJob();
            continue;
        }
        if (!rec.isEmpty() && QFileInfo::exists(jobFilePath)) {
            int nextSecs = 0;
            if (parseReminderTime(rec, &nextSecs, nullptr, QDateTime::currentDateTime(), nullptr) && nextSecs > 0) {
                startEpoch = QDateTime::currentSecsSinceEpoch();
                secs = nextSecs;
                writeJob();
                continue;
            }
        }
        break;
    }

    QFile::remove(jobFilePath);
    return 0;
}
