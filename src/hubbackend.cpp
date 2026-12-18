#include "hubbackend.h"
#include "corepaths.h"
#include "filepicker.h"
#include "gitsync.h"
#include "notifier.h"
#include "remindersmodel.h"
#include "routinemodel.h"
#include "tasksmodel.h"

#include <QCoreApplication>
#include <QFile>
#include <QStandardPaths>
#include <QVariantMap>

HubBackend::HubBackend(CorePaths *paths, GitSync *gitSync, FilePicker *filePicker,
                       RoutineModel *routine, TasksModel *tasks, RemindersModel *reminders,
                       QObject *parent)
    : QObject(parent),
      m_paths(paths),
      m_gitSync(gitSync),
      m_filePicker(filePicker),
      m_routine(routine),
      m_tasks(tasks),
      m_reminders(reminders)
{
    if (m_paths) {
        connect(m_paths, &CorePaths::pathsChanged, this, &HubBackend::refreshLogs);
        connect(m_paths, &CorePaths::logUpdated, this, &HubBackend::refreshLogs);
        refreshLogs();
    }
    if (m_gitSync)
        connect(m_gitSync, &GitSync::stateChanged, this, &HubBackend::refreshLogs);
    refreshDependencies();
}

bool HubBackend::masterCronEnabled() const
{
    return Notifier::isCronEnabled(Notifier::kMasterCronTag);
}

void HubBackend::browseDataFolder()
{
    if (!m_filePicker || !m_paths) {
        emit errorOccurred(tr("Folder chooser is unavailable. Enter the path manually."));
        return;
    }

    m_filePicker->openDirectory(
        tr("Select Productivity Hub Data Folder"),
        m_paths->suiteRoot(),
        [this](bool accepted, const QString &path, const QString &error) {
            if (!accepted) {
                if (!error.isEmpty())
                    emit errorOccurred(error);
                return;
            }
            applyDataFolder(path);
        });
}

bool HubBackend::applyDataFolder(const QString &path)
{
    if (!m_paths)
        return false;
    QString err;
    if (!m_paths->setDataRoot(path, &err)) {
        emit errorOccurred(err);
        return false;
    }
    emit notice(tr("Data folder updated to %1").arg(m_paths->suiteRoot()));
    return true;
}

bool HubBackend::toggleMasterCron(const QString &schedule)
{
    QString cronExpr = QStringLiteral("0 */4 * * *");
    QString schedLabel = tr("every 4 hrs");
    if (schedule == QStringLiteral("1h")) {
        cronExpr = QStringLiteral("0 * * * *");
        schedLabel = tr("hourly");
    } else if (schedule == QStringLiteral("2h")) {
        cronExpr = QStringLiteral("0 */2 * * *");
        schedLabel = tr("every 2 hrs");
    } else if (schedule == QStringLiteral("daily")) {
        cronExpr = QStringLiteral("0 9 * * *");
        schedLabel = tr("daily at 09:00");
    }

    const QString exe = QCoreApplication::applicationFilePath();
    const QString cronLine =
        QStringLiteral("%1 \"%2\" --notify --run %3").arg(cronExpr, exe, Notifier::kMasterCronTag);
    bool enabledNow = false;
    QString err;
    if (!Notifier::toggleCron(Notifier::kMasterCronTag, cronLine, &enabledNow, &err)) {
        emit errorOccurred(err);
        return false;
    }
    emit cronChanged();
    const QString msg = enabledNow ? tr("Master reminders enabled (%1).").arg(schedLabel)
                                   : tr("Master reminders disabled.");
    Notifier::send(tr("Master Reminders"), msg, QStringLiteral("normal"), 3000);
    emit notice(msg);
    if (m_paths)
        m_paths->logEvent(msg);
    return true;
}

void HubBackend::sendTestNotification()
{
    Notifier::playSound();
    const bool ok = Notifier::send(
        tr("Test Notification"),
        tr("Productivity Hub desktop notifications are working!"),
        QStringLiteral("normal"),
        3000);
    if (ok)
        emit notice(tr("Test notification sent."));
    else
        emit errorOccurred(tr("Failed to send desktop notification (check notify-send / D-Bus)."));
}

void HubBackend::runMasterCheck(bool /*interactiveActions*/)
{
    if (m_paths)
        m_paths->logEvent(QStringLiteral("productivity-hub: Dispatching master notifications."));

    // Always dispatch non-blocking in master check so multiple alerts appear together.
    int sent = 0;
    if (m_tasks) {
        if (m_tasks->notifyReminders(QStringLiteral("overdue"), false))
            ++sent;
        if (m_tasks->notifyReminders(QStringLiteral("today"), false))
            ++sent;
    }
    if (m_routine && m_routine->notifyIfRemaining(false))
        ++sent;
    if (m_reminders && m_reminders->notifySummary(false))
        ++sent;

    if (m_gitSync && m_paths && m_paths->autosyncEnabled()) {
        m_paths->logEvent(QStringLiteral("productivity-hub: Initiating background autosync."));
        m_gitSync->autoSync();
    }
    emit notice(sent > 0
                    ? tr("Sent %1 master notification(s).").arg(sent)
                    : tr("Master check complete: no pending alerts."));
}

QString HubBackend::readTail(const QString &path, int maxBytes)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return {};
    if (f.size() > maxBytes)
        f.seek(f.size() - maxBytes);
    QByteArray data = f.readAll();
    int offset = 0;
    while (offset < data.size() && (static_cast<unsigned char>(data.at(offset)) & 0xC0) == 0x80)
        ++offset;
    return QString::fromUtf8(data.constData() + offset, data.size() - offset);
}

void HubBackend::refreshLogs()
{
    if (!m_paths)
        return;
    m_hubLogText = readTail(m_paths->hubLogFile());
    m_syncLogText = m_gitSync ? m_gitSync->logText() : readTail(m_paths->syncLogFile());
    emit logsChanged();
}

void HubBackend::refreshDependencies()
{
    QVariantList list;
    auto addEntry = [&list](const QString &name, const QString &purpose, bool required,
                            const QStringList &candidates, const QString &explicitPath = {}) {
        QString found = explicitPath;
        if (found.isEmpty()) {
            for (const QString &c : candidates) {
                const QString exe = QStandardPaths::findExecutable(c);
                if (!exe.isEmpty()) {
                    found = c;
                    break;
                }
            }
        }
        QVariantMap m;
        m.insert(QStringLiteral("name"), name);
        m.insert(QStringLiteral("purpose"), purpose);
        m.insert(QStringLiteral("required"), required);
        m.insert(QStringLiteral("available"), !found.isEmpty());
        m.insert(QStringLiteral("detail"), found);
        list << m;
    };

    addEntry(QStringLiteral("git"), tr("Cloud sync"), true, {QStringLiteral("git")});
    addEntry(QStringLiteral("notify-send"), tr("Desktop alerts"), false, {QStringLiteral("notify-send")});
    addEntry(QStringLiteral("crontab"), tr("Scheduled reminders"), false, {QStringLiteral("crontab")});
    addEntry(QStringLiteral("clipboard"), tr("Quick note copy"), false,
             {QStringLiteral("wl-copy"), QStringLiteral("xclip"), QStringLiteral("xsel")});
    addEntry(QStringLiteral("audio"), tr("Timer & reminder sound"), false,
             {QStringLiteral("paplay"), QStringLiteral("pw-play"), QStringLiteral("mpv"), QStringLiteral("ogg123")});
    addEntry(QStringLiteral("$EDITOR"), tr("External note editing"), false, {},
             CorePaths::editorExecutable());

    m_dependencies = list;
    emit dependenciesChanged();
}

bool HubBackend::installDependencies()
{
    QString distro;
    QString distroLike;
    QFile osRelease(QStringLiteral("/etc/os-release"));
    if (osRelease.open(QIODevice::ReadOnly | QIODevice::Text)) {
        while (!osRelease.atEnd()) {
            const QString line = QString::fromUtf8(osRelease.readLine()).trimmed();
            if (line.startsWith(QStringLiteral("ID=")))
                distro = line.mid(3).remove(QLatin1Char('"')).toLower();
            else if (line.startsWith(QStringLiteral("ID_LIKE=")))
                distroLike = line.mid(8).remove(QLatin1Char('"')).toLower();
        }
    }

    QString installCmd;
    if ((distro.contains(QStringLiteral("arch")) || distroLike.contains(QStringLiteral("arch"))
         || QFile::exists(QStringLiteral("/etc/arch-release")))
        && !QStandardPaths::findExecutable(QStringLiteral("pacman")).isEmpty()) {
        installCmd = QStringLiteral(
            "sudo pacman -S --needed base-devel qt6-base qt6-declarative qt6-svg git libnotify cronie");
    } else if ((distro == QStringLiteral("debian") || distro == QStringLiteral("ubuntu")
                || distro == QStringLiteral("linuxmint") || distro == QStringLiteral("pop")
                || distro == QStringLiteral("elementary") || distro == QStringLiteral("zorin")
                || distro == QStringLiteral("kali") || distro == QStringLiteral("neon")
                || distroLike.contains(QStringLiteral("debian"))
                || distroLike.contains(QStringLiteral("ubuntu"))
                || QFile::exists(QStringLiteral("/etc/debian_version")))
               && !QStandardPaths::findExecutable(QStringLiteral("apt-get")).isEmpty()) {
        installCmd = QStringLiteral(
            "sudo apt-get update && sudo apt-get install -y --no-install-recommends "
            "g++ make qmake6 qt6-base-dev qt6-declarative-dev "
            "qml6-module-qtquick qml6-module-qtquick-window "
            "qml6-module-qtquick-controls qml6-module-qtquick-layouts "
            "qml6-module-qtquick-templates qml6-module-qtqml-models "
            "qml6-module-qtqml-workerscript libxkbcommon-dev "
            "git libnotify-bin cron");
    } else if ((distro == QStringLiteral("fedora") || distro == QStringLiteral("rhel")
                || distro == QStringLiteral("centos") || distro == QStringLiteral("rocky")
                || distro == QStringLiteral("almalinux")
                || distroLike.contains(QStringLiteral("fedora"))
                || distroLike.contains(QStringLiteral("rhel"))
                || QFile::exists(QStringLiteral("/etc/fedora-release"))
                || QFile::exists(QStringLiteral("/etc/redhat-release")))
               && !QStandardPaths::findExecutable(QStringLiteral("dnf")).isEmpty()) {
        installCmd = QStringLiteral(
            "sudo dnf install -y gcc-c++ make rpm-build qt6-qtbase-devel qt6-qtdeclarative-devel git libnotify cronie");
    } else if ((distro.contains(QStringLiteral("suse")) || distroLike.contains(QStringLiteral("suse"))
                || QFile::exists(QStringLiteral("/etc/SuSE-release")))
               && !QStandardPaths::findExecutable(QStringLiteral("zypper")).isEmpty()) {
        installCmd = QStringLiteral(
            "sudo zypper install -y gcc-c++ make rpm-build qt6-base-devel qt6-declarative-devel git libnotify-tools cron");
    } else {
        emit errorOccurred(tr("Unsupported distribution for automatic install. Run ./bin/check-deps for details."));
        return false;
    }

    const QString script = installCmd
        + QStringLiteral("; echo ''; echo 'Finished. Press Enter to close...'; read _");
    QString err;
    if (!CorePaths::launchInTerminal(QStringLiteral("Install Dependencies"),
                                     {QStringLiteral("sh"), QStringLiteral("-c"), script}, &err)) {
        emit errorOccurred(err);
        return false;
    }
    emit notice(tr("Launched dependency installer in terminal. Click Re-check once finished."));
    return true;
}

QString HubBackend::manualText(const QString &topic) const
{
    if (topic == QStringLiteral("notes")) {
        return tr(
            "Notes Vault & Quick Notes\n"
            "=========================\n"
            "• Markdown Vault: Store .md notes in nested folders under data/notes/.\n"
            "• Create Note: Choose a title and existing or new folder; filenames are slugified.\n"
            "• Full-Text Search: Search across every .md note and jump directly to matching lines.\n"
            "• #Tag Browser: Indexes inline #tags by frequency across the vault.\n"
            "• Quick Notes: Capture timestamped notes into quick-notes.txt and click to copy.\n\n"
            "CLI Flags: productivity-hub -n | productivity-hub -q | productivity-hub --notes --search|--tags|--quick|--view-quick");
    }
    if (topic == QStringLiteral("timers")) {
        return tr(
            "Timers, Stopwatch & Pomodoro\n"
            "============================\n"
            "• Countdown: Accepts 10m, 1h30m, 45s, or bare minutes (e.g. 15 -> 15m).\n"
            "• Stopwatch: Tracks elapsed HH:MM:SS with lap recording.\n"
            "• Pomodoro: Classic 25m/5m or custom intervals with cycle counter.\n"
            "• Presets: Saved as <name>|<seconds> in data/timers/presets.txt.\n"
            "• Status Bar Integration: Updates /tmp/qtimer.status and state/timer.status.\n\n"
            "CLI: productivity-hub -t countdown 15m | stopwatch | pomodoro 25m 5m | preset \"Tea (5m)\"");
    }
    if (topic == QStringLiteral("routine")) {
        return tr(
            "Daily Routine & Habit Tracker\n"
            "=============================\n"
            "• Automatic Rollover: Logs yesterday's DONE, MISSED, and SKIPPED tasks to history.log.\n"
            "• Smart @Tags: @Daily, @Weekday, @Weekend, @Mon..@Sun (untagged runs daily).\n"
            "• Shortcuts: Space/Enter Done | S Skip | A Add | E Edit | X Delete | Z Undo | R Reorder | P Pomodoro | T Streaks | H History.\n"
            "• Streaks: Counts consecutive DONE days across history.log.\n\n"
            "CLI: productivity-hub -r [--pomodoro | --notify | --status]");
    }
    if (topic == QStringLiteral("tasks")) {
        return tr(
            "Native Tasks (todo.txt) & Checklists\n"
            "====================================\n"
            "• Self-contained todo.txt engine (no tuxedo dependency).\n"
            "• Supports (A–Z) priorities, +projects, @contexts, due:YYYY-MM-DD (today, tomorrow, +3d), t: threshold dates, rec: recurrence, and done.txt archiving.\n"
            "• Checklists: Start from templates or blank lists, sort unchecked above checked, and export unchecked items as +checklist @<name>.\n\n"
            "CLI: productivity-hub tasks list|add|done|pri|depri|del|archive [--json] | productivity-hub -k [-a|-c|-rt|-ro]");
    }
    if (topic == QStringLiteral("reminders")) {
        return tr(
            "Background Quick Reminders\n"
            "==========================\n"
            "• Accepts 15m, 2h, 30s, bare minutes (45), or clock times (14:30, 5pm).\n"
            "• Detached worker survives closing the main window and writes state/reminders/*.job.\n"
            "• Critical alerts offer 'Snooze 10m' and 'Dismiss' actions.\n"
            "• Type k<id> in the time field (e.g. k1) to cancel reminder [1] quickly.\n\n"
            "CLI: productivity-hub -m --add 15m \"Check oven\" | --list | --kill 1 | --notify");
    }
    if (topic == QStringLiteral("notify")) {
        return tr(
            "Master Notifications & Cron\n"
            "===========================\n"
            "• Runs overdue tasks, today's tasks, incomplete routine tasks, active reminders, and background autosync.\n"
            "• Toggle 4-hourly cron schedule (# PRODUCTIVITY_HUB_MASTER_CRON) from Sync & Settings.\n\n"
            "CLI: productivity-hub -no --run | --startup | --toggle-cron | --status");
    }
    return tr(
        "Productivity Hub Overview\n"
        "=========================\n"
        "• Switch tabs with keys 1–6: Notes, Routine, Tasks, Timers, Reminders, Sync & Settings.\n"
        "• Configure your data directory anytime in Tab 6 (default: ~/.productivity-suite).\n"
        "• Enable Autosync to commit & push changes to your Git remote automatically.\n"
        "• Press '?' anywhere for keyboard shortcuts, or 'Ctrl + / - / 0' to scale text.\n\n"
        "Agent CLI: productivity-hub check --json | productivity-hub skill install [--json]");
}
