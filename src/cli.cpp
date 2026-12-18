#include "cli.h"
#include "corepaths.h"
#include "gitsync.h"
#include "hubbackend.h"
#include "notesmodel.h"
#include "notifier.h"
#include "remindersmodel.h"
#include "routinemodel.h"
#include "settings.h"
#include "tasksmodel.h"
#include "timersmodel.h"

#include <QCoreApplication>
#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTextStream>
#include <QThread>
#include <QTimer>

namespace {
QTextStream &out()
{
    static QTextStream stream(stdout);
    return stream;
}

QTextStream &err()
{
    static QTextStream stream(stderr);
    return stream;
}

void printMainHelp()
{
    out() << "Productivity Hub (productivity-hub)\n"
             "==========================\n"
             "Usage: productivity-hub [COMMAND|MODULE] [ARGS...]\n\n"
             "Commands:\n"
             "  open                         Open the Productivity Hub window\n"
             "  check [--json]               Validate data folder and print summary totals\n"
             "  tasks <subcmd> [--json]      Manage todo.txt (list|add|done|pri|depri|del|archive)\n"
             "  skill install [--json]       Install the bundled agent skill\n"
             "  --data-dir <path>            Override data root directory\n"
             "  -V, --version                Print version\n"
             "  -h, --help                   Show this help message\n\n"
             "Module Flags (legacy prod-hub parity):\n"
             "  -n, --notes   [opts...]      Notes Vault (-n, -s, -t, -v, -r, -qn, -vq)\n"
             "  -q, --quicknote [text]       Capture a quick note (or open dialog)\n"
             "  -t, --timers  [cmd args...]  Timers (countdown <t>, stopwatch, pomodoro <w> <b>, preset <name>)\n"
             "  -r, --routine [opts...]      Routine (--pomodoro, --notify, --status)\n"
             "  -k, --tasks   [opts...]      Tasks & Checklists (-l, -a, -c, -rt, -ro)\n"
             "  -m, --reminder [opts...]     Reminders (-a <time> <msg>, -l, -k <id>, -n)\n"
             "  -no, --notify [opts...]      Master Notify (--run, --startup, --toggle-cron, --status)\n"
             "  -s, --sync                   Run Git sync now\n"
             "  -a, --autosync               Toggle automatic Git sync\n"
             "  -l, --logs                   Open logs view\n";
    out().flush();
}

void printNotesHelp()
{
    out() << "Notes Vault Helper\n"
             "Usage: productivity-hub --notes [OPTIONS]\n"
             "  -n,  --new          Open New Note dialog\n"
             "  -v,  --view         Browse notes vault\n"
             "  -r,  --read         Browse notes preview\n"
             "  -s,  --search       Open full-text search\n"
             "  -t,  --tags         Browse notes by #tag\n"
             "  -qn, --quick        Jot a quick timestamped note\n"
             "  -vq, --view-quick   Search & copy quick notes\n";
    out().flush();
}

void printTimersHelp()
{
    out() << "QTimer Helper\n"
             "Usage: productivity-hub --timers [COMMAND] [ARGS...]\n"
             "  c, countdown <time>   Start a countdown (e.g. 10m, 1h30m)\n"
             "  s, stopwatch          Start a stopwatch\n"
             "  p, pomodoro <w> <b>   Start a Pomodoro (e.g. 25m 5m)\n"
             "  preset <name>         Run a saved preset by exact name\n";
    out().flush();
}

void printRoutineHelp()
{
    out() << "Routine Planner Helper\n"
             "Usage: productivity-hub --routine [OPTIONS]\n"
             "  --pomodoro   Launch Pomodoro timer UI directly\n"
             "  --notify     Desktop alert if tasks remain today\n"
             "  --status     Output plain text status for Waybar/tmux\n";
    out().flush();
}

void printTasksHelp()
{
    out() << "Tasks & Checklists Helper\n"
             "Usage: productivity-hub --tasks [OPTIONS]\n"
             "  -l,  --launch             Open Tasks workspace\n"
             "  -a,  --add                Open quick-add task focus\n"
             "  -c,  --checklists         Open Checklists view\n"
             "  -rt, --reminders-today    Check today's tasks and notify\n"
             "  -ro, --reminders-overdue  Check overdue tasks and notify\n\n"
             "Headless subcommands: productivity-hub tasks <list|add|done|pri|depri|del|archive> [--json]\n";
    out().flush();
}

void printRemindersHelp()
{
    out() << "Quick Reminders Helper\n"
             "Usage: productivity-hub --reminder [OPTIONS]\n"
             "  -a, --add <time> <msg>  Set a reminder (e.g. 15m \"Check oven\")\n"
             "  -l, --list              List active reminders\n"
             "  -k, --kill <id>         Cancel an active reminder by ID\n"
             "  -n, --notify            Desktop alert if reminders are active\n";
    out().flush();
}

void printNotifyHelp()
{
    out() << "Master Notifications Helper\n"
             "Usage: productivity-hub --notify [OPTIONS]\n"
             "  --run           Run all master notifications now\n"
             "  --startup       Wait 5s then run all master notifications\n"
             "  --toggle-cron   Toggle the 4-hourly master cron job\n"
             "  --status        Output 'ON' or 'OFF' for master cron status\n";
    out().flush();
}

int countPresetLines(const QString &presetsPath)
{
    QFile f(presetsPath);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text))
        return 0;
    int count = 0;
    while (!f.atEnd()) {
        if (!QString::fromUtf8(f.readLine()).trimmed().isEmpty())
            ++count;
    }
    return count;
}

void waitForPendingSync(GitSync &gitSync)
{
    if (!gitSync.syncing())
        return;
    QEventLoop loop;
    QTimer timeout;
    timeout.setSingleShot(true);
    QObject::connect(&gitSync, &GitSync::finished, &loop, &QEventLoop::quit);
    QObject::connect(&timeout, &QTimer::timeout, &loop, &QEventLoop::quit);
    timeout.start(15000);
    loop.exec();
}

int runCheck(CorePaths &paths, GitSync &gitSync, NotesModel &notes, RoutineModel &routine,
             TasksModel &tasks, RemindersModel &reminders, bool json)
{
    QJsonObject root;
    root.insert(QStringLiteral("ok"), true);
    root.insert(QStringLiteral("data_dir"), paths.suiteRoot());
    root.insert(QStringLiteral("autosync"), paths.autosyncEnabled());
    root.insert(QStringLiteral("git_remote"), gitSync.remoteUrl());
    root.insert(QStringLiteral("master_cron"), Notifier::isCronEnabled(Notifier::kMasterCronTag));
    root.insert(QStringLiteral("notes"), notes.totalNotesCount());
    root.insert(QStringLiteral("quick_notes"), notes.totalQuickNotesCount());

    QJsonObject routineObj;
    routineObj.insert(QStringLiteral("todo"), routine.todoCount());
    routineObj.insert(QStringLiteral("done"), routine.doneCount());
    routineObj.insert(QStringLiteral("skipped"), routine.skipCount());
    routineObj.insert(QStringLiteral("percent"), routine.progressPercent());
    root.insert(QStringLiteral("routine"), routineObj);

    QJsonObject tasksObj;
    tasksObj.insert(QStringLiteral("pending"), tasks.pendingCount());
    tasksObj.insert(QStringLiteral("today"), tasks.todayCount());
    tasksObj.insert(QStringLiteral("overdue"), tasks.overdueCount());
    tasksObj.insert(QStringLiteral("completed"), tasks.completedCount());
    tasksObj.insert(QStringLiteral("active_checklists"), tasks.activeChecklists().size());
    root.insert(QStringLiteral("tasks"), tasksObj);

    const int presetCount = countPresetLines(paths.presetsFile());
    root.insert(QStringLiteral("presets"), presetCount);
    root.insert(QStringLiteral("reminders"), reminders.activeReminders().size());

    if (json) {
        out() << QString::fromUtf8(QJsonDocument(root).toJson(QJsonDocument::Indented));
    } else {
        out() << "Data dir: " << paths.suiteRoot() << "\n"
              << "Notes: " << notes.totalNotesCount() << " (" << notes.totalQuickNotesCount() << " quick)\n"
              << routine.statusLine() << "\n"
              << "Tasks: " << tasks.pendingCount() << " pending ("
              << tasks.todayCount() << " today, " << tasks.overdueCount() << " overdue, "
              << tasks.completedCount() << " done)\n"
              << "Checklists: " << tasks.activeChecklists().size() << " active\n"
              << "Timer presets: " << presetCount << "\n"
              << "Active reminders: " << reminders.activeReminders().size() << "\n"
              << "Autosync: " << (paths.autosyncEnabled() ? "ON" : "OFF") << "\n";
    }
    out().flush();
    return 0;
}

int runSkillInstall(const QStringList &args)
{
    const bool json = args.contains(QStringLiteral("--json"));
    const QString directory = QDir::homePath() + QStringLiteral("/.agents/skills/productivity-hub");
    const QString target = directory + QStringLiteral("/SKILL.md");

    QFile source(QStringLiteral(":/skill/SKILL.md"));
    if (!source.open(QIODevice::ReadOnly)) {
        err() << "productivity-hub: bundled skill could not be read.\n";
        err().flush();
        return 1;
    }

    QString writeErr;
    if (!CorePaths::writeFileAtomically(target, source.readAll(), &writeErr)) {
        err() << "productivity-hub: " << writeErr << "\n";
        err().flush();
        return 1;
    }

    if (json) {
        QJsonObject obj;
        obj.insert(QStringLiteral("ok"), true);
        obj.insert(QStringLiteral("path"), target);
        out() << QString::fromUtf8(QJsonDocument(obj).toJson(QJsonDocument::Indented));
    } else {
        out() << "Installed productivity-hub skill at " << target << "\n";
    }
    out().flush();
    return 0;
}

int runTasksCli(const QStringList &subArgs, TasksModel &tasks)
{
    const bool json = subArgs.contains(QStringLiteral("--json"));
    QStringList clean;
    for (const QString &a : subArgs) {
        if (a != QStringLiteral("--json"))
            clean << a;
    }
    if (clean.isEmpty()) {
        printTasksHelp();
        return 0;
    }

    const QString cmd = clean.first();
    const QStringList rest = clean.mid(1);

    auto printJsonResult = [&](bool ok, const QString &msg, const QJsonValue &data = {}) {
        if (json) {
            QJsonObject o;
            o.insert(QStringLiteral("ok"), ok);
            if (!msg.isEmpty())
                o.insert(ok ? QStringLiteral("message") : QStringLiteral("error"), msg);
            if (!data.isUndefined() && !data.isNull())
                o.insert(QStringLiteral("items"), data);
            out() << QString::fromUtf8(QJsonDocument(o).toJson(QJsonDocument::Indented));
            out().flush();
        } else {
            if (ok && !msg.isEmpty()) {
                out() << msg << "\n";
                out().flush();
            } else if (!ok && !msg.isEmpty()) {
                err() << msg << "\n";
                err().flush();
            }
        }
        return ok ? 0 : 1;
    };

    if (cmd == QStringLiteral("list") || cmd == QStringLiteral("ls")) {
        const QVariantList items = tasks.itemsAsVariant(rest);
        if (json) {
            QJsonArray arr;
            for (const QVariant &v : items)
                arr.append(QJsonObject::fromVariantMap(v.toMap()));
            out() << QString::fromUtf8(QJsonDocument(arr).toJson(QJsonDocument::Indented));
        } else {
            for (const QVariant &v : items) {
                const QVariantMap m = v.toMap();
                out() << m.value(QStringLiteral("n")).toInt() << " "
                      << m.value(QStringLiteral("raw")).toString() << "\n";
            }
        }
        out().flush();
        return 0;
    }

    if (cmd == QStringLiteral("add") || cmd == QStringLiteral("a")) {
        const QString text = rest.join(QLatin1Char(' ')).trimmed();
        if (text.isEmpty())
            return printJsonResult(false, QStringLiteral("Usage: productivity-hub tasks add <text>"));
        const bool ok = tasks.addTask(text);
        return printJsonResult(ok, ok ? QStringLiteral("Task added.") : QStringLiteral("Failed to add task."));
    }

    if (cmd == QStringLiteral("done") || cmd == QStringLiteral("do")) {
        if (rest.isEmpty())
            return printJsonResult(false, QStringLiteral("Usage: productivity-hub tasks done <line_number>"));
        int doneCount = 0;
        for (const QString &r : rest) {
            if (tasks.toggleDone(r.toInt()))
                ++doneCount;
        }
        return printJsonResult(doneCount > 0, QStringLiteral("Marked %1 task(s) done.").arg(doneCount));
    }

    if (cmd == QStringLiteral("pri") || cmd == QStringLiteral("p")) {
        if (rest.size() < 2)
            return printJsonResult(false, QStringLiteral("Usage: productivity-hub tasks pri <line_number> <A-Z>"));
        const bool ok = tasks.setPriority(rest.at(0).toInt(), rest.at(1));
        return printJsonResult(ok, ok ? QStringLiteral("Priority updated.") : QStringLiteral("Invalid line or priority."));
    }

    if (cmd == QStringLiteral("depri") || cmd == QStringLiteral("dp")) {
        if (rest.isEmpty())
            return printJsonResult(false, QStringLiteral("Usage: productivity-hub tasks depri <line_number>"));
        const bool ok = tasks.setPriority(rest.at(0).toInt(), QString());
        return printJsonResult(ok, ok ? QStringLiteral("Priority removed.") : QStringLiteral("Invalid line."));
    }

    if (cmd == QStringLiteral("del") || cmd == QStringLiteral("rm")) {
        if (rest.isEmpty())
            return printJsonResult(false, QStringLiteral("Usage: productivity-hub tasks del <line_number>"));
        const bool ok = tasks.deleteTask(rest.at(0).toInt());
        return printJsonResult(ok, ok ? QStringLiteral("Task deleted.") : QStringLiteral("Invalid line."));
    }

    if (cmd == QStringLiteral("archive")) {
        const int count = tasks.archiveCompleted();
        return printJsonResult(true, QStringLiteral("Archived %1 completed task(s).").arg(count));
    }

    err() << "productivity-hub tasks: unknown subcommand '" << cmd << "'\n";
    err().flush();
    return 2;
}
} // namespace

bool Cli::isHeadlessInvocation(const QStringList &rawArgs)
{
    QStringList args = rawArgs;
    extractDataDirOverride(args);
    if (args.size() <= 1)
        return false;

    const QString cmd = args.at(1);
    const QString sub = args.value(2);

    if (cmd == QStringLiteral("--reminder-worker")
        || cmd == QStringLiteral("--timer-worker")
        || cmd == QStringLiteral("--sync-bg")
        || cmd == QStringLiteral("-h") || cmd == QStringLiteral("--help") || cmd == QStringLiteral("help")
        || cmd == QStringLiteral("-V") || cmd == QStringLiteral("--version") || cmd == QStringLiteral("version")
        || cmd == QStringLiteral("check") || cmd == QStringLiteral("summary")
        || cmd == QStringLiteral("tasks") || cmd == QStringLiteral("skill")
        || cmd == QStringLiteral("-s") || cmd == QStringLiteral("--sync")
        || cmd == QStringLiteral("-a") || cmd == QStringLiteral("--autosync")
        || cmd == QStringLiteral("-no") || cmd == QStringLiteral("--notify")) {
        return true;
    }
    if ((cmd == QStringLiteral("-q") || cmd == QStringLiteral("--quicknote")) && args.size() > 2)
        return true;
    if (sub == QStringLiteral("-h") || sub == QStringLiteral("--help") || sub == QStringLiteral("help"))
        return true;
    const bool hasDisplay = !qEnvironmentVariableIsEmpty("WAYLAND_DISPLAY")
                            || !qEnvironmentVariableIsEmpty("DISPLAY");
    if ((cmd == QStringLiteral("-r") || cmd == QStringLiteral("--routine"))
        && (sub == QStringLiteral("--status")
            || (sub == QStringLiteral("--notify") && !hasDisplay))) {
        return true;
    }
    if ((cmd == QStringLiteral("-k") || cmd == QStringLiteral("--tasks"))
        && !hasDisplay
        && (sub == QStringLiteral("-rt") || sub == QStringLiteral("--reminders-today")
            || sub == QStringLiteral("-ro") || sub == QStringLiteral("--reminders-overdue"))) {
        return true;
    }
    if ((cmd == QStringLiteral("-m") || cmd == QStringLiteral("--reminder"))
        && (sub == QStringLiteral("-l") || sub == QStringLiteral("--list")
            || sub == QStringLiteral("-k") || sub == QStringLiteral("--kill")
            || (sub == QStringLiteral("-n") && !hasDisplay)
            || sub == QStringLiteral("-a") || sub == QStringLiteral("--add"))) {
        return true;
    }
    return false;
}

QString Cli::extractDataDirOverride(QStringList &arguments)
{
    QString overrideDir;
    QStringList filtered;
    for (int i = 0; i < arguments.size(); ++i) {
        const QString &arg = arguments.at(i);
        if (arg == QStringLiteral("--data-dir") && i + 1 < arguments.size()) {
            overrideDir = arguments.at(++i);
        } else if (arg.startsWith(QStringLiteral("--data-dir="))) {
            overrideDir = arg.mid(11);
        } else {
            filtered << arg;
        }
    }
    arguments = filtered;
    return overrideDir;
}

Cli::ParseResult Cli::handleArguments(const QStringList &rawArgs)
{
    ParseResult result;
    QStringList args = rawArgs;
    result.dataDirOverride = extractDataDirOverride(args);

    if (args.size() <= 1) {
        result.guiAction = QStringLiteral("open");
        return result;
    }

    const QString cmd = args.at(1);
    const QStringList rest = args.mid(2);

    if (cmd == QStringLiteral("--reminder-worker")) {
        result.exitCode = rest.isEmpty() ? 1 : RemindersModel::runWorker(rest.first());
        return result;
    }

    if (cmd == QStringLiteral("open")) {
        result.guiAction = QStringLiteral("open");
        return result;
    }
    if (cmd == QStringLiteral("-h") || cmd == QStringLiteral("--help") || cmd == QStringLiteral("help")) {
        printMainHelp();
        result.exitCode = 0;
        return result;
    }
    if (cmd == QStringLiteral("-V") || cmd == QStringLiteral("--version") || cmd == QStringLiteral("version")) {
        out() << "productivity-hub 0.7.0\n";
        out().flush();
        result.exitCode = 0;
        return result;
    }
    if (cmd == QStringLiteral("skill")) {
        if (!rest.isEmpty() && rest.first() == QStringLiteral("install")) {
            result.exitCode = runSkillInstall(rest.mid(1));
        } else {
            err() << "productivity-hub: use 'productivity-hub skill install [--json]'\n";
            err().flush();
            result.exitCode = 2;
        }
        return result;
    }

    // Prepare headless models for non-GUI commands or pre-flight checks.
    Settings settings;
    CorePaths paths(&settings, result.dataDirOverride);

    if (cmd == QStringLiteral("check") || cmd == QStringLiteral("summary")) {
        GitSync gitSync(&paths);
        RoutineModel routine(&paths, nullptr);
        TasksModel tasks(&paths, nullptr);
        RemindersModel reminders(&paths);
        NotesModel notes(&paths, nullptr);
        result.exitCode = runCheck(paths, gitSync, notes, routine, tasks, reminders,
                                   rest.contains(QStringLiteral("--json")));
        return result;
    }

    if (cmd == QStringLiteral("tasks")) {
        GitSync gitSync(&paths);
        TasksModel tasks(&paths, &gitSync);
        result.exitCode = runTasksCli(rest, tasks);
        waitForPendingSync(gitSync);
        return result;
    }

    if (cmd == QStringLiteral("-s") || cmd == QStringLiteral("--sync")
        || cmd == QStringLiteral("--sync-bg")) {
        if (cmd == QStringLiteral("--sync-bg"))
            QThread::msleep(250);
        GitSync gitSync(&paths);
        paths.logEvent(cmd == QStringLiteral("--sync-bg")
                           ? QStringLiteral("Background close sync triggered")
                           : QStringLiteral("Force Sync triggered via CLI"));
        result.exitCode = gitSync.syncBlocking();
        return result;
    }

    if (cmd == QStringLiteral("-a") || cmd == QStringLiteral("--autosync")) {
        paths.toggleAutosync();
        Notifier::send(QStringLiteral("Productivity Hub"),
                       paths.autosyncEnabled() ? QStringLiteral("Autosync Enabled")
                                               : QStringLiteral("Autosync Disabled"),
                       QStringLiteral("normal"), 3000);
        result.exitCode = 0;
        return result;
    }

    if (cmd == QStringLiteral("-l") || cmd == QStringLiteral("--logs")) {
        result.guiAction = QStringLiteral("logs");
        return result;
    }

    if (cmd == QStringLiteral("-q") || cmd == QStringLiteral("--quicknote")) {
        if (!rest.isEmpty()) {
            GitSync gitSync(&paths);
            NotesModel notes(&paths, &gitSync);
            result.exitCode = notes.addQuickNote(rest.join(QLatin1Char(' '))) ? 0 : 1;
            waitForPendingSync(gitSync);
            return result;
        }
        result.guiAction = QStringLiteral("quicknote");
        return result;
    }

    if (cmd == QStringLiteral("-n") || cmd == QStringLiteral("--notes")) {
        const QString sub = rest.value(0);
        if (sub == QStringLiteral("-h") || sub == QStringLiteral("--help")) {
            printNotesHelp();
            result.exitCode = 0;
            return result;
        }
        if (sub == QStringLiteral("-qn") || sub == QStringLiteral("--quick")) {
            result.guiAction = QStringLiteral("quicknote");
        } else if (sub == QStringLiteral("-n") || sub == QStringLiteral("--new")) {
            result.guiAction = QStringLiteral("notes");
            result.guiArg = QStringLiteral("new");
        } else if (sub == QStringLiteral("-s") || sub == QStringLiteral("--search")) {
            result.guiAction = QStringLiteral("notes");
            result.guiArg = QStringLiteral("search");
        } else if (sub == QStringLiteral("-t") || sub == QStringLiteral("--tags")) {
            result.guiAction = QStringLiteral("notes");
            result.guiArg = QStringLiteral("tags");
        } else if (sub == QStringLiteral("-vq") || sub == QStringLiteral("--view-quick")) {
            result.guiAction = QStringLiteral("notes");
            result.guiArg = QStringLiteral("quick");
        } else {
            result.guiAction = QStringLiteral("notes");
        }
        return result;
    }

    if (cmd == QStringLiteral("-r") || cmd == QStringLiteral("--routine")) {
        const QString sub = rest.value(0);
        if (sub == QStringLiteral("-h") || sub == QStringLiteral("--help")) {
            printRoutineHelp();
            result.exitCode = 0;
            return result;
        }
        if (sub == QStringLiteral("--status")) {
            RoutineModel routine(&paths);
            out() << routine.statusLine() << "\n";
            out().flush();
            result.exitCode = 0;
            return result;
        }
        if (sub == QStringLiteral("--notify")) {
            RoutineModel routine(&paths);
            if (routine.notifyIfRemaining(true)) {
                result.guiAction = QStringLiteral("routine");
                return result;
            }
            result.exitCode = 0;
            return result;
        }
        if (sub == QStringLiteral("--pomodoro")) {
            result.guiAction = QStringLiteral("routine");
            result.guiArg = QStringLiteral("pomodoro");
            return result;
        }
        result.guiAction = QStringLiteral("routine");
        return result;
    }

    if (cmd == QStringLiteral("-k") || cmd == QStringLiteral("--tasks")) {
        const QString sub = rest.value(0);
        if (sub == QStringLiteral("-h") || sub == QStringLiteral("--help")) {
            printTasksHelp();
            result.exitCode = 0;
            return result;
        }
        if (sub == QStringLiteral("-rt") || sub == QStringLiteral("--reminders-today")
            || sub == QStringLiteral("-ro") || sub == QStringLiteral("--reminders-overdue")) {
            TasksModel tasks(&paths);
            const QString mode = (sub == QStringLiteral("-rt") || sub == QStringLiteral("--reminders-today"))
                                     ? QStringLiteral("today")
                                     : QStringLiteral("overdue");
            if (tasks.notifyReminders(mode, true)) {
                result.guiAction = QStringLiteral("tasks");
                return result;
            }
            result.exitCode = 0;
            return result;
        }
        if (sub == QStringLiteral("-a") || sub == QStringLiteral("--add")) {
            result.guiAction = QStringLiteral("tasks");
            result.guiArg = QStringLiteral("add");
            return result;
        }
        if (sub == QStringLiteral("-c") || sub == QStringLiteral("--checklists")) {
            result.guiAction = QStringLiteral("tasks");
            result.guiArg = QStringLiteral("checklists");
            return result;
        }
        result.guiAction = QStringLiteral("tasks");
        return result;
    }

    if (cmd == QStringLiteral("-t") || cmd == QStringLiteral("--timers")) {
        const QString sub = rest.value(0);
        if (sub == QStringLiteral("-h") || sub == QStringLiteral("--help") || sub == QStringLiteral("help")) {
            printTimersHelp();
            result.exitCode = 0;
            return result;
        }
        result.guiAction = QStringLiteral("timers");
        if (!sub.isEmpty())
            result.guiArg = rest.join(QLatin1Char('|'));
        return result;
    }

    if (cmd == QStringLiteral("-m") || cmd == QStringLiteral("--reminder")) {
        const QString sub = rest.value(0);
        if (sub == QStringLiteral("-h") || sub == QStringLiteral("--help")) {
            printRemindersHelp();
            result.exitCode = 0;
            return result;
        }
        if (sub == QStringLiteral("-l") || sub == QStringLiteral("--list")) {
            RemindersModel reminders(&paths);
            const QStringList lines = reminders.listLines();
            if (lines.isEmpty())
                out() << "No active reminders.\n";
            else
                out() << lines.join(QLatin1Char('\n')) << "\n";
            out().flush();
            result.exitCode = 0;
            return result;
        }
        if (sub == QStringLiteral("-k") || sub == QStringLiteral("--kill")) {
            if (rest.size() < 2) {
                err() << "Usage: productivity-hub --reminder --kill <id>\n";
                err().flush();
                result.exitCode = 1;
                return result;
            }
            RemindersModel reminders(&paths);
            result.exitCode = reminders.cancelReminder(rest.at(1).toInt()) ? 0 : 1;
            return result;
        }
        if (sub == QStringLiteral("-n") || sub == QStringLiteral("--notify")) {
            RemindersModel reminders(&paths);
            if (reminders.notifySummary(true)) {
                result.guiAction = QStringLiteral("reminders");
                return result;
            }
            result.exitCode = 0;
            return result;
        }
        if (sub == QStringLiteral("-a") || sub == QStringLiteral("--add")) {
            if (rest.size() < 3) {
                err() << "Usage: productivity-hub --reminder --add <time> <message>\n";
                err().flush();
                result.exitCode = 1;
                return result;
            }
            RemindersModel reminders(&paths);
            const QString timeExpr = rest.at(1);
            const QString msg = rest.mid(2).join(QLatin1Char(' '));
            result.exitCode = reminders.addReminder(timeExpr, msg) ? 0 : 1;
            return result;
        }
        result.guiAction = QStringLiteral("reminders");
        return result;
    }

    if (cmd == QStringLiteral("-no") || cmd == QStringLiteral("--notify")) {
        const QString sub = rest.value(0);
        if (sub == QStringLiteral("-h") || sub == QStringLiteral("--help")) {
            printNotifyHelp();
            result.exitCode = 0;
            return result;
        }
        if (sub == QStringLiteral("--status")) {
            out() << (Notifier::isCronEnabled(Notifier::kMasterCronTag) ? "ON\n" : "OFF\n");
            out().flush();
            result.exitCode = 0;
            return result;
        }
        if (sub == QStringLiteral("--toggle-cron")) {
            GitSync gitSync(&paths);
            RoutineModel routine(&paths, &gitSync);
            TasksModel tasks(&paths, &gitSync);
            RemindersModel reminders(&paths);
            HubBackend hub(&paths, &gitSync, nullptr, &routine, &tasks, &reminders);
            result.exitCode = hub.toggleMasterCron() ? 0 : 1;
            return result;
        }
        if (sub == QStringLiteral("--startup")) {
            QThread::sleep(5);
        }
        GitSync gitSync(&paths);
        RoutineModel routine(&paths, &gitSync);
        TasksModel tasks(&paths, &gitSync);
        RemindersModel reminders(&paths);
        HubBackend hub(&paths, &gitSync, nullptr, &routine, &tasks, &reminders);
        hub.runMasterCheck(false);
        waitForPendingSync(gitSync);
        result.exitCode = 0;
        return result;
    }

    err() << "productivity-hub: unknown option '" << cmd << "'\nTry 'productivity-hub --help' for usage.\n";
    err().flush();
    result.exitCode = 2;
    return result;
}
