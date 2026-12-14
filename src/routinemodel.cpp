#include "routinemodel.h"
#include "corepaths.h"
#include "gitsync.h"
#include "notifier.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QLocale>
#include <QProcess>
#include <QRegularExpression>
#include <QVariantMap>
#include <algorithm>

RoutineModel::RoutineModel(CorePaths *paths, GitSync *gitSync, QObject *parent)
    : QObject(parent),
      m_paths(paths),
      m_gitSync(gitSync)
{
    m_watchDebounce.setSingleShot(true);
    m_watchDebounce.setInterval(120);
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, [this] { m_watchDebounce.start(); });
    connect(&m_watcher, &QFileSystemWatcher::fileChanged, this, [this] { m_watchDebounce.start(); });
    connect(&m_watchDebounce, &QTimer::timeout, this, &RoutineModel::reload);

    m_midnightTimer.setInterval(60000);
    connect(&m_midnightTimer, &QTimer::timeout, this, [this] {
        const QDate today = QDate::currentDate();
        if (today != m_activeDate)
            reload();
    });
    m_midnightTimer.start();

    m_pomoTimer.setInterval(1000);
    connect(&m_pomoTimer, &QTimer::timeout, this, &RoutineModel::onPomoTick);

    if (m_paths) {
        connect(m_paths, &CorePaths::pathsChanged, this, &RoutineModel::reload);
        if (m_gitSync)
            connect(m_gitSync, &GitSync::dataReloaded, this, &RoutineModel::reload);
        reload();
    }
}

QString RoutineModel::masterFile() const { return m_paths ? m_paths->routineDir() + QStringLiteral("/master.txt") : QString(); }
QString RoutineModel::todoFile() const { return m_paths ? m_paths->routineDir() + QStringLiteral("/todo.txt") : QString(); }
QString RoutineModel::doneFile() const { return m_paths ? m_paths->routineDir() + QStringLiteral("/done.txt") : QString(); }
QString RoutineModel::skipFile() const { return m_paths ? m_paths->routineDir() + QStringLiteral("/skip.txt") : QString(); }
QString RoutineModel::historyFile() const { return m_paths ? m_paths->routineDir() + QStringLiteral("/history.log") : QString(); }
QString RoutineModel::lastRunFile() const { return m_paths ? m_paths->routineDir() + QStringLiteral("/last_run.txt") : QString(); }

QString RoutineModel::todayLabel() const
{
    const QDate d = m_activeDate.isValid() ? m_activeDate : QDate::currentDate();
    return QStringLiteral("%1 (%2)").arg(d.toString(QStringLiteral("yyyy-MM-dd")),
                                         QLocale().toString(d, QStringLiteral("ddd")));
}

int RoutineModel::progressPercent() const
{
    const int tot = totalCount();
    if (tot <= 0)
        return 0;
    return ((m_doneTasks.size() + m_skipTasks.size()) * 100) / tot;
}

QString RoutineModel::pomoTimeText() const
{
    const int secs = qMax(0, m_pomoRemainingSecs);
    return QStringLiteral("%1:%2")
        .arg(secs / 60, 2, 10, QLatin1Char('0'))
        .arg(secs % 60, 2, 10, QLatin1Char('0'));
}

qreal RoutineModel::pomoProgress() const
{
    if (m_pomoTotalSecs <= 0)
        return 0.0;
    return qBound(0.0, static_cast<qreal>(m_pomoTotalSecs - m_pomoRemainingSecs) / m_pomoTotalSecs, 1.0);
}

QStringList RoutineModel::readLines(const QString &path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text))
        return {};
    QStringList lines;
    while (!f.atEnd()) {
        const QString line = QString::fromUtf8(f.readLine()).trimmed();
        if (!line.isEmpty())
            lines << line;
    }
    return lines;
}

bool RoutineModel::writeLines(const QString &path, const QStringList &lines, QString *err)
{
    QByteArray out;
    for (const QString &l : lines) {
        out += l.toUtf8();
        out += '\n';
    }
    return CorePaths::writeFileAtomically(path, out, err);
}

bool RoutineModel::removeFirstOccurrence(const QString &path, const QString &target)
{
    QStringList lines = readLines(path);
    const int idx = lines.indexOf(target);
    if (idx < 0)
        return false;
    lines.removeAt(idx);
    return writeLines(path, lines);
}

bool RoutineModel::replaceFirstOccurrence(const QString &path, const QString &oldText, const QString &newText)
{
    QStringList lines = readLines(path);
    const int idx = lines.indexOf(oldText);
    if (idx < 0)
        return false;
    lines[idx] = newText;
    return writeLines(path, lines);
}

bool RoutineModel::matchesScheduleTags(const QString &taskLine, const QDate &date)
{
    static const QRegularExpression anyScheduleTagRe(
        QStringLiteral("@(?:Daily|Weekday|Weekend|Mon|Tue|Wed|Thu|Fri|Sat|Sun)\\b"));
    if (!anyScheduleTagRe.match(taskLine).hasMatch())
        return true;

    const QString dayShort = QLocale::c().toString(date, QStringLiteral("ddd"));
    const bool isWeekend = (date.dayOfWeek() == 6 || date.dayOfWeek() == 7);

    const QRegularExpression dayOrDaily(
        QStringLiteral("@(?:%1|Daily)\\b").arg(QRegularExpression::escape(dayShort)));
    if (dayOrDaily.match(taskLine).hasMatch())
        return true;

    static const QRegularExpression weekendRe(QStringLiteral("@Weekend\\b"));
    static const QRegularExpression weekdayRe(QStringLiteral("@Weekday\\b"));
    if (isWeekend && weekendRe.match(taskLine).hasMatch())
        return true;
    if (!isWeekend && weekdayRe.match(taskLine).hasMatch())
        return true;

    return false;
}

void RoutineModel::checkRollover(const QDate &today)
{
    if (!m_paths || !today.isValid())
        return;

    if (today != QDate::currentDate())
        m_pinnedDate = today;

    m_paths->ensureDirectories();
    for (const QString &f : {masterFile(), todoFile(), doneFile(), skipFile(), historyFile(), lastRunFile()}) {
        if (!QFileInfo::exists(f)) {
            QFile touch(f);
            if (touch.open(QIODevice::WriteOnly))
                touch.close();
        }
    }

    const QString todayStr = today.toString(QStringLiteral("yyyy-MM-dd"));
    QString lastStr;
    {
        QFile f(lastRunFile());
        if (f.open(QIODevice::ReadOnly | QIODevice::Text))
            lastStr = QString::fromUtf8(f.readAll()).trimmed();
    }

    if (lastStr != todayStr) {
        QString err;
        if (!lastStr.isEmpty()) {
            const QStringList missed = readLines(todoFile());
            const QStringList done = readLines(doneFile());
            const QStringList skipped = readLines(skipFile());

            for (const QString &t : missed) {
                if (!CorePaths::appendLine(historyFile(), QStringLiteral("%1 MISSED %2").arg(lastStr, t), &err)) {
                    emit errorOccurred(err);
                    return;
                }
            }
            for (const QString &t : done) {
                if (!CorePaths::appendLine(historyFile(), QStringLiteral("%1 DONE %2").arg(lastStr, t), &err)) {
                    emit errorOccurred(err);
                    return;
                }
            }
            for (const QString &t : skipped) {
                if (!CorePaths::appendLine(historyFile(), QStringLiteral("%1 SKIPPED %2").arg(lastStr, t), &err)) {
                    emit errorOccurred(err);
                    return;
                }
            }
        }

        if (!writeLines(doneFile(), {}, &err)
            || !writeLines(skipFile(), {}, &err)
            || !CorePaths::writeFileAtomically(lastRunFile(), todayStr.toUtf8() + '\n', &err)) {
            emit errorOccurred(err);
            return;
        }
        syncTodo(today);
    }
}

void RoutineModel::syncTodo(const QDate &today)
{
    if (!m_paths || !today.isValid())
        return;

    if (today != QDate::currentDate())
        m_pinnedDate = today;

    const QStringList master = readLines(masterFile());
    const QStringList done = readLines(doneFile());
    const QStringList skip = readLines(skipFile());

    QHash<QString, int> doneCounts;
    for (const QString &d : done)
        doneCounts[d] += 1;

    QHash<QString, int> skipCounts;
    for (const QString &s : skip)
        skipCounts[s] += 1;

    QStringList todo;
    for (const QString &line : master) {
        if (!matchesScheduleTags(line, today))
            continue;
        if (doneCounts.value(line) > 0) {
            doneCounts[line] -= 1;
            continue;
        }
        if (skipCounts.value(line) > 0) {
            skipCounts[line] -= 1;
            continue;
        }
        todo << line;
    }

    writeLines(todoFile(), todo);
}

void RoutineModel::reload()
{
    if (!m_paths)
        return;

    m_activeDate = m_pinnedDate.isValid() ? m_pinnedDate : QDate::currentDate();
    checkRollover(m_activeDate);
    syncTodo(m_activeDate);

    m_masterTasks = readLines(masterFile());
    m_todoTasks = readLines(todoFile());
    m_doneTasks = readLines(doneFile());
    m_skipTasks = readLines(skipFile());

    rearmWatcher();
    refreshAnalytics();
    emit stateChanged();
}

void RoutineModel::rearmWatcher()
{
    const auto existing = m_watcher.files() + m_watcher.directories();
    if (!existing.isEmpty())
        m_watcher.removePaths(existing);
    if (!m_paths)
        return;
    for (const QString &p : {m_paths->routineDir(), masterFile(), todoFile(), doneFile(), skipFile()}) {
        if (QFileInfo::exists(p))
            m_watcher.addPath(p);
    }
}

void RoutineModel::triggerSync()
{
    // Sync runs on app startup, close, and optional interval instead of per-edit.
}

bool RoutineModel::completeTask(int index)
{
    if (index < 0 || index >= m_todoTasks.size())
        return false;
    return completeTaskByText(m_todoTasks.at(index));
}

bool RoutineModel::completeTaskByText(const QString &task)
{
    const QString clean = task.trimmed();
    if (clean.isEmpty())
        return false;
    QString err;
    if (!CorePaths::appendLine(doneFile(), clean, &err)) {
        emit errorOccurred(err);
        return false;
    }
    reload();
    triggerSync();
    return true;
}

bool RoutineModel::skipTask(int index)
{
    if (index < 0 || index >= m_todoTasks.size())
        return false;
    const QString clean = m_todoTasks.at(index).trimmed();
    if (clean.isEmpty())
        return false;
    QString err;
    if (!CorePaths::appendLine(skipFile(), clean, &err)) {
        emit errorOccurred(err);
        return false;
    }
    reload();
    triggerSync();
    return true;
}

bool RoutineModel::addTask(const QString &task)
{
    const QString clean = task.trimmed();
    if (clean.isEmpty())
        return false;
    QString err;
    if (!CorePaths::appendLine(masterFile(), clean, &err)) {
        emit errorOccurred(err);
        return false;
    }
    reload();
    triggerSync();
    emit notice(tr("Routine task added."));
    return true;
}

bool RoutineModel::editTask(const QString &oldTask, const QString &newTask)
{
    const QString cleanOld = oldTask.trimmed();
    const QString cleanNew = newTask.trimmed();
    if (cleanOld.isEmpty() || cleanNew.isEmpty() || cleanOld == cleanNew)
        return false;

    bool changed = false;
    changed |= replaceFirstOccurrence(masterFile(), cleanOld, cleanNew);
    changed |= replaceFirstOccurrence(doneFile(), cleanOld, cleanNew);
    changed |= replaceFirstOccurrence(skipFile(), cleanOld, cleanNew);
    if (!changed)
        return false;

    reload();
    triggerSync();
    emit notice(tr("Routine task updated."));
    return true;
}

bool RoutineModel::deleteTask(const QString &task)
{
    const QString clean = task.trimmed();
    if (clean.isEmpty())
        return false;

    bool changed = false;
    changed |= removeFirstOccurrence(masterFile(), clean);
    changed |= removeFirstOccurrence(doneFile(), clean);
    changed |= removeFirstOccurrence(skipFile(), clean);
    if (!changed)
        return false;

    reload();
    triggerSync();
    emit notice(tr("Routine task deleted."));
    return true;
}

bool RoutineModel::undoTask(const QString &task, bool fromDone)
{
    const QString clean = task.trimmed();
    if (clean.isEmpty())
        return false;
    const QString targetFile = fromDone ? doneFile() : skipFile();
    if (!removeFirstOccurrence(targetFile, clean)) {
        if (!removeFirstOccurrence(fromDone ? skipFile() : doneFile(), clean))
            return false;
    }
    reload();
    triggerSync();
    return true;
}

bool RoutineModel::moveMasterTask(int fromIndex, int toIndex)
{
    if (fromIndex < 0 || fromIndex >= m_masterTasks.size()
        || toIndex < 0 || toIndex >= m_masterTasks.size() || fromIndex == toIndex)
        return false;

    QStringList updated = m_masterTasks;
    updated.move(fromIndex, toIndex);
    QString err;
    if (!writeLines(masterFile(), updated, &err)) {
        emit errorOccurred(err);
        return false;
    }
    reload();
    triggerSync();
    return true;
}

bool RoutineModel::openMasterInEditor()
{
    const QString editor = CorePaths::editorExecutable();
    if (editor.isEmpty()) {
        emit errorOccurred(tr("No text editor ($EDITOR) found."));
        return false;
    }
    QStringList cmd = QProcess::splitCommand(editor);
    cmd << masterFile();
    QString err;
    if (!CorePaths::launchInTerminal(QStringLiteral("routine-editor"), cmd, &err)) {
        emit errorOccurred(err);
        return false;
    }
    return true;
}

void RoutineModel::refreshAnalytics()
{
    m_topCompleted.clear();
    m_topMissed.clear();
    m_topSkipped.clear();
    m_streaks.clear();
    m_historyDates.clear();

    const QStringList lines = readLines(historyFile());
    if (lines.isEmpty()) {
        emit analyticsChanged();
        return;
    }

    QHash<QString, int> doneCounts;
    QHash<QString, int> missedCounts;
    QHash<QString, int> skippedCounts;

    struct DayCounts {
        int done = 0;
        int missed = 0;
        int skipped = 0;
    };
    QHash<QString, DayCounts> perDay;
    QStringList uniqueDates;

    struct Entry {
        QString date;
        QString status;
        QString task;
    };
    QList<Entry> entries;
    entries.reserve(lines.size());

    for (const QString &line : lines) {
        const int sp1 = line.indexOf(QLatin1Char(' '));
        if (sp1 <= 0)
            continue;
        const QString date = line.left(sp1);
        const QString rest = line.mid(sp1 + 1).trimmed();
        const int sp2 = rest.indexOf(QLatin1Char(' '));
        if (sp2 <= 0)
            continue;
        const QString status = rest.left(sp2);
        const QString task = rest.mid(sp2 + 1).trimmed();
        if (task.isEmpty())
            continue;

        entries.append({date, status, task});
        if (!perDay.contains(date))
            uniqueDates << date;

        if (status == QStringLiteral("DONE")) {
            doneCounts[task] += 1;
            perDay[date].done += 1;
        } else if (status == QStringLiteral("MISSED")) {
            missedCounts[task] += 1;
            perDay[date].missed += 1;
        } else if (status == QStringLiteral("SKIPPED")) {
            skippedCounts[task] += 1;
            perDay[date].skipped += 1;
        }
    }

    auto toTop3 = [](const QHash<QString, int> &counts) {
        QList<QPair<QString, int>> list;
        for (auto it = counts.begin(); it != counts.end(); ++it)
            list.append({it.key(), it.value()});
        std::sort(list.begin(), list.end(), [](const auto &a, const auto &b) {
            if (a.second != b.second)
                return a.second > b.second;
            return a.first < b.first;
        });
        QVariantList out;
        for (int i = 0; i < qMin(3, list.size()); ++i) {
            QVariantMap m;
            m.insert(QStringLiteral("task"), list.at(i).first);
            m.insert(QStringLiteral("count"), list.at(i).second);
            out << m;
        }
        return out;
    };

    m_topCompleted = toTop3(doneCounts);
    m_topMissed = toTop3(missedCounts);
    m_topSkipped = toTop3(skippedCounts);

    // Consecutive completed days scanning reverse chronologically (matching prod-routine).
    QHash<QString, int> streakMap;
    QHash<QString, bool> locked;
    for (int i = entries.size() - 1; i >= 0; --i) {
        const Entry &e = entries.at(i);
        if (!locked.value(e.task, false)) {
            if (e.status == QStringLiteral("DONE")) {
                streakMap[e.task] += 1;
            } else {
                if (!streakMap.contains(e.task))
                    streakMap[e.task] = 0;
                locked[e.task] = true;
            }
        }
    }
    QList<QPair<QString, int>> streakPairs;
    for (auto it = streakMap.begin(); it != streakMap.end(); ++it) {
        if (it.value() > 1)
            streakPairs.append({it.key(), it.value()});
    }
    std::sort(streakPairs.begin(), streakPairs.end(), [](const auto &a, const auto &b) {
        if (a.second != b.second)
            return a.second > b.second;
        return a.first < b.first;
    });
    for (const auto &p : streakPairs) {
        QVariantMap m;
        m.insert(QStringLiteral("task"), p.first);
        m.insert(QStringLiteral("days"), p.second);
        m_streaks << m;
    }

    std::sort(uniqueDates.begin(), uniqueDates.end(), std::greater<QString>());
    for (int i = 0; i < qMin(30, uniqueDates.size()); ++i) {
        const QString &d = uniqueDates.at(i);
        const DayCounts &dc = perDay[d];
        QVariantMap m;
        m.insert(QStringLiteral("date"), d);
        m.insert(QStringLiteral("done"), dc.done);
        m.insert(QStringLiteral("missed"), dc.missed);
        m.insert(QStringLiteral("skipped"), dc.skipped);
        m_historyDates << m;
    }

    emit analyticsChanged();
}

QVariantList RoutineModel::historyForDate(const QString &dateStr) const
{
    QVariantList out;
    const QStringList lines = readLines(historyFile());
    for (const QString &line : lines) {
        if (!line.startsWith(dateStr + QLatin1Char(' ')))
            continue;
        const QString rest = line.mid(dateStr.size() + 1).trimmed();
        const int sp = rest.indexOf(QLatin1Char(' '));
        if (sp <= 0)
            continue;
        QVariantMap m;
        m.insert(QStringLiteral("status"), rest.left(sp));
        m.insert(QStringLiteral("task"), rest.mid(sp + 1).trimmed());
        out << m;
    }
    return out;
}

void RoutineModel::startPomodoro(const QString &task, int workSecs, int breakSecs)
{
    const QString clean = task.trimmed();
    if (clean.isEmpty())
        return;
    m_pomoTask = clean;
    m_pomoWorkSecs = qMax(1, workSecs);
    m_pomoBreakSecs = qMax(1, breakSecs);
    m_pomoTotalSecs = m_pomoWorkSecs;
    m_pomoRemainingSecs = m_pomoWorkSecs;
    m_pomoPaused = false;
    m_pomoPhase = QStringLiteral("work");
    m_pomoTimer.start();
    emit pomoChanged();
}

void RoutineModel::togglePomodoroPause()
{
    if (m_pomoPhase != QStringLiteral("work") && m_pomoPhase != QStringLiteral("break"))
        return;
    m_pomoPaused = !m_pomoPaused;
    emit pomoChanged();
}

void RoutineModel::completePomodoroTask()
{
    const QString task = m_pomoTask;
    stopPomodoro();
    if (!task.isEmpty())
        completeTaskByText(task);
}

void RoutineModel::skipPomodoroPhase()
{
    if (m_pomoPhase == QStringLiteral("work")) {
        m_pomoTimer.stop();
        m_pomoRemainingSecs = 0;
        m_pomoPaused = false;
        m_pomoPhase = QStringLiteral("post_work");
        emit pomoChanged();
    } else if (m_pomoPhase == QStringLiteral("break")) {
        m_pomoTimer.stop();
        m_pomoRemainingSecs = 0;
        m_pomoPaused = false;
        m_pomoPhase = QStringLiteral("post_work");
        emit pomoChanged();
    }
}

void RoutineModel::startPomodoroBreak()
{
    m_pomoTotalSecs = m_pomoBreakSecs;
    m_pomoRemainingSecs = m_pomoBreakSecs;
    m_pomoPaused = false;
    m_pomoPhase = QStringLiteral("break");
    m_pomoTimer.start();
    emit pomoChanged();
}

void RoutineModel::restartPomodoroWork()
{
    startPomodoro(m_pomoTask, m_pomoWorkSecs, m_pomoBreakSecs);
}

void RoutineModel::stopPomodoro()
{
    m_pomoTimer.stop();
    m_pomoPhase = QStringLiteral("idle");
    m_pomoTask.clear();
    m_pomoPaused = false;
    m_pomoRemainingSecs = 0;
    emit pomoChanged();
}

void RoutineModel::onPomoTick()
{
    if (m_pomoPaused)
        return;
    if (m_pomoRemainingSecs > 0) {
        --m_pomoRemainingSecs;
        emit pomoChanged();
    }
    if (m_pomoRemainingSecs <= 0) {
        m_pomoTimer.stop();
        Notifier::playSound();
        if (m_pomoPhase == QStringLiteral("work")) {
            Notifier::send(tr("Focus Session Complete!"),
                           tr("Great job working on: %1").arg(m_pomoTask),
                           QStringLiteral("normal"), 0);
            m_pomoPhase = QStringLiteral("post_work");
        } else if (m_pomoPhase == QStringLiteral("break")) {
            Notifier::send(tr("Break Over!"), tr("Ready to focus?"), QStringLiteral("normal"), 0);
            m_pomoPhase = QStringLiteral("post_work");
        }
        emit pomoChanged();
    }
}

QString RoutineModel::statusLine() const
{
    const int tot = totalCount();
    if (tot == 0)
        return QStringLiteral("Routine: No tasks");
    return QStringLiteral("Routine: %1% [%2/%3 done, %4 left]")
        .arg(progressPercent())
        .arg(doneCount())
        .arg(tot)
        .arg(todoCount());
}

bool RoutineModel::notifyIfRemaining(bool interactiveAction) const
{
    if (todoCount() <= 0)
        return false;
    if (!interactiveAction) {
        return Notifier::send(tr("Routine Reminder"),
                              tr("You have %n tasks left today!", "", todoCount()),
                              QStringLiteral("normal"), 0, QStringLiteral("planner"));
    }
    const QString action = Notifier::sendWithActions(
        tr("Routine Reminder"),
        tr("You have %n tasks left today!", "", todoCount()),
        {{QStringLiteral("open"), tr("Open Planner")},
         {QStringLiteral("dismiss"), tr("Dismiss")}},
        QStringLiteral("normal"), 0, QStringLiteral("planner"));
    return action == QStringLiteral("open");
}
