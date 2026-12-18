#include "timersmodel.h"
#include "corepaths.h"
#include "gitsync.h"
#include "notifier.h"

#include <QClipboard>
#include <QCoreApplication>
#include <QDateTime>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QRegularExpression>
#include <QThread>
#include <csignal>
#include <QVariantMap>
#include <climits>

TimersModel::TimersModel(CorePaths *paths, GitSync *gitSync, QObject *parent)
    : QObject(parent),
      m_paths(paths),
      m_gitSync(gitSync)
{
    m_tickTimer.setInterval(1000);
    connect(&m_tickTimer, &QTimer::timeout, this, &TimersModel::onTick);

    connect(&m_watcher, &QFileSystemWatcher::fileChanged, this, &TimersModel::reloadPresets);

    if (m_paths) {
        connect(m_paths, &CorePaths::pathsChanged, this, &TimersModel::reloadPresets);
        connect(m_paths, &CorePaths::pathsChanged, this, &TimersModel::loadState);
        if (m_gitSync)
            connect(m_gitSync, &GitSync::dataReloaded, this, &TimersModel::reloadPresets);
        reloadPresets();
        stopBackgroundWorker();
        loadState();
    }
}

TimersModel::~TimersModel()
{
    saveState();
    bool hasUnpausedActive = false;
    for (const TimerEntry &t : m_timers) {
        const bool waiting = (t.kind == QStringLiteral("pomodoro"))
                             && (t.phase == QStringLiteral("await_break")
                                 || t.phase == QStringLiteral("await_work"));
        if (!t.finished && !t.paused && !waiting) {
            hasUnpausedActive = true;
            break;
        }
    }
    const QString exe = QCoreApplication::applicationFilePath();
    if (hasUnpausedActive && m_paths
        && !exe.endsWith(QStringLiteral("_tests"))
        && QProcess::startDetached(exe, {QStringLiteral("--timer-worker"), m_paths->stateDir()})) {
        return;
    }
    clearStatusFiles();
}

int TimersModel::parseDuration(const QString &input)
{
    const QString trimmed = input.trimmed();
    if (trimmed.isEmpty())
        return 0;

    static const QRegularExpression validTokenRe(QStringLiteral("^(?:\\d+\\s*[hms]\\s*)+$"),
                                                 QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression reH(QStringLiteral("(\\d+)\\s*h"), QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression reM(QStringLiteral("(\\d+)\\s*m"), QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression reS(QStringLiteral("(\\d+)\\s*s"), QRegularExpression::CaseInsensitiveOption);

    qint64 h = 0;
    qint64 m = 0;
    qint64 s = 0;
    auto sumMatches = [&trimmed](const QRegularExpression &re) -> qint64 {
        qint64 total = 0;
        auto it = re.globalMatch(trimmed);
        while (it.hasNext()) {
            bool ok = false;
            const qint64 val = it.next().captured(1).toLongLong(&ok);
            if (!ok || val > INT_MAX - total)
                return -1;
            total += val;
        }
        return total;
    };

    if (validTokenRe.match(trimmed).hasMatch()) {
        h = sumMatches(reH);
        m = sumMatches(reM);
        s = sumMatches(reS);
        if (h < 0 || m < 0 || s < 0)
            return 0;
    } else {
        bool ok = false;
        const qint64 mins = trimmed.toLongLong(&ok);
        if (!ok || mins <= 0 || mins > INT_MAX / 60)
            return 0;
        m = mins;
    }

    const qint64 totalSecs = h * 3600 + m * 60 + s;
    if (totalSecs <= 0 || totalSecs > INT_MAX)
        return 0;
    return static_cast<int>(totalSecs);
}

QString TimersModel::formatTime(int seconds)
{
    const int t = qMax(0, seconds);
    const int h = t / 3600;
    const int m = (t % 3600) / 60;
    const int s = t % 60;
    return QStringLiteral("%1:%2:%3")
        .arg(h, 2, 10, QLatin1Char('0'))
        .arg(m, 2, 10, QLatin1Char('0'))
        .arg(s, 2, 10, QLatin1Char('0'));
}

QVariantMap TimersModel::timerLive(int id) const
{
    const int idx = findIndex(id);
    if (idx < 0)
        return {};
    return timerToMap(m_timers.at(idx));
}

QVariantMap TimersModel::timerToMap(const TimerEntry &t)
{
    QVariantMap map;
    map.insert(QStringLiteral("id"), t.id);
    map.insert(QStringLiteral("kind"), t.kind);
    map.insert(QStringLiteral("label"), t.label);
    map.insert(QStringLiteral("totalSecs"), t.totalSecs);
    map.insert(QStringLiteral("currentSecs"), t.currentSecs);
    map.insert(QStringLiteral("paused"), t.paused);
    map.insert(QStringLiteral("finished"), t.finished);
    map.insert(QStringLiteral("finishedAtText"),
               t.finishedEpoch > 0
                   ? QDateTime::fromSecsSinceEpoch(t.finishedEpoch).toString(QStringLiteral("HH:mm"))
                   : QString());
    map.insert(QStringLiteral("urgent"),
               t.kind != QStringLiteral("stopwatch") && !t.finished && t.currentSecs <= 10);
    map.insert(QStringLiteral("phase"), t.phase);
    map.insert(QStringLiteral("cycle"), t.cycle);
    map.insert(QStringLiteral("timeText"), formatTime(t.currentSecs));
    qreal progress = 0.0;
    if (t.kind != QStringLiteral("stopwatch") && t.totalSecs > 0)
        progress = qBound(0.0, static_cast<qreal>(t.totalSecs - t.currentSecs) / t.totalSecs, 1.0);
    map.insert(QStringLiteral("progress"), progress);
    map.insert(QStringLiteral("laps"), t.laps);
    return map;
}

QVariantList TimersModel::activeTimers() const
{
    QList<TimerEntry> active;
    for (const TimerEntry &t : m_timers) {
        if (!t.finished)
            active << t;
    }
    std::sort(active.begin(), active.end(), [](const TimerEntry &a, const TimerEntry &b) {
        if (a.paused != b.paused)
            return !a.paused;
        const bool aSw = (a.kind == QStringLiteral("stopwatch"));
        const bool bSw = (b.kind == QStringLiteral("stopwatch"));
        if (aSw != bSw)
            return !aSw;
        if (!aSw && a.currentSecs != b.currentSecs)
            return a.currentSecs < b.currentSecs;
        return a.id > b.id;
    });

    QVariantList out;
    for (const TimerEntry &t : active)
        out << timerToMap(t);
    return out;
}

QVariantList TimersModel::recentTimers() const
{
    QList<TimerEntry> recent;
    for (const TimerEntry &t : m_timers) {
        if (t.finished)
            recent << t;
    }
    std::sort(recent.begin(), recent.end(), [](const TimerEntry &a, const TimerEntry &b) {
        if (a.finishedEpoch != b.finishedEpoch)
            return a.finishedEpoch > b.finishedEpoch;
        return a.id > b.id;
    });

    QVariantList out;
    for (const TimerEntry &t : recent)
        out << timerToMap(t);
    return out;
}

bool TimersModel::hasRunning() const
{
    for (const TimerEntry &t : m_timers) {
        if (!t.finished)
            return true;
    }
    return false;
}

bool TimersModel::hasFinished() const
{
    for (const TimerEntry &t : m_timers) {
        if (t.finished)
            return true;
    }
    return false;
}

void TimersModel::setAutoAdvancePomodoro(bool autoAdvance)
{
    if (m_autoAdvancePomodoro == autoAdvance)
        return;
    m_autoAdvancePomodoro = autoAdvance;
    emit autoAdvanceChanged();
}

void TimersModel::startTicking()
{
    m_lastTickEpoch = QDateTime::currentSecsSinceEpoch();
    if (!m_tickTimer.isActive())
        m_tickTimer.start();
}

int TimersModel::findIndex(int id) const
{
    for (int i = 0; i < m_timers.size(); ++i) {
        if (m_timers.at(i).id == id)
            return i;
    }
    return -1;
}

int TimersModel::startCountdown(const QString &durationExpr, const QString &label)
{
    const int secs = parseDuration(durationExpr);
    if (secs <= 0) {
        emit errorOccurred(tr("Invalid time format: '%1'").arg(durationExpr));
        return -1;
    }
    const QString effectiveLabel =
        label.trimmed().isEmpty() ? tr("Timer (%1)").arg(durationExpr.trimmed()) : label.trimmed();
    return startCountdownSecs(secs, effectiveLabel);
}

int TimersModel::startCountdownSecs(int secs, const QString &label)
{
    if (secs <= 0) {
        emit errorOccurred(tr("Duration must be greater than zero."));
        return -1;
    }
    TimerEntry entry;
    entry.id = m_nextId++;
    entry.kind = QStringLiteral("countdown");
    entry.label = label.trimmed().isEmpty() ? tr("Timer") : label.trimmed();
    entry.totalSecs = secs;
    entry.currentSecs = secs;
    m_timers.prepend(entry);
    startTicking();
    saveState();
    updateStatusFiles();
    emit timersChanged();
    if (m_paths)
        m_paths->logEvent(QStringLiteral("Started countdown: %1 (%2s)").arg(entry.label).arg(secs));
    return entry.id;
}

int TimersModel::startStopwatch(const QString &label)
{
    TimerEntry entry;
    entry.id = m_nextId++;
    entry.kind = QStringLiteral("stopwatch");
    entry.label = label.trimmed().isEmpty() ? tr("Stopwatch") : label.trimmed();
    entry.totalSecs = 0;
    entry.currentSecs = 0;
    m_timers.prepend(entry);
    startTicking();
    saveState();
    updateStatusFiles();
    emit timersChanged();
    if (m_paths)
        m_paths->logEvent(QStringLiteral("Started stopwatch"));
    return entry.id;
}

int TimersModel::startPomodoro(const QString &workExpr, const QString &breakExpr)
{
    const int w = parseDuration(workExpr);
    const int b = parseDuration(breakExpr);
    if (w <= 0 || b <= 0) {
        emit errorOccurred(tr("Invalid interval format."));
        return -1;
    }
    return startPomodoroSecs(w, b);
}

int TimersModel::startPomodoroSecs(int workSecs, int breakSecs)
{
    if (workSecs <= 0 || breakSecs <= 0) {
        emit errorOccurred(tr("Work and break intervals must be greater than zero."));
        return -1;
    }
    TimerEntry entry;
    entry.id = m_nextId++;
    entry.kind = QStringLiteral("pomodoro");
    entry.workSecs = workSecs;
    entry.breakSecs = breakSecs;
    entry.cycle = 1;
    entry.phase = QStringLiteral("work");
    entry.label = tr("Pomodoro (Cycle %1)").arg(entry.cycle);
    entry.totalSecs = workSecs;
    entry.currentSecs = workSecs;
    m_timers.prepend(entry);
    startTicking();
    saveState();
    updateStatusFiles();
    emit timersChanged();
    if (m_paths)
        m_paths->logEvent(QStringLiteral("Started Pomodoro (%1s/%2s)").arg(workSecs).arg(breakSecs));
    return entry.id;
}

int TimersModel::startPreset(const QString &name)
{
    for (const QVariant &v : m_presets) {
        const QVariantMap m = v.toMap();
        if (m.value(QStringLiteral("name")).toString() == name) {
            return startCountdownSecs(m.value(QStringLiteral("seconds")).toInt(), name);
        }
    }
    emit errorOccurred(tr("Preset not found: %1").arg(name));
    return -1;
}

void TimersModel::togglePause(int id)
{
    const int idx = findIndex(id);
    if (idx < 0 || m_timers.at(idx).finished)
        return;
    m_timers[idx].paused = !m_timers[idx].paused;
    saveState();
    updateStatusFiles();
    emit timersChanged();
}

void TimersModel::skipTimer(int id)
{
    const int idx = findIndex(id);
    if (idx < 0)
        return;
    TimerEntry &t = m_timers[idx];
    if (t.kind == QStringLiteral("stopwatch")) {
        t.finished = true;
        t.finishedEpoch = QDateTime::currentSecsSinceEpoch();
        t.paused = true;
    } else if (t.kind == QStringLiteral("pomodoro")) {
        t.currentSecs = 0;
        t.phase = (t.phase == QStringLiteral("work"))
                      ? QStringLiteral("await_break")
                      : QStringLiteral("await_work");
    } else {
        t.currentSecs = 0;
        t.finished = true;
        t.finishedEpoch = QDateTime::currentSecsSinceEpoch();
    }
    saveState();
    updateStatusFiles();
    emit timersChanged();
}

void TimersModel::resetTimer(int id)
{
    const int idx = findIndex(id);
    if (idx < 0)
        return;
    TimerEntry &t = m_timers[idx];
    t.finished = false;
    t.paused = false;
    if (t.kind == QStringLiteral("stopwatch")) {
        t.currentSecs = 0;
        t.laps.clear();
    } else if (t.kind == QStringLiteral("pomodoro")) {
        if (t.phase == QStringLiteral("await_break")) {
            t.phase = QStringLiteral("work");
            t.label = tr("Pomodoro (Cycle %1)").arg(t.cycle);
            t.totalSecs = t.workSecs;
        } else if (t.phase == QStringLiteral("await_work")) {
            t.phase = QStringLiteral("break");
            t.label = tr("Short Break (Cycle %1)").arg(t.cycle);
            t.totalSecs = t.breakSecs;
        }
        t.currentSecs = t.totalSecs;
    } else {
        t.currentSecs = t.totalSecs;
    }
    startTicking();
    saveState();
    updateStatusFiles();
    emit timersChanged();
}

void TimersModel::stopTimer(int id)
{
    const int idx = findIndex(id);
    if (idx < 0)
        return;
    m_timers.removeAt(idx);
    if (m_timers.isEmpty())
        m_tickTimer.stop();
    saveState();
    updateStatusFiles();
    emit timersChanged();
}

void TimersModel::extendTimer(int id, int seconds)
{
    const int idx = findIndex(id);
    if (idx < 0 || seconds <= 0)
        return;
    TimerEntry &t = m_timers[idx];
    if (t.kind == QStringLiteral("stopwatch"))
        return;
    t.finished = false;
    t.currentSecs += seconds;
    t.totalSecs += seconds;
    startTicking();
    saveState();
    updateStatusFiles();
    emit timersChanged();
}

void TimersModel::clearFinished()
{
    bool removed = false;
    for (int i = m_timers.size() - 1; i >= 0; --i) {
        if (m_timers.at(i).finished) {
            m_timers.removeAt(i);
            removed = true;
        }
    }
    if (!removed)
        return;
    if (m_timers.isEmpty())
        m_tickTimer.stop();
    saveState();
    updateStatusFiles();
    emit timersChanged();
}

void TimersModel::lapStopwatch(int id)
{
    const int idx = findIndex(id);
    if (idx < 0 || m_timers.at(idx).kind != QStringLiteral("stopwatch"))
        return;
    m_timers[idx].laps.prepend(formatTime(m_timers.at(idx).currentSecs));
    saveState();
    emit timersChanged();
}

void TimersModel::copyLaps(int id)
{
    const int idx = findIndex(id);
    if (idx < 0 || m_timers.at(idx).laps.isEmpty())
        return;
    const QString text = m_timers.at(idx).laps.join(QLatin1Char('\n'));
    if (auto *cb = QGuiApplication::clipboard())
        cb->setText(text);
    emit notice(tr("Copied %1 lap(s) to clipboard.").arg(m_timers.at(idx).laps.size()));
}

void TimersModel::advancePomodoro(int id)
{
    const int idx = findIndex(id);
    if (idx < 0 || m_timers.at(idx).kind != QStringLiteral("pomodoro"))
        return;
    TimerEntry &t = m_timers[idx];
    if (t.phase == QStringLiteral("await_break")) {
        t.phase = QStringLiteral("break");
        t.label = tr("Short Break (Cycle %1)").arg(t.cycle);
        t.totalSecs = t.breakSecs;
        t.currentSecs = t.breakSecs;
        t.paused = false;
    } else if (t.phase == QStringLiteral("await_work")) {
        t.cycle += 1;
        t.phase = QStringLiteral("work");
        t.label = tr("Pomodoro (Cycle %1)").arg(t.cycle);
        t.totalSecs = t.workSecs;
        t.currentSecs = t.workSecs;
        t.paused = false;
    }
    startTicking();
    updateStatusFiles();
    emit timersChanged();
}

void TimersModel::onTick()
{
    const qint64 nowEpoch = QDateTime::currentSecsSinceEpoch();
    const int delta = (m_lastTickEpoch > 0)
                          ? static_cast<int>(qBound(qint64(1), nowEpoch - m_lastTickEpoch, qint64(86400)))
                          : 1;
    m_lastTickEpoch = nowEpoch;

    bool changed = false;
    bool anyActive = false;
    bool stateTransition = false;

    for (TimerEntry &t : m_timers) {
        if (t.finished || t.paused) {
            if (!t.finished)
                anyActive = true;
            continue;
        }
        if (t.kind == QStringLiteral("pomodoro")
            && (t.phase == QStringLiteral("await_break") || t.phase == QStringLiteral("await_work"))) {
            anyActive = true;
            continue;
        }

        anyActive = true;
        changed = true;

        if (t.kind == QStringLiteral("stopwatch")) {
            t.currentSecs += delta;
            continue;
        }

        t.currentSecs = qMax(0, t.currentSecs - delta);

        if (t.currentSecs <= 0) {
            stateTransition = true;
            Notifier::playSound();
            if (t.kind == QStringLiteral("pomodoro")) {
                if (t.phase == QStringLiteral("work")) {
                    Notifier::send(tr("Timer Complete"),
                                   tr("Pomodoro Cycle %1 work finished!").arg(t.cycle),
                                   QStringLiteral("critical"), 0, QStringLiteral("alarm-timer"));
                    if (m_autoAdvancePomodoro) {
                        t.phase = QStringLiteral("break");
                        t.label = tr("Short Break (Cycle %1)").arg(t.cycle);
                        t.totalSecs = t.breakSecs;
                        t.currentSecs = t.breakSecs;
                    } else {
                        t.phase = QStringLiteral("await_break");
                    }
                } else {
                    Notifier::send(tr("Timer Complete"),
                                   tr("Break (Cycle %1) finished!").arg(t.cycle),
                                   QStringLiteral("critical"), 0, QStringLiteral("alarm-timer"));
                    if (m_autoAdvancePomodoro) {
                        t.cycle += 1;
                        t.phase = QStringLiteral("work");
                        t.label = tr("Pomodoro (Cycle %1)").arg(t.cycle);
                        t.totalSecs = t.workSecs;
                        t.currentSecs = t.workSecs;
                    } else {
                        t.phase = QStringLiteral("await_work");
                    }
                }
            } else {
                t.finished = true;
                t.finishedEpoch = nowEpoch;
                Notifier::send(tr("Timer Complete"),
                               tr("%1 has finished!").arg(t.label),
                               QStringLiteral("critical"), 0, QStringLiteral("alarm-timer"));
            }
        }
    }

    if (!anyActive)
        m_tickTimer.stop();
    if (stateTransition || !anyActive)
        saveState();
    if (changed || !anyActive)
        updateStatusFiles(stateTransition || !anyActive);
    if (stateTransition || !anyActive) {
        emit timersChanged();
    } else if (changed) {
        ++m_tick;
        emit tickUpdated();
    }
}

void TimersModel::saveState() const
{
    if (!m_paths)
        return;
    const QString stateFile = m_paths->timersStateFile();
    if (m_timers.isEmpty()) {
        QFile::remove(stateFile);
        return;
    }

    QJsonArray arr;
    for (const TimerEntry &t : m_timers) {
        QJsonObject obj;
        obj.insert(QStringLiteral("id"), t.id);
        obj.insert(QStringLiteral("kind"), t.kind);
        obj.insert(QStringLiteral("label"), t.label);
        obj.insert(QStringLiteral("totalSecs"), t.totalSecs);
        obj.insert(QStringLiteral("currentSecs"), t.currentSecs);
        obj.insert(QStringLiteral("paused"), t.paused);
        obj.insert(QStringLiteral("finished"), t.finished);
        obj.insert(QStringLiteral("finishedEpoch"), t.finishedEpoch);
        obj.insert(QStringLiteral("phase"), t.phase);
        obj.insert(QStringLiteral("workSecs"), t.workSecs);
        obj.insert(QStringLiteral("breakSecs"), t.breakSecs);
        obj.insert(QStringLiteral("cycle"), t.cycle);
        QJsonArray lapsArr;
        for (const QString &lap : t.laps)
            lapsArr.append(lap);
        obj.insert(QStringLiteral("laps"), lapsArr);
        arr.append(obj);
    }

    QJsonObject root;
    root.insert(QStringLiteral("savedAt"), QDateTime::currentSecsSinceEpoch());
    root.insert(QStringLiteral("nextId"), m_nextId);
    root.insert(QStringLiteral("autoAdvancePomodoro"), m_autoAdvancePomodoro);
    root.insert(QStringLiteral("timers"), arr);

    m_paths->ensureDirectories();
    CorePaths::writeFileAtomically(stateFile, QJsonDocument(root).toJson(QJsonDocument::Compact));
}

void TimersModel::loadState()
{
    if (!m_paths)
        return;
    const QString stateFile = m_paths->timersStateFile();
    QFile f(stateFile);
    if (!f.open(QIODevice::ReadOnly))
        return;

    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    f.close();
    if (!doc.isObject())
        return;

    const QJsonObject root = doc.object();
    const qint64 savedAt = root.value(QStringLiteral("savedAt")).toInteger();
    const qint64 nowEpoch = QDateTime::currentSecsSinceEpoch();
    const int elapsed = (savedAt > 0 && nowEpoch > savedAt)
                            ? static_cast<int>(qMin<qint64>(nowEpoch - savedAt, 86400))
                            : 0;

    m_nextId = qMax(1, root.value(QStringLiteral("nextId")).toInt(1));
    m_autoAdvancePomodoro = root.value(QStringLiteral("autoAdvancePomodoro")).toBool(false);

    m_timers.clear();
    const QJsonArray arr = root.value(QStringLiteral("timers")).toArray();
    bool anyActive = false;
    for (const QJsonValue &val : arr) {
        const QJsonObject obj = val.toObject();
        TimerEntry t;
        t.id = obj.value(QStringLiteral("id")).toInt();
        t.kind = obj.value(QStringLiteral("kind")).toString();
        t.label = obj.value(QStringLiteral("label")).toString();
        t.totalSecs = obj.value(QStringLiteral("totalSecs")).toInt();
        t.currentSecs = obj.value(QStringLiteral("currentSecs")).toInt();
        t.paused = obj.value(QStringLiteral("paused")).toBool(false);
        t.finished = obj.value(QStringLiteral("finished")).toBool(false);
        t.finishedEpoch = obj.value(QStringLiteral("finishedEpoch")).toInteger();
        t.phase = obj.value(QStringLiteral("phase")).toString();
        t.workSecs = obj.value(QStringLiteral("workSecs")).toInt(1500);
        t.breakSecs = obj.value(QStringLiteral("breakSecs")).toInt(300);
        t.cycle = obj.value(QStringLiteral("cycle")).toInt(1);
        for (const QJsonValue &lv : obj.value(QStringLiteral("laps")).toArray())
            t.laps << lv.toString();

        const bool waitingPhase = (t.kind == QStringLiteral("pomodoro"))
                                  && (t.phase == QStringLiteral("await_break")
                                      || t.phase == QStringLiteral("await_work"));
        if (!t.finished && !t.paused && !waitingPhase && elapsed > 0) {
            if (t.kind == QStringLiteral("stopwatch")) {
                t.currentSecs += elapsed;
            } else {
                t.currentSecs = qMax(0, t.currentSecs - elapsed);
                if (t.currentSecs <= 0) {
                    if (t.kind == QStringLiteral("pomodoro"))
                        t.phase = (t.phase == QStringLiteral("work"))
                                      ? QStringLiteral("await_break")
                                      : QStringLiteral("await_work");
                    else {
                        t.finished = true;
                        t.finishedEpoch = nowEpoch;
                    }
                }
            }
        }
        if (!t.finished)
            anyActive = true;
        if (t.id >= m_nextId)
            m_nextId = t.id + 1;
        m_timers << t;
    }

    if (anyActive)
        startTicking();
    updateStatusFiles();
    emit autoAdvanceChanged();
    emit timersChanged();
}

void TimersModel::stopBackgroundWorker() const
{
    if (!m_paths)
        return;
    const QString pidFile = m_paths->timerWorkerPidFile();
    QFile f(pidFile);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text))
        return;
    const qint64 pid = QString::fromUtf8(f.readAll()).trimmed().toLongLong();
    f.close();
    QFile::remove(pidFile);

    if (pid > 0 && ::kill(static_cast<pid_t>(pid), 0) == 0) {
        QFile comm(QStringLiteral("/proc/%1/comm").arg(pid));
        if (comm.open(QIODevice::ReadOnly)) {
            const QString name = QString::fromUtf8(comm.readAll()).trimmed();
            if (name.contains(QStringLiteral("productivity-hu"))) {
                ::kill(static_cast<pid_t>(pid), SIGTERM);
                QThread::msleep(60);
            }
        }
    }
}

int TimersModel::runWorker(const QString &stateDir)
{
    const QString stateFile = stateDir + QStringLiteral("/timers.json");
    const QString pidFile = stateDir + QStringLiteral("/timer-worker.pid");
    const qint64 selfPid = QCoreApplication::applicationPid();
    CorePaths::writeFileAtomically(pidFile, QByteArray::number(selfPid) + '\n');

    auto readPidOwner = [&pidFile, selfPid]() -> bool {
        QFile pf(pidFile);
        if (!pf.open(QIODevice::ReadOnly | QIODevice::Text))
            return false;
        const qint64 cur = QString::fromUtf8(pf.readAll()).trimmed().toLongLong();
        return cur == selfPid;
    };

    QFile f(stateFile);
    if (!f.open(QIODevice::ReadOnly)) {
        QFile::remove(pidFile);
        return 0;
    }
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    f.close();
    if (!doc.isObject()) {
        QFile::remove(pidFile);
        return 0;
    }

    const QJsonObject rootObj = doc.object();
    qint64 lastEpoch = rootObj.value(QStringLiteral("savedAt")).toInteger();
    if (lastEpoch <= 0)
        lastEpoch = QDateTime::currentSecsSinceEpoch();
    const int nextId = qMax(1, rootObj.value(QStringLiteral("nextId")).toInt(1));
    const bool autoAdvance = rootObj.value(QStringLiteral("autoAdvancePomodoro")).toBool(false);

    QList<TimerEntry> entries;
    for (const QJsonValue &val : rootObj.value(QStringLiteral("timers")).toArray()) {
        const QJsonObject obj = val.toObject();
        TimerEntry t;
        t.id = obj.value(QStringLiteral("id")).toInt();
        t.kind = obj.value(QStringLiteral("kind")).toString();
        t.label = obj.value(QStringLiteral("label")).toString();
        t.totalSecs = obj.value(QStringLiteral("totalSecs")).toInt();
        t.currentSecs = obj.value(QStringLiteral("currentSecs")).toInt();
        t.paused = obj.value(QStringLiteral("paused")).toBool(false);
        t.finished = obj.value(QStringLiteral("finished")).toBool(false);
        t.finishedEpoch = obj.value(QStringLiteral("finishedEpoch")).toInteger();
        t.phase = obj.value(QStringLiteral("phase")).toString();
        t.workSecs = obj.value(QStringLiteral("workSecs")).toInt(1500);
        t.breakSecs = obj.value(QStringLiteral("breakSecs")).toInt(300);
        t.cycle = obj.value(QStringLiteral("cycle")).toInt(1);
        for (const QJsonValue &lv : obj.value(QStringLiteral("laps")).toArray())
            t.laps << lv.toString();
        entries << t;
    }

    auto persist = [&](qint64 epoch) {
        QJsonArray arr;
        for (const TimerEntry &t : entries) {
            QJsonObject obj;
            obj.insert(QStringLiteral("id"), t.id);
            obj.insert(QStringLiteral("kind"), t.kind);
            obj.insert(QStringLiteral("label"), t.label);
            obj.insert(QStringLiteral("totalSecs"), t.totalSecs);
            obj.insert(QStringLiteral("currentSecs"), t.currentSecs);
            obj.insert(QStringLiteral("paused"), t.paused);
            obj.insert(QStringLiteral("finished"), t.finished);
            obj.insert(QStringLiteral("phase"), t.phase);
            obj.insert(QStringLiteral("workSecs"), t.workSecs);
            obj.insert(QStringLiteral("breakSecs"), t.breakSecs);
            obj.insert(QStringLiteral("cycle"), t.cycle);
            QJsonArray lapsArr;
            for (const QString &lap : t.laps)
                lapsArr.append(lap);
            obj.insert(QStringLiteral("laps"), lapsArr);
            arr.append(obj);
        }
        QJsonObject out;
        out.insert(QStringLiteral("savedAt"), epoch);
        out.insert(QStringLiteral("nextId"), nextId);
        out.insert(QStringLiteral("autoAdvancePomodoro"), autoAdvance);
        out.insert(QStringLiteral("timers"), arr);
        CorePaths::writeFileAtomically(stateFile, QJsonDocument(out).toJson(QJsonDocument::Compact));
    };

    while (readPidOwner()) {
        const qint64 nowEpoch = QDateTime::currentSecsSinceEpoch();
        const int delta = static_cast<int>(qBound(qint64(0), nowEpoch - lastEpoch, qint64(86400)));
        lastEpoch = nowEpoch;

        bool anyRunning = false;
        bool transition = false;
        QString statusLine;

        for (TimerEntry &t : entries) {
            const bool waiting = (t.kind == QStringLiteral("pomodoro"))
                                 && (t.phase == QStringLiteral("await_break")
                                     || t.phase == QStringLiteral("await_work"));
            if (t.finished || t.paused || waiting)
                continue;

            anyRunning = true;
            if (delta > 0) {
                if (t.kind == QStringLiteral("stopwatch")) {
                    t.currentSecs += delta;
                } else {
                    t.currentSecs = qMax(0, t.currentSecs - delta);
                    if (t.currentSecs <= 0) {
                        transition = true;
                        Notifier::playSound();
                        if (t.kind == QStringLiteral("pomodoro")) {
                            if (t.phase == QStringLiteral("work")) {
                                Notifier::send(tr("Timer Complete"),
                                               tr("Pomodoro Cycle %1 work finished!").arg(t.cycle),
                                               QStringLiteral("critical"), 0, QStringLiteral("alarm-timer"));
                                if (autoAdvance) {
                                    t.phase = QStringLiteral("break");
                                    t.label = tr("Short Break (Cycle %1)").arg(t.cycle);
                                    t.totalSecs = t.breakSecs;
                                    t.currentSecs = t.breakSecs;
                                } else {
                                    t.phase = QStringLiteral("await_break");
                                }
                            } else {
                                Notifier::send(tr("Timer Complete"),
                                               tr("Break (Cycle %1) finished!").arg(t.cycle),
                                               QStringLiteral("critical"), 0, QStringLiteral("alarm-timer"));
                                if (autoAdvance) {
                                    t.cycle += 1;
                                    t.phase = QStringLiteral("work");
                                    t.label = tr("Pomodoro (Cycle %1)").arg(t.cycle);
                                    t.totalSecs = t.workSecs;
                                    t.currentSecs = t.workSecs;
                                } else {
                                    t.phase = QStringLiteral("await_work");
                                }
                            }
                        } else {
                            t.finished = true;
                            Notifier::send(tr("Timer Complete"),
                                           tr("%1 has finished!").arg(t.label),
                                           QStringLiteral("critical"), 0, QStringLiteral("alarm-timer"));
                        }
                    }
                }
            }

            if (statusLine.isEmpty() && !t.finished) {
                statusLine = (t.kind == QStringLiteral("stopwatch"))
                                 ? QStringLiteral("Stopwatch: %1").arg(formatTime(t.currentSecs))
                                 : QStringLiteral("%1: %2").arg(t.label, formatTime(t.currentSecs));
            }
        }

        if (transition)
            persist(nowEpoch);

        if (!anyRunning) {
            persist(nowEpoch);
            QFile::remove(CorePaths::tmpTimerStatusFile());
            QFile::remove(stateDir + QStringLiteral("/timer.status"));
            break;
        }

        if (!statusLine.isEmpty())
            CorePaths::writeFileAtomically(CorePaths::tmpTimerStatusFile(), statusLine.toUtf8() + '\n');

        QThread::sleep(1);
    }

    if (readPidOwner())
        QFile::remove(pidFile);
    return 0;
}

void TimersModel::updateStatusFiles(bool writeStateFile)
{
    QString statusLine;
    for (const TimerEntry &t : m_timers) {
        if (t.finished)
            continue;
        if (t.kind == QStringLiteral("stopwatch"))
            statusLine = QStringLiteral("Stopwatch: %1").arg(formatTime(t.currentSecs));
        else
            statusLine = QStringLiteral("%1: %2").arg(t.label, formatTime(t.currentSecs));
        break;
    }

    if (statusLine.isEmpty()) {
        clearStatusFiles();
        return;
    }

    const QByteArray data = statusLine.toUtf8() + '\n';
    CorePaths::writeFileAtomically(CorePaths::tmpTimerStatusFile(), data);
    if (writeStateFile && m_paths)
        CorePaths::writeFileAtomically(m_paths->timerStatusFile(), data);
}

void TimersModel::clearStatusFiles()
{
    QFile::remove(CorePaths::tmpTimerStatusFile());
    if (m_paths)
        QFile::remove(m_paths->timerStatusFile());
}

void TimersModel::ensureDefaultPresets()
{
    if (!m_paths)
        return;
    m_paths->ensureDirectories();
    const QString file = m_paths->presetsFile();
    if (!QFileInfo::exists(file)) {
        const QByteArray defaults =
            "Tea (5m)|300\n"
            "Soft-Boiled Egg (6m)|360\n"
            "Power Nap (20m)|1200\n";
        CorePaths::writeFileAtomically(file, defaults);
    }
}

void TimersModel::reloadPresets()
{
    if (!m_paths)
        return;
    ensureDefaultPresets();

    const QStringList existing = m_watcher.files();
    if (!existing.isEmpty())
        m_watcher.removePaths(existing);
    if (QFileInfo::exists(m_paths->presetsFile()))
        m_watcher.addPath(m_paths->presetsFile());

    m_presets.clear();
    QFile f(m_paths->presetsFile());
    if (f.open(QIODevice::ReadOnly | QIODevice::Text)) {
        while (!f.atEnd()) {
            const QString line = QString::fromUtf8(f.readLine()).trimmed();
            const int sep = line.indexOf(QLatin1Char('|'));
            if (sep <= 0)
                continue;
            const QString name = line.left(sep).trimmed();
            const int secs = line.mid(sep + 1).trimmed().toInt();
            if (name.isEmpty() || secs <= 0)
                continue;
            QVariantMap m;
            m.insert(QStringLiteral("name"), name);
            m.insert(QStringLiteral("seconds"), secs);
            m.insert(QStringLiteral("formatted"), formatTime(secs));
            m_presets << m;
        }
    }
    emit presetsChanged();
}

bool TimersModel::savePresets(QString *err)
{
    if (!m_paths)
        return false;
    QByteArray out;
    for (const QVariant &v : m_presets) {
        const QVariantMap m = v.toMap();
        out += m.value(QStringLiteral("name")).toString().toUtf8();
        out += '|';
        out += QByteArray::number(m.value(QStringLiteral("seconds")).toInt());
        out += '\n';
    }
    return CorePaths::writeFileAtomically(m_paths->presetsFile(), out, err);
}

bool TimersModel::createPreset(const QString &name, const QString &durationExpr)
{
    const QString clean = name.trimmed().replace(QLatin1Char('|'), QLatin1Char('-'));
    const int secs = parseDuration(durationExpr);
    if (clean.isEmpty()) {
        emit errorOccurred(tr("Preset name cannot be empty."));
        return false;
    }
    if (secs <= 0) {
        emit errorOccurred(tr("Invalid duration: '%1'").arg(durationExpr));
        return false;
    }
    for (const QVariant &v : m_presets) {
        if (v.toMap().value(QStringLiteral("name")).toString().compare(clean, Qt::CaseInsensitive) == 0) {
            emit errorOccurred(tr("Preset '%1' already exists.").arg(clean));
            return false;
        }
    }
    const QVariantList prevPresets = m_presets;
    QVariantMap m;
    m.insert(QStringLiteral("name"), clean);
    m.insert(QStringLiteral("seconds"), secs);
    m.insert(QStringLiteral("formatted"), formatTime(secs));
    m_presets << m;

    QString err;
    if (!savePresets(&err)) {
        m_presets = prevPresets;
        emit errorOccurred(err);
        return false;
    }
    emit presetsChanged();
    emit notice(tr("Preset '%1' saved.").arg(clean));
    return true;
}

bool TimersModel::deletePreset(const QString &name)
{
    const QVariantList prevPresets = m_presets;
    bool removed = false;
    for (int i = m_presets.size() - 1; i >= 0; --i) {
        if (m_presets.at(i).toMap().value(QStringLiteral("name")).toString() == name) {
            m_presets.removeAt(i);
            removed = true;
        }
    }
    if (!removed)
        return false;

    QString err;
    if (!savePresets(&err)) {
        m_presets = prevPresets;
        emit errorOccurred(err);
        return false;
    }
    emit presetsChanged();
    emit notice(tr("Deleted preset '%1'.").arg(name));
    return true;
}
