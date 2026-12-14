#include "remindersmodel.h"
#include "corepaths.h"
#include "notifier.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLocale>
#include <QProcess>
#include <QRegularExpression>
#include <QTemporaryFile>
#include <QThread>
#include <QTime>
#include <QVariantMap>
#include <climits>
#include <csignal>
#include <sys/types.h>

RemindersModel::RemindersModel(CorePaths *paths, QObject *parent)
    : QObject(parent),
      m_paths(paths)
{
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, &RemindersModel::reload);
    m_refreshTimer.setInterval(1000);
    connect(&m_refreshTimer, &QTimer::timeout, this, &RemindersModel::reload);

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

bool RemindersModel::parseReminderTime(const QString &rawInput, int *secsOut, QString *labelOut,
                                       const QDateTime &now)
{
    if (secsOut) *secsOut = 0;
    if (labelOut) labelOut->clear();

    const QString trimmed = rawInput.trimmed();
    if (trimmed.isEmpty())
        return false;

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
    QTime targetTime = QTime::fromString(clean, QStringLiteral("H:mm"));
    if (!targetTime.isValid()) targetTime = QTime::fromString(clean, QStringLiteral("HH:mm"));
    if (!targetTime.isValid()) targetTime = QTime::fromString(clean, QStringLiteral("H:mm:ss"));
    if (!targetTime.isValid()) targetTime = QLocale::c().toTime(clean, QStringLiteral("h:mmap"));
    if (!targetTime.isValid()) targetTime = QLocale::c().toTime(clean, QStringLiteral("hap"));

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

    m_jobs.clear();
    m_reminders.clear();

    QDir dir(dirPath);
    const QStringList files = dir.entryList({QStringLiteral("*.job")}, QDir::Files, QDir::Name);
    const qint64 nowEpoch = QDateTime::currentSecsSinceEpoch();
    int idx = 1;

    for (const QString &fileName : files) {
        const QString fullPath = dir.filePath(fileName);
        QFile f(fullPath);
        if (!f.open(QIODevice::ReadOnly | QIODevice::Text))
            continue;
        const QString startStr = QString::fromUtf8(f.readLine()).trimmed();
        const QString secsStr = QString::fromUtf8(f.readLine()).trimmed();
        const QString pidStr = QString::fromUtf8(f.readLine()).trimmed();
        const QString msg = QString::fromUtf8(f.readLine()).trimmed();
        f.close();

        bool okStart = false, okSecs = false, okPid = false;
        const qint64 startEpoch = startStr.toLongLong(&okStart);
        const qint64 secs = secsStr.toLongLong(&okSecs);
        const qint64 pid = pidStr.toLongLong(&okPid);

        const bool startingUp = (pid == 0 && (nowEpoch - startEpoch) >= 0 && (nowEpoch - startEpoch) < 10);
        if (!okStart || !okSecs || !okPid || (!startingUp && !isPidAlive(pid))) {
            QFile::remove(fullPath);
            continue;
        }

        const qint64 remaining = qMax<qint64>(0, secs - (nowEpoch - startEpoch));
        Job job{idx, fullPath, startEpoch, secs, pid, msg};
        m_jobs << job;

        QVariantMap m;
        m.insert(QStringLiteral("id"), idx);
        m.insert(QStringLiteral("remainingSecs"), remaining);
        m.insert(QStringLiteral("remainingText"), formatRemaining(remaining));
        m.insert(QStringLiteral("message"), msg);
        m.insert(QStringLiteral("pid"), pid);
        m_reminders << m;
        ++idx;
    }

    if (m_jobs.isEmpty())
        m_refreshTimer.stop();
    else if (!m_refreshTimer.isActive())
        m_refreshTimer.start();

    emit remindersChanged();
}

bool RemindersModel::addReminder(const QString &timeExpr, const QString &message)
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
    if (!parseReminderTime(trimmedTime, &secs, &label) || secs <= 0) {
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

    // Pre-write job file with 0 PID placeholder before spawn so short-lived CLI callers
    // don't race with reload() before the detached worker writes its own PID.
    const QByteArray initialData =
        QStringLiteral("%1\n%2\n0\n%3\n")
            .arg(nowEpoch)
            .arg(secs)
            .arg(cleanMsg)
            .toUtf8();
    CorePaths::writeFileAtomically(jobPath, initialData);

    if (!QProcess::startDetached(exe, {QStringLiteral("--reminder-worker"), jobPath},
                                 QString(), &childPid)) {
        QFile::remove(jobPath);
        emit errorOccurred(tr("Failed to launch reminder background worker."));
        return false;
    }

    if (childPid > 0) {
        const QByteArray updatedData =
            QStringLiteral("%1\n%2\n%3\n%4\n")
                .arg(nowEpoch)
                .arg(secs)
                .arg(childPid)
                .arg(cleanMsg)
                .toUtf8();
        CorePaths::writeFileAtomically(jobPath, updatedData);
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
    f.close();

    qint64 startEpoch = startStr.toLongLong();
    qint64 secs = secsStr.toLongLong();
    if (secs <= 0 || msg.isEmpty()) {
        QFile::remove(jobFilePath);
        return 1;
    }

    const qint64 selfPid = QCoreApplication::applicationPid();
    auto writeJob = [&]() {
        const QByteArray payload =
            QStringLiteral("%1\n%2\n%3\n%4\n").arg(startEpoch).arg(secs).arg(selfPid).arg(msg).toUtf8();
        CorePaths::writeFileAtomically(jobFilePath, payload);
    };
    writeJob();

    while (true) {
        const qint64 targetEpoch = startEpoch + secs;
        while (QDateTime::currentSecsSinceEpoch() < targetEpoch) {
            if (!QFileInfo::exists(jobFilePath))
                return 0;
            QThread::sleep(1);
        }

        if (!QFileInfo::exists(jobFilePath))
            return 0;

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
        break;
    }

    QFile::remove(jobFilePath);
    return 0;
}
