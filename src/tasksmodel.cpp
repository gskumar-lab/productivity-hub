#include "tasksmodel.h"
#include "corepaths.h"
#include "gitsync.h"
#include "notifier.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QRegularExpression>
#include <QSet>
#include <QVariantMap>
#include <algorithm>

namespace {
QDate nextWeekday(const QDate &from, int targetQtDayOfWeek)
{
    int diff = targetQtDayOfWeek - from.dayOfWeek();
    if (diff <= 0)
        diff += 7;
    return from.addDays(diff);
}

int parseWeekdayName(const QString &name)
{
    const QString lower = name.toLower();
    if (lower == QStringLiteral("mon") || lower == QStringLiteral("monday")) return 1;
    if (lower == QStringLiteral("tue") || lower == QStringLiteral("tuesday")) return 2;
    if (lower == QStringLiteral("wed") || lower == QStringLiteral("wednesday")) return 3;
    if (lower == QStringLiteral("thu") || lower == QStringLiteral("thursday")) return 4;
    if (lower == QStringLiteral("fri") || lower == QStringLiteral("friday")) return 5;
    if (lower == QStringLiteral("sat") || lower == QStringLiteral("saturday")) return 6;
    if (lower == QStringLiteral("sun") || lower == QStringLiteral("sunday")) return 7;
    return 0;
}

QVariantMap todoItemToMap(const TasksModel::TodoItem &it, const QDate &today)
{
    QVariantMap m;
    m.insert(QStringLiteral("n"), it.lineNumber);
    m.insert(QStringLiteral("raw"), it.raw);
    m.insert(QStringLiteral("done"), it.done);
    m.insert(QStringLiteral("priority"), it.priority);
    m.insert(QStringLiteral("created"), it.created);
    m.insert(QStringLiteral("completed"), it.completed);
    m.insert(QStringLiteral("projects"), it.projects);
    m.insert(QStringLiteral("contexts"), it.contexts);
    m.insert(QStringLiteral("due"), it.due);
    m.insert(QStringLiteral("rec"), it.rec);
    m.insert(QStringLiteral("t"), it.threshold);

    bool overdue = false;
    bool dueToday = false;
    if (!it.done && !it.due.isEmpty()) {
        const QDate d = QDate::fromString(it.due, QStringLiteral("yyyy-MM-dd"));
        if (d.isValid()) {
            overdue = (d < today);
            dueToday = (d == today);
        }
    }
    m.insert(QStringLiteral("overdue"), overdue);
    m.insert(QStringLiteral("dueToday"), dueToday);
    return m;
}
} // namespace

TasksModel::TasksModel(CorePaths *paths, GitSync *gitSync, QObject *parent)
    : QObject(parent),
      m_paths(paths),
      m_gitSync(gitSync)
{
    m_watchDebounce.setSingleShot(true);
    m_watchDebounce.setInterval(120);
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, [this] { m_watchDebounce.start(); });
    connect(&m_watcher, &QFileSystemWatcher::fileChanged, this, [this] { m_watchDebounce.start(); });
    connect(&m_watchDebounce, &QTimer::timeout, this, [this] {
        reload();
        reloadChecklists();
    });

    if (m_paths) {
        connect(m_paths, &CorePaths::pathsChanged, this, [this] {
            m_currentChecklistFile.clear();
            m_currentChecklistTitle.clear();
            m_currentChecklistItems.clear();
            reload();
            reloadChecklists();
        });
        if (m_gitSync) {
            connect(m_gitSync, &GitSync::dataReloaded, this, [this] {
                reload();
                reloadChecklists();
            });
        }
        reload();
        reloadChecklists();
    }
}

TasksModel::TodoItem TasksModel::parseLine(const QString &line, int lineNumber)
{
    TodoItem item;
    item.lineNumber = lineNumber;
    item.raw = line.trimmed();
    if (item.raw.isEmpty())
        return item;

    QStringList tokens = item.raw.split(QRegularExpression(QStringLiteral("\\s+")), Qt::SkipEmptyParts);
    int idx = 0;

    static const QRegularExpression dateRe(QStringLiteral("^\\d{4}-\\d{2}-\\d{2}$"));
    static const QRegularExpression prioRe(QStringLiteral("^\\(([A-Z])\\)$"));

    if (idx < tokens.size() && tokens.at(idx) == QStringLiteral("x")) {
        item.done = true;
        ++idx;
        if (idx < tokens.size() && dateRe.match(tokens.at(idx)).hasMatch()) {
            item.completed = tokens.at(idx);
            ++idx;
        }
    }

    if (!item.done && idx < tokens.size()) {
        const auto m = prioRe.match(tokens.at(idx));
        if (m.hasMatch()) {
            item.priority = m.captured(1);
            ++idx;
        }
    }

    if (idx < tokens.size() && dateRe.match(tokens.at(idx)).hasMatch()) {
        item.created = tokens.at(idx);
        ++idx;
    }

    for (; idx < tokens.size(); ++idx) {
        const QString &tok = tokens.at(idx);
        if (tok.startsWith(QLatin1Char('+')) && tok.size() > 1) {
            const QString proj = tok.mid(1);
            if (!item.projects.contains(proj))
                item.projects << proj;
        } else if (tok.startsWith(QLatin1Char('@')) && tok.size() > 1) {
            const QString ctx = tok.mid(1);
            if (!item.contexts.contains(ctx))
                item.contexts << ctx;
        } else if (tok.startsWith(QStringLiteral("due:"))) {
            item.due = tok.mid(4);
        } else if (tok.startsWith(QStringLiteral("rec:"))) {
            item.rec = tok.mid(4);
        } else if (tok.startsWith(QStringLiteral("t:"))) {
            item.threshold = tok.mid(2);
        }
    }

    return item;
}

QDate TasksModel::parseDateExpression(const QString &expr, const QDate &today)
{
    const QString lower = expr.trimmed().toLower();
    if (lower.isEmpty())
        return {};

    const QDate exact = QDate::fromString(lower, QStringLiteral("yyyy-MM-dd"));
    if (exact.isValid())
        return exact;

    if (lower == QStringLiteral("today"))
        return today;
    if (lower == QStringLiteral("tomorrow") || lower == QStringLiteral("tom"))
        return today.addDays(1);

    static const QRegularExpression offsetRe(QStringLiteral("^\\+?(\\d+)([dwmy])$"));
    const auto m = offsetRe.match(lower);
    if (m.hasMatch()) {
        const int n = m.captured(1).toInt();
        const QString unit = m.captured(2);
        if (unit == QStringLiteral("d")) return today.addDays(n);
        if (unit == QStringLiteral("w")) return today.addDays(n * 7);
        if (unit == QStringLiteral("m")) return today.addMonths(n);
        if (unit == QStringLiteral("y")) return today.addYears(n);
    }

    const int wd = parseWeekdayName(lower);
    if (wd > 0)
        return nextWeekday(today, wd);

    return {};
}

QString TasksModel::expandNaturalDates(const QString &text, const QDate &today)
{
    QStringList tokens = text.split(QRegularExpression(QStringLiteral("\\s+")), Qt::SkipEmptyParts);
    for (int i = 0; i < tokens.size(); ++i) {
        QString &tok = tokens[i];
        if (tok.startsWith(QStringLiteral("due:"), Qt::CaseInsensitive)) {
            const QDate d = parseDateExpression(tok.mid(4), today);
            if (d.isValid())
                tok = QStringLiteral("due:") + d.toString(QStringLiteral("yyyy-MM-dd"));
        } else if (tok.startsWith(QStringLiteral("t:"), Qt::CaseInsensitive)) {
            const QDate d = parseDateExpression(tok.mid(2), today);
            if (d.isValid())
                tok = QStringLiteral("t:") + d.toString(QStringLiteral("yyyy-MM-dd"));
        }
    }
    return tokens.join(QLatin1Char(' '));
}

QString TasksModel::advanceRecurrence(const QDate &baseDate, const QString &recSpec)
{
    static const QRegularExpression re(QStringLiteral("^\\+?(\\d+)([dwmy])$"),
                                       QRegularExpression::CaseInsensitiveOption);
    const auto m = re.match(recSpec.trimmed());
    if (!m.hasMatch())
        return {};
    const int n = m.captured(1).toInt();
    const QString unit = m.captured(2).toLower();
    QDate next = baseDate;
    if (unit == QStringLiteral("d")) next = baseDate.addDays(n);
    else if (unit == QStringLiteral("w")) next = baseDate.addDays(n * 7);
    else if (unit == QStringLiteral("m")) next = baseDate.addMonths(n);
    else if (unit == QStringLiteral("y")) next = baseDate.addYears(n);
    return next.toString(QStringLiteral("yyyy-MM-dd"));
}

QString TasksModel::checklistBaseName(const QString &fileName)
{
    QString base = QFileInfo(fileName).fileName();
    static const QRegularExpression tsSuffix(QStringLiteral("_\\d{8}_\\d{4}\\.txt$"));
    if (tsSuffix.match(base).hasMatch())
        base.remove(tsSuffix);
    else if (base.endsWith(QStringLiteral(".txt"), Qt::CaseInsensitive))
        base.chop(4);
    return base;
}

QStringList TasksModel::readTodoLines() const
{
    if (!m_paths)
        return {};
    QFile f(m_paths->todoFile());
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text))
        return {};
    QStringList lines;
    while (!f.atEnd())
        lines << QString::fromUtf8(f.readLine()).trimmed();
    while (!lines.isEmpty() && lines.last().isEmpty())
        lines.removeLast();
    return lines;
}

bool TasksModel::saveLines(const QStringList &lines, QString *err)
{
    if (!m_paths)
        return false;
    QByteArray out;
    for (const QString &l : lines) {
        if (l.trimmed().isEmpty())
            continue;
        out += l.trimmed().toUtf8();
        out += '\n';
    }
    return CorePaths::writeFileAtomically(m_paths->todoFile(), out, err);
}

void TasksModel::rearmWatcher()
{
    const auto existing = m_watcher.files() + m_watcher.directories();
    if (!existing.isEmpty())
        m_watcher.removePaths(existing);
    if (!m_paths)
        return;
    for (const QString &p : {m_paths->todoDir(), m_paths->todoFile(), m_paths->inboxFile(),
                              m_paths->checklistsDir(), m_paths->activeChecklistsDir()}) {
        if (QFileInfo::exists(p))
            m_watcher.addPath(p);
    }
}

void TasksModel::triggerSync()
{
    // Sync runs on app startup, close, and optional interval instead of per-edit.
}

void TasksModel::reload()
{
    if (!m_paths)
        return;

    m_paths->ensureDirectories();
    if (!QFileInfo::exists(m_paths->todoFile())) {
        QFile touch(m_paths->todoFile());
        if (touch.open(QIODevice::WriteOnly))
            touch.close();
    }

    mergeInbox();

    const QStringList lines = readTodoLines();
    m_items.clear();
    QSet<QString> projSet;
    QSet<QString> ctxSet;
    m_pendingCount = 0;
    m_todayCount = 0;
    m_overdueCount = 0;
    m_completedCount = 0;

    const QDate today = QDate::currentDate();

    for (int i = 0; i < lines.size(); ++i) {
        if (lines.at(i).trimmed().isEmpty())
            continue;
        const TodoItem item = parseLine(lines.at(i), i + 1);
        m_items << item;
        for (const QString &p : item.projects)
            projSet.insert(p);
        for (const QString &c : item.contexts)
            ctxSet.insert(c);

        if (item.done) {
            ++m_completedCount;
        } else {
            ++m_pendingCount;
            if (!item.due.isEmpty()) {
                const QDate d = QDate::fromString(item.due, QStringLiteral("yyyy-MM-dd"));
                if (d.isValid()) {
                    if (d == today)
                        ++m_todayCount;
                    else if (d < today)
                        ++m_overdueCount;
                }
            }
        }
    }

    m_projects = projSet.values();
    m_projects.sort(Qt::CaseInsensitive);
    m_contexts = ctxSet.values();
    m_contexts.sort(Qt::CaseInsensitive);

    rearmWatcher();
    rebuildTasksCache();
    emit stateChanged();
}

void TasksModel::rebuildTasksCache()
{
    const QDate today = QDate::currentDate();
    QList<TodoItem> filtered;

    for (const TodoItem &it : m_items) {
        if (m_filterMode == QStringLiteral("pending") && it.done)
            continue;
        if (m_filterMode == QStringLiteral("completed") && !it.done)
            continue;
        if (m_filterMode == QStringLiteral("today")) {
            if (it.done || it.due != today.toString(QStringLiteral("yyyy-MM-dd")))
                continue;
        }
        if (m_filterMode == QStringLiteral("overdue")) {
            const QDate d = QDate::fromString(it.due, QStringLiteral("yyyy-MM-dd"));
            if (it.done || !d.isValid() || d >= today)
                continue;
        }

        if (!m_showHiddenThreshold && !it.done && !it.threshold.isEmpty()) {
            const QDate td = QDate::fromString(it.threshold, QStringLiteral("yyyy-MM-dd"));
            if (td.isValid() && td > today)
                continue;
        }

        if (!m_projectFilter.isEmpty() && !it.projects.contains(m_projectFilter))
            continue;
        if (!m_contextFilter.isEmpty() && !it.contexts.contains(m_contextFilter))
            continue;
        if (!m_searchQuery.trimmed().isEmpty()
            && !it.raw.contains(m_searchQuery.trimmed(), Qt::CaseInsensitive))
            continue;

        filtered << it;
    }

    std::sort(filtered.begin(), filtered.end(), [this](const TodoItem &a, const TodoItem &b) {
        if (a.done != b.done)
            return !a.done;
        if (m_sortMode == QStringLiteral("due")) {
            if (!a.due.isEmpty() && !b.due.isEmpty() && a.due != b.due)
                return a.due < b.due;
            if (a.due.isEmpty() != b.due.isEmpty())
                return !a.due.isEmpty();
        } else if (m_sortMode == QStringLiteral("recent")) {
            return a.lineNumber > b.lineNumber;
        }
        if (!a.priority.isEmpty() && !b.priority.isEmpty() && a.priority != b.priority)
            return a.priority < b.priority;
        if (a.priority.isEmpty() != b.priority.isEmpty())
            return !a.priority.isEmpty();
        if (!a.due.isEmpty() && !b.due.isEmpty() && a.due != b.due)
            return a.due < b.due;
        if (a.due.isEmpty() != b.due.isEmpty())
            return !a.due.isEmpty();
        return a.lineNumber < b.lineNumber;
    });

    QVariantList out;
    out.reserve(filtered.size());
    for (const TodoItem &it : filtered)
        out << todoItemToMap(it, today);
    m_cachedTasks = out;
}

QVariantList TasksModel::itemsAsVariant(const QStringList &terms) const
{
    const QDate today = QDate::currentDate();
    QVariantList out;
    for (const TodoItem &it : m_items) {
        bool match = true;
        for (const QString &term : terms) {
            if (!it.raw.contains(term, Qt::CaseInsensitive)) {
                match = false;
                break;
            }
        }
        if (match)
            out << todoItemToMap(it, today);
    }
    return out;
}

void TasksModel::setFilterMode(const QString &mode)
{
    if (m_filterMode == mode)
        return;
    m_filterMode = mode;
    rebuildTasksCache();
    emit filterChanged();
    emit stateChanged();
}

void TasksModel::setProjectFilter(const QString &project)
{
    if (m_projectFilter == project)
        return;
    m_projectFilter = project;
    rebuildTasksCache();
    emit filterChanged();
    emit stateChanged();
}

void TasksModel::setContextFilter(const QString &context)
{
    if (m_contextFilter == context)
        return;
    m_contextFilter = context;
    rebuildTasksCache();
    emit filterChanged();
    emit stateChanged();
}

void TasksModel::setSearchQuery(const QString &query)
{
    if (m_searchQuery == query)
        return;
    m_searchQuery = query;
    rebuildTasksCache();
    emit filterChanged();
    emit stateChanged();
}

void TasksModel::setSortMode(const QString &mode)
{
    const QString m = mode.trimmed().toLower();
    if (m_sortMode == m)
        return;
    m_sortMode = m;
    rebuildTasksCache();
    emit filterChanged();
    emit stateChanged();
}

void TasksModel::setShowHiddenThreshold(bool show)
{
    if (m_showHiddenThreshold == show)
        return;
    m_showHiddenThreshold = show;
    rebuildTasksCache();
    emit filterChanged();
    emit stateChanged();
}

bool TasksModel::addTask(const QString &rawText, const QString &priority, const QString &dueExpr)
{
    if (!m_paths)
        return false;
    QString clean = rawText.trimmed();
    if (clean.isEmpty())
        return false;

    const QDate today = QDate::currentDate();
    clean = expandNaturalDates(clean, today);

    if (!dueExpr.trimmed().isEmpty() && !clean.contains(QStringLiteral("due:"))) {
        const QDate d = parseDateExpression(dueExpr.trimmed(), today);
        if (d.isValid())
            clean += QStringLiteral(" due:") + d.toString(QStringLiteral("yyyy-MM-dd"));
        else
            clean += QStringLiteral(" due:") + dueExpr.trimmed();
    }

    QString prio = priority.trimmed().toUpper();
    if (prio.size() == 1 && prio.at(0) >= QLatin1Char('A') && prio.at(0) <= QLatin1Char('Z')) {
        static const QRegularExpression hasPrio(QStringLiteral("^\\([A-Z]\\)\\s+"));
        if (!hasPrio.match(clean).hasMatch())
            clean = QStringLiteral("(%1) %2").arg(prio, clean);
    }

    // Insert creation date YYYY-MM-DD after optional (P) if not already present.
    static const QRegularExpression prioPrefix(QStringLiteral("^(\\([A-Z]\\)\\s+)"));
    static const QRegularExpression datePrefix(QStringLiteral("^\\d{4}-\\d{2}-\\d{2}(\\s+|$)"));
    QString prefix;
    QString body = clean;
    const auto pm = prioPrefix.match(clean);
    if (pm.hasMatch()) {
        prefix = pm.captured(1);
        body = clean.mid(prefix.size());
    }
    if (!datePrefix.match(body).hasMatch())
        body = today.toString(QStringLiteral("yyyy-MM-dd")) + QLatin1Char(' ') + body;

    const QString finalLine = prefix + body;
    QStringList lines = readTodoLines();
    lines << finalLine;

    QString err;
    if (!saveLines(lines, &err)) {
        emit errorOccurred(err);
        return false;
    }

    reload();
    triggerSync();
    emit notice(tr("Task added."));
    return true;
}

bool TasksModel::replaceTask(int lineNumber, const QString &newRawText)
{
    const QString clean = expandNaturalDates(newRawText.trimmed(), QDate::currentDate());
    if (clean.isEmpty())
        return false;
    QStringList lines = readTodoLines();
    if (lineNumber < 1 || lineNumber > lines.size())
        return false;
    for (const TodoItem &cached : m_items) {
        if (cached.lineNumber == lineNumber) {
            if (cached.raw != lines.at(lineNumber - 1)) {
                reload();
                emit errorOccurred(tr("Task list changed on disk; please retry."));
                return false;
            }
            break;
        }
    }
    lines[lineNumber - 1] = clean;
    QString err;
    if (!saveLines(lines, &err)) {
        emit errorOccurred(err);
        return false;
    }
    reload();
    triggerSync();
    emit notice(tr("Task updated."));
    return true;
}

bool TasksModel::appendTask(int lineNumber, const QString &suffix)
{
    QStringList lines = readTodoLines();
    if (lineNumber < 1 || lineNumber > lines.size() || suffix.trimmed().isEmpty())
        return false;
    return replaceTask(lineNumber, lines.at(lineNumber - 1) + QLatin1Char(' ') + suffix.trimmed());
}

bool TasksModel::prependTask(int lineNumber, const QString &prefix)
{
    QStringList lines = readTodoLines();
    if (lineNumber < 1 || lineNumber > lines.size() || prefix.trimmed().isEmpty())
        return false;
    const TodoItem item = parseLine(lines.at(lineNumber - 1), lineNumber);
    QString head;
    QString rest = lines.at(lineNumber - 1);
    if (item.done)
        return false;
    if (!item.priority.isEmpty()) {
        head += QStringLiteral("(%1) ").arg(item.priority);
        rest = rest.mid(head.size());
    }
    if (!item.created.isEmpty() && rest.startsWith(item.created + QLatin1Char(' '))) {
        head += item.created + QLatin1Char(' ');
        rest = rest.mid(item.created.size() + 1);
    }
    return replaceTask(lineNumber, head + prefix.trimmed() + QLatin1Char(' ') + rest);
}

bool TasksModel::setPriority(int lineNumber, const QString &priority)
{
    QStringList lines = readTodoLines();
    if (lineNumber < 1 || lineNumber > lines.size())
        return false;
    QString line = lines.at(lineNumber - 1);
    if (line.startsWith(QStringLiteral("x ")))
        return false;

    static const QRegularExpression hasPrio(QStringLiteral("^\\([A-Z]\\)\\s+"));
    line.remove(hasPrio);

    const QString prio = priority.trimmed().toUpper();
    if (prio.size() == 1 && prio.at(0) >= QLatin1Char('A') && prio.at(0) <= QLatin1Char('Z'))
        line = QStringLiteral("(%1) %2").arg(prio, line);

    return replaceTask(lineNumber, line);
}

bool TasksModel::toggleDone(int lineNumber)
{
    QStringList lines = readTodoLines();
    if (lineNumber < 1 || lineNumber > lines.size())
        return false;

    const QDate today = QDate::currentDate();
    const QString todayStr = today.toString(QStringLiteral("yyyy-MM-dd"));
    const QString original = lines.at(lineNumber - 1);
    for (const TodoItem &cached : m_items) {
        if (cached.lineNumber == lineNumber) {
            if (cached.raw != original) {
                reload();
                emit errorOccurred(tr("Task list changed on disk; please retry."));
                return false;
            }
            break;
        }
    }
    const TodoItem item = parseLine(original, lineNumber);

    if (item.done) {
        static const QRegularExpression donePrefix(QStringLiteral("^x\\s+(?:\\d{4}-\\d{2}-\\d{2}\\s+)?"));
        QString reopened = original;
        reopened.remove(donePrefix);
        lines[lineNumber - 1] = reopened;
    } else {
        QString withoutPrio = original;
        static const QRegularExpression prioPrefix(QStringLiteral("^\\([A-Z]\\)\\s+"));
        withoutPrio.remove(prioPrefix);
        lines[lineNumber - 1] = QStringLiteral("x %1 %2").arg(todayStr, withoutPrio);

        // Recurrence handling: spawn the next task instance when rec: is present.
        if (!item.rec.isEmpty()) {
            const bool strictFromDue = item.rec.startsWith(QLatin1Char('+'));
            QString nextLine = original;
            if (!item.created.isEmpty()) {
                nextLine.replace(
                    QRegularExpression(QStringLiteral("^((?:\\([A-Z]\\)\\s+)?)%1\\b")
                                           .arg(QRegularExpression::escape(item.created))),
                    QStringLiteral("\\1") + todayStr);
            }
            if (!item.due.isEmpty()) {
                const QDate oldDue = QDate::fromString(item.due, QStringLiteral("yyyy-MM-dd"));
                const QDate base = (strictFromDue && oldDue.isValid()) ? oldDue : today;
                const QString nextDue = advanceRecurrence(base, item.rec);
                if (!nextDue.isEmpty()) {
                    nextLine.replace(QStringLiteral("due:") + item.due,
                                     QStringLiteral("due:") + nextDue);
                }
            }
            lines << nextLine;
        }
    }

    QString err;
    if (!saveLines(lines, &err)) {
        emit errorOccurred(err);
        return false;
    }
    reload();
    triggerSync();
    return true;
}

bool TasksModel::deleteTask(int lineNumber)
{
    QStringList lines = readTodoLines();
    if (lineNumber < 1 || lineNumber > lines.size())
        return false;
    for (const TodoItem &cached : m_items) {
        if (cached.lineNumber == lineNumber) {
            if (cached.raw != lines.at(lineNumber - 1)) {
                reload();
                emit errorOccurred(tr("Task list changed on disk; please retry."));
                return false;
            }
            break;
        }
    }
    lines.removeAt(lineNumber - 1);
    QString err;
    if (!saveLines(lines, &err)) {
        emit errorOccurred(err);
        return false;
    }
    reload();
    triggerSync();
    emit notice(tr("Task deleted."));
    return true;
}

int TasksModel::archiveCompleted()
{
    if (!m_paths)
        return 0;
    const QStringList lines = readTodoLines();
    QStringList remaining;
    QStringList archived;
    for (const QString &l : lines) {
        if (l.startsWith(QStringLiteral("x ")))
            archived << l;
        else if (!l.trimmed().isEmpty())
            remaining << l;
    }
    if (archived.isEmpty())
        return 0;

    QString err;
    for (const QString &a : archived) {
        if (!CorePaths::appendLine(m_paths->doneFile(), a, &err)) {
            emit errorOccurred(err);
            return 0;
        }
    }

    if (!saveLines(remaining, &err)) {
        emit errorOccurred(err);
        return 0;
    }
    reload();
    triggerSync();
    emit notice(tr("Archived %n completed tasks.", "", archived.size()));
    return archived.size();
}

int TasksModel::mergeInbox()
{
    if (!m_paths)
        return 0;
    const QString inbox = m_paths->inboxFile();
    if (!QFileInfo::exists(inbox))
        return 0;

    QFile f(inbox);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text))
        return 0;

    QStringList inboxLines;
    while (!f.atEnd()) {
        const QString line = QString::fromUtf8(f.readLine()).trimmed();
        if (!line.isEmpty())
            inboxLines << line;
    }
    f.close();
    if (inboxLines.isEmpty())
        return 0;

    QStringList existing = readTodoLines();
    const QString todayStr = QDate::currentDate().toString(QStringLiteral("yyyy-MM-dd"));
    for (const QString &inLine : inboxLines) {
        const QString expanded = expandNaturalDates(inLine, QDate::currentDate());
        static const QRegularExpression hasDate(QStringLiteral("^(\\([A-Z]\\)\\s+)?\\d{4}-\\d{2}-\\d{2}\\b"));
        if (hasDate.match(expanded).hasMatch())
            existing << expanded;
        else
            existing << QStringLiteral("%1 %2").arg(todayStr, expanded);
    }

    QString err;
    if (saveLines(existing, &err)) {
        if (!CorePaths::writeFileAtomically(inbox, QByteArray(), &err))
            emit errorOccurred(err);
    } else {
        emit errorOccurred(err);
    }
    return inboxLines.size();
}

// ── Checklists ────────────────────────────────────────────────────────────────

bool TasksModel::writeSortedChecklist(const QString &filePath, const QStringList &rawLines)
{
    QStringList unchecked;
    QStringList checked;
    QStringList other;
    for (const QString &raw : rawLines) {
        const QString line = raw.trimmed();
        if (line.isEmpty())
            continue;
        if (line.startsWith(QStringLiteral("[ ]")))
            unchecked << line;
        else if (line.startsWith(QStringLiteral("[x]"), Qt::CaseInsensitive))
            checked << QStringLiteral("[x]") + line.mid(3);
        else
            other << line;
    }
    QByteArray out;
    for (const QString &l : unchecked + checked + other) {
        out += l.toUtf8();
        out += '\n';
    }
    return CorePaths::writeFileAtomically(filePath, out);
}

void TasksModel::reloadChecklists()
{
    if (!m_paths)
        return;
    m_paths->ensureDirectories();

    QDir tplDir(m_paths->checklistsDir());
    m_checklistTemplates = tplDir.entryList({QStringLiteral("*.txt")}, QDir::Files, QDir::Name);

    QDir activeDir(m_paths->activeChecklistsDir());
    const QStringList activeFiles = activeDir.entryList({QStringLiteral("*.txt")}, QDir::Files, QDir::Name);
    m_activeChecklists.clear();

    for (const QString &fileName : activeFiles) {
        QFile f(activeDir.filePath(fileName));
        int total = 0;
        int unchecked = 0;
        if (f.open(QIODevice::ReadOnly | QIODevice::Text)) {
            while (!f.atEnd()) {
                const QString line = QString::fromUtf8(f.readLine()).trimmed();
                if (line.startsWith(QStringLiteral("[ ]"))) {
                    ++total;
                    ++unchecked;
                } else if (line.startsWith(QStringLiteral("[x]"), Qt::CaseInsensitive)) {
                    ++total;
                }
            }
        }
        QVariantMap m;
        m.insert(QStringLiteral("fileName"), fileName);
        m.insert(QStringLiteral("title"), checklistBaseName(fileName));
        m.insert(QStringLiteral("unchecked"), unchecked);
        m.insert(QStringLiteral("total"), total);
        m_activeChecklists << m;
    }

    if (!m_currentChecklistFile.isEmpty()) {
        if (activeFiles.contains(m_currentChecklistFile))
            openChecklist(m_currentChecklistFile);
        else {
            m_currentChecklistFile.clear();
            m_currentChecklistTitle.clear();
            m_currentChecklistItems.clear();
        }
    }

    rearmWatcher();
    emit checklistsChanged();
}

bool TasksModel::startChecklistFromTemplate(const QString &templateFile)
{
    if (!m_paths || templateFile.isEmpty())
        return false;
    const QString src = m_paths->checklistsDir() + QLatin1Char('/') + QFileInfo(templateFile).fileName();
    if (!QFileInfo::exists(src)) {
        emit errorOccurred(tr("Checklist template not found: %1").arg(templateFile));
        return false;
    }
    QString base = QFileInfo(templateFile).completeBaseName();
    const QString stamp = QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd_HHmm"));
    const QString destName = QStringLiteral("%1_%2.txt").arg(base, stamp);
    const QString destPath = m_paths->activeChecklistsDir() + QLatin1Char('/') + destName;

    QFile f(src);
    if (!f.open(QIODevice::ReadOnly))
        return false;
    const QByteArray bytes = f.readAll();
    f.close();
    if (!CorePaths::writeFileAtomically(destPath, bytes))
        return false;

    reloadChecklists();
    openChecklist(destName);
    triggerSync();
    return true;
}

bool TasksModel::createBlankChecklist(const QString &name, const QString &itemsText)
{
    if (!m_paths)
        return false;
    const QString cleanName = name.trimmed();
    if (cleanName.isEmpty()) {
        emit errorOccurred(tr("Checklist name cannot be empty."));
        return false;
    }
    QString safeName = cleanName;
    safeName.replace(QLatin1Char(' '), QLatin1Char('_'));
    safeName.replace(QLatin1Char('/'), QLatin1Char('-'));
    const QString stamp = QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd_HHmm"));
    const QString destName = QStringLiteral("%1_%2.txt").arg(safeName, stamp);
    const QString destPath = m_paths->activeChecklistsDir() + QLatin1Char('/') + destName;

    QStringList normalized;
    for (const QString &raw : itemsText.split(QLatin1Char('\n'))) {
        const QString line = raw.trimmed();
        if (line.isEmpty())
            continue;
        if (line.startsWith(QStringLiteral("[ ]")) || line.startsWith(QStringLiteral("[x]"), Qt::CaseInsensitive))
            normalized << line;
        else
            normalized << QStringLiteral("[ ] ") + line;
    }

    if (!writeSortedChecklist(destPath, normalized))
        return false;

    reloadChecklists();
    openChecklist(destName);
    triggerSync();
    return true;
}

bool TasksModel::saveChecklistTemplate(const QString &name, const QString &itemsText)
{
    if (!m_paths || name.trimmed().isEmpty())
        return false;
    QString fileName = name.trimmed();
    fileName.replace(QLatin1Char('/'), QLatin1Char('-'));
    if (!fileName.endsWith(QStringLiteral(".txt"), Qt::CaseInsensitive))
        fileName += QStringLiteral(".txt");

    QStringList lines;
    for (const QString &raw : itemsText.split(QLatin1Char('\n'))) {
        const QString l = raw.trimmed();
        if (l.isEmpty())
            continue;
        if (l.startsWith(QStringLiteral("[ ]")) || l.startsWith(QStringLiteral("[x]"), Qt::CaseInsensitive))
            lines << l;
        else
            lines << QStringLiteral("[ ] ") + l;
    }
    if (!writeSortedChecklist(m_paths->checklistsDir() + QLatin1Char('/') + fileName, lines))
        return false;

    reloadChecklists();
    triggerSync();
    emit notice(tr("Saved checklist template '%1'.").arg(fileName));
    return true;
}

bool TasksModel::deleteChecklistTemplate(const QString &templateFile)
{
    if (!m_paths || templateFile.isEmpty())
        return false;
    const QString path = m_paths->checklistsDir() + QLatin1Char('/') + QFileInfo(templateFile).fileName();
    if (!QFile::remove(path))
        return false;
    reloadChecklists();
    triggerSync();
    return true;
}

void TasksModel::openChecklist(const QString &activeFileName)
{
    if (!m_paths || activeFileName.isEmpty())
        return;
    const QString path = m_paths->activeChecklistsDir() + QLatin1Char('/') + QFileInfo(activeFileName).fileName();
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text))
        return;

    QStringList rawLines;
    while (!f.atEnd()) {
        const QString line = QString::fromUtf8(f.readLine()).trimmed();
        if (!line.isEmpty())
            rawLines << line;
    }
    f.close();

    writeSortedChecklist(path, rawLines);

    // Re-read sorted lines
    m_currentChecklistFile = QFileInfo(activeFileName).fileName();
    m_currentChecklistTitle = checklistBaseName(m_currentChecklistFile);
    m_currentChecklistItems.clear();

    QFile sf(path);
    if (sf.open(QIODevice::ReadOnly | QIODevice::Text)) {
        int idx = 0;
        while (!sf.atEnd()) {
            const QString line = QString::fromUtf8(sf.readLine()).trimmed();
            if (line.isEmpty())
                continue;
            QVariantMap m;
            m.insert(QStringLiteral("index"), idx++);
            m.insert(QStringLiteral("raw"), line);
            if (line.startsWith(QStringLiteral("[ ]"))) {
                m.insert(QStringLiteral("isCheckbox"), true);
                m.insert(QStringLiteral("checked"), false);
                m.insert(QStringLiteral("text"), line.mid(3).trimmed());
            } else if (line.startsWith(QStringLiteral("[x]"), Qt::CaseInsensitive)) {
                m.insert(QStringLiteral("isCheckbox"), true);
                m.insert(QStringLiteral("checked"), true);
                m.insert(QStringLiteral("text"), line.mid(3).trimmed());
            } else {
                m.insert(QStringLiteral("isCheckbox"), false);
                m.insert(QStringLiteral("checked"), false);
                m.insert(QStringLiteral("text"), line);
            }
            m_currentChecklistItems << m;
        }
    }
    emit checklistsChanged();
}

bool TasksModel::toggleChecklistItem(int itemIndex)
{
    if (!m_paths || m_currentChecklistFile.isEmpty()
        || itemIndex < 0 || itemIndex >= m_currentChecklistItems.size())
        return false;

    QStringList lines;
    for (int i = 0; i < m_currentChecklistItems.size(); ++i) {
        const QVariantMap m = m_currentChecklistItems.at(i).toMap();
        QString raw = m.value(QStringLiteral("raw")).toString();
        if (i == itemIndex && m.value(QStringLiteral("isCheckbox")).toBool()) {
            const bool wasChecked = m.value(QStringLiteral("checked")).toBool();
            const QString text = m.value(QStringLiteral("text")).toString();
            raw = (wasChecked ? QStringLiteral("[ ] ") : QStringLiteral("[x] ")) + text;
        }
        lines << raw;
    }

    const QString path = m_paths->activeChecklistsDir() + QLatin1Char('/') + m_currentChecklistFile;
    if (!writeSortedChecklist(path, lines)) {
        emit errorOccurred(tr("Failed to save checklist."));
        return false;
    }

    reloadChecklists();
    triggerSync();
    return true;
}

bool TasksModel::addChecklistItem(const QString &text)
{
    if (!m_paths || m_currentChecklistFile.isEmpty() || text.trimmed().isEmpty())
        return false;
    QStringList lines;
    for (const QVariant &v : m_currentChecklistItems)
        lines << v.toMap().value(QStringLiteral("raw")).toString();
    lines << QStringLiteral("[ ] ") + text.trimmed();

    const QString path = m_paths->activeChecklistsDir() + QLatin1Char('/') + m_currentChecklistFile;
    if (!writeSortedChecklist(path, lines)) {
        emit errorOccurred(tr("Failed to save checklist."));
        return false;
    }

    reloadChecklists();
    triggerSync();
    return true;
}

bool TasksModel::removeChecklistItem(int itemIndex)
{
    if (!m_paths || m_currentChecklistFile.isEmpty()
        || itemIndex < 0 || itemIndex >= m_currentChecklistItems.size())
        return false;
    QStringList lines;
    for (int i = 0; i < m_currentChecklistItems.size(); ++i) {
        if (i != itemIndex)
            lines << m_currentChecklistItems.at(i).toMap().value(QStringLiteral("raw")).toString();
    }
    const QString path = m_paths->activeChecklistsDir() + QLatin1Char('/') + m_currentChecklistFile;
    if (!writeSortedChecklist(path, lines)) {
        emit errorOccurred(tr("Failed to save checklist."));
        return false;
    }

    reloadChecklists();
    triggerSync();
    return true;
}

int TasksModel::exportChecklistItemsToTodo(const QVariantList &itemIndices)
{
    if (m_currentChecklistFile.isEmpty())
        return 0;
    const QString baseName = checklistBaseName(m_currentChecklistFile);
    int exported = 0;
    for (const QVariant &v : itemIndices) {
        const int idx = v.toInt();
        if (idx < 0 || idx >= m_currentChecklistItems.size())
            continue;
        const QVariantMap m = m_currentChecklistItems.at(idx).toMap();
        if (m.value(QStringLiteral("isCheckbox")).toBool()
            && !m.value(QStringLiteral("checked")).toBool()) {
            const QString itemText = m.value(QStringLiteral("text")).toString().trimmed();
            if (!itemText.isEmpty()
                && addTask(QStringLiteral("%1 +checklist @%2").arg(itemText, baseName))) {
                ++exported;
            }
        }
    }
    if (exported > 0)
        emit notice(tr("Exported %n items to Tasks.", "", exported));
    return exported;
}

int TasksModel::exportAllUncheckedToTodo()
{
    QVariantList indices;
    for (int i = 0; i < m_currentChecklistItems.size(); ++i) {
        const QVariantMap m = m_currentChecklistItems.at(i).toMap();
        if (m.value(QStringLiteral("isCheckbox")).toBool() && !m.value(QStringLiteral("checked")).toBool())
            indices << i;
    }
    return exportChecklistItemsToTodo(indices);
}

bool TasksModel::deleteActiveChecklist(const QString &activeFileName)
{
    if (!m_paths || activeFileName.isEmpty())
        return false;
    const QString name = QFileInfo(activeFileName).fileName();
    const QString path = m_paths->activeChecklistsDir() + QLatin1Char('/') + name;
    if (!QFile::remove(path))
        return false;
    if (m_currentChecklistFile == name) {
        m_currentChecklistFile.clear();
        m_currentChecklistTitle.clear();
        m_currentChecklistItems.clear();
    }
    reloadChecklists();
    triggerSync();
    emit notice(tr("Deleted checklist %1.").arg(name));
    return true;
}

bool TasksModel::openChecklistInEditor(const QString &activeFileName)
{
    if (!m_paths || activeFileName.isEmpty())
        return false;
    const QString editor = CorePaths::editorExecutable();
    if (editor.isEmpty()) {
        emit errorOccurred(tr("No text editor ($EDITOR) found."));
        return false;
    }
    const QString path = m_paths->activeChecklistsDir() + QLatin1Char('/') + QFileInfo(activeFileName).fileName();
    QStringList cmd = QProcess::splitCommand(editor);
    cmd << path;
    QString err;
    if (!CorePaths::launchInTerminal(QStringLiteral("checklist"), cmd, &err)) {
        emit errorOccurred(err);
        return false;
    }
    return true;
}

// ── Reminders & Cron ──────────────────────────────────────────────────────────

int TasksModel::countReminders(const QString &mode, const QDate &today) const
{
    int count = 0;
    const QString todayStr = today.toString(QStringLiteral("yyyy-MM-dd"));
    for (const TodoItem &it : m_items) {
        if (it.done || it.due.isEmpty())
            continue;
        if (mode == QStringLiteral("today")) {
            if (it.due == todayStr)
                ++count;
        } else if (mode == QStringLiteral("overdue")) {
            const QDate d = QDate::fromString(it.due, QStringLiteral("yyyy-MM-dd"));
            if (d.isValid() && d < today)
                ++count;
        }
    }
    return count;
}

bool TasksModel::notifyReminders(const QString &mode, bool interactiveAction) const
{
    const int count = countReminders(mode);
    if (count <= 0)
        return false;

    const QString title = (mode == QStringLiteral("overdue"))
                              ? tr("Overdue Tasks")
                              : tr("Tasks Due Today");
    const QString message = (mode == QStringLiteral("overdue"))
                                ? tr("You have %n overdue task(s).", "", count)
                                : tr("You have %n task(s) due today.", "", count);

    if (!interactiveAction)
        return Notifier::send(title, message, QStringLiteral("normal"), 0, QStringLiteral("appointment-soon"));

    const QString act = Notifier::sendWithActions(
        title, message,
        {{QStringLiteral("open"), tr("Open Tasks")},
         {QStringLiteral("dismiss"), tr("Dismiss")}},
        QStringLiteral("normal"), 0, QStringLiteral("appointment-soon"));
    return act == QStringLiteral("open");
}

bool TasksModel::todayCronEnabled() const
{
    return Notifier::isCronEnabled(Notifier::kTasksTodayCronTag);
}

bool TasksModel::overdueCronEnabled() const
{
    return Notifier::isCronEnabled(Notifier::kTasksOverdueCronTag);
}

bool TasksModel::toggleTasksCron(const QString &mode)
{
    const QString exe = QCoreApplication::applicationFilePath();
    const bool isToday = (mode == QStringLiteral("today"));
    const QString tag = isToday ? Notifier::kTasksTodayCronTag : Notifier::kTasksOverdueCronTag;
    const QString flag = isToday ? QStringLiteral("--reminders-today")
                                 : QStringLiteral("--reminders-overdue");
    const QString cronLine = QStringLiteral("0 */4 * * * \"%1\" --tasks %2 %3").arg(exe, flag, tag);

    bool enabledNow = false;
    QString err;
    if (!Notifier::toggleCron(tag, cronLine, &enabledNow, &err)) {
        emit errorOccurred(err);
        return false;
    }
    emit cronChanged();
    emit notice(isToday
                    ? (enabledNow ? tr("Today's task reminders enabled (every 4 hrs).")
                                  : tr("Today's task reminders disabled."))
                    : (enabledNow ? tr("Overdue task reminders enabled (every 4 hrs).")
                                  : tr("Overdue task reminders disabled.")));
    return true;
}
