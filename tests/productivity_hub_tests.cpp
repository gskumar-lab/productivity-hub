#include <QDir>
#include <QFile>
#include <QLockFile>
#include <QProcess>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QtTest>

#include "cli.h"
#include "corepaths.h"
#include "portalfilepicker.h"
#include "gitsync.h"
#include "hubbackend.h"
#include "notesmodel.h"
#include "notifier.h"
#include "remindersmodel.h"
#include "routinemodel.h"
#include "settings.h"
#include "tasksmodel.h"
#include "theme.h"
#include "timersmodel.h"
#include "translator.h"

class ProductivityHubTests : public QObject {
    Q_OBJECT

private slots:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
    }

    void themeFallsBackToDefaults()
    {
        QTemporaryDir dir;
        Theme theme(QStringLiteral("productivity-hub-test"), dir.path());
        QCOMPARE(theme.accent(), QColor(QStringLiteral("#FFD60A")));
        QCOMPARE(theme.accentForeground(), QColor(QStringLiteral("#000000")));
        QCOMPARE(theme.radius(), 0);
    }

    void themeReadsColorsToml()
    {
        QTemporaryDir dir;
        QDir(dir.path()).mkpath(QStringLiteral("theme"));
        writeFile(dir.path() + QStringLiteral("/theme/colors.toml"),
                  "mode = \"light\"\n"
                  "accent = \"#112233\"\n"
                  "background = \"#fafafa\"\n"
                  "red = \"#cc2244\"\n");

        Theme theme(QStringLiteral("productivity-hub-test"), dir.path());
        QCOMPARE(theme.mode(), QStringLiteral("light"));
        QCOMPARE(theme.isDark(), false);
        QCOMPARE(theme.accent(), QColor(QStringLiteral("#112233")));
        QCOMPARE(theme.accentForeground(), QColor(QStringLiteral("#ffffff")));
        QCOMPARE(theme.background(), QColor(QStringLiteral("#fafafa")));
        QCOMPARE(theme.red(), QColor(QStringLiteral("#cc2244")));
    }

    void themeFollowsHyprlandRounding()
    {
        QTemporaryDir dir;
        const QString response = dir.filePath(QStringLiteral("response.json"));
        const QString command = dir.filePath(QStringLiteral("hyprctl"));
        writeFile(command, "#!/bin/sh\ncat '" + response.toUtf8() + "'\n");
        QVERIFY(QFile::setPermissions(command,
                                      QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner));
        writeFile(response, "{\"int\":0}");

        Theme theme(QStringLiteral("productivity-hub-test"), dir.path(), nullptr, command);
        QCOMPARE(theme.radius(), 0);
        writeFile(response, "{\"int\":6}");
        QTRY_COMPARE(theme.radius(), 6);
    }

    void translatorFallsBackAndReplacesPlurals()
    {
        QTemporaryDir dir;
        Translator fallback(dir.path() + QStringLiteral("/language"), dir.path());
        QCOMPARE(fallback.language(), QStringLiteral("en"));
        QVERIFY(fallback.translate("Main", "Save").isNull());

        writeFile(dir.path() + QStringLiteral("/language"), "pt-BR\n");
        writeFile(dir.path() + QStringLiteral("/pt.json"),
                  R"({"Save": "Guardar", "Open": "Abrir"})");
        writeFile(dir.path() + QStringLiteral("/pt-BR.json"),
                  R"({"Save": "Salvar"})");
        writeFile(dir.path() + QStringLiteral("/en.json"),
                  R"({"%n tasks": {"one": "%n task", "other": "%n tasks"}})");

        Translator translator(dir.path() + QStringLiteral("/language"), dir.path());
        QCOMPARE(translator.language(), QStringLiteral("pt-BR"));
        QCOMPARE(translator.translate("Main", "Save"), QStringLiteral("Salvar"));
        QCOMPARE(translator.translate("Main", "Open"), QStringLiteral("Abrir"));
        QCOMPARE(translator.translate("Main", "%n tasks", nullptr, 3), QStringLiteral("3 tasks"));
        QCOMPARE(Translator::pluralCategory(QStringLiteral("ar"), 11), QStringLiteral("many"));
        QCOMPARE(Translator::pluralCategory(QStringLiteral("ja"), 1), QStringLiteral("other"));
    }

    void settingsPersistsDataDir()
    {
        const QString appName = QStringLiteral("productivity-hub-settings-test-%1").arg(QCoreApplication::applicationPid());
        {
            Settings s(appName);
            s.setDataDir(QStringLiteral("/tmp/custom-productivity-hub-data/"));
            s.setActiveTab(3);
            QCOMPARE(s.dataDir(), QStringLiteral("/tmp/custom-productivity-hub-data"));
            QCOMPARE(s.activeTab(), 3);
        }
        {
            Settings reloaded(appName);
            QCOMPARE(reloaded.dataDir(), QStringLiteral("/tmp/custom-productivity-hub-data"));
            QCOMPARE(reloaded.activeTab(), 3);
            reloaded.setDataDir(QString());
            QVERIFY(reloaded.dataDir().isEmpty());
        }
    }

    void corePathsPrecedenceAndSwitching()
    {
        QTemporaryDir dir1;
        QTemporaryDir dir2;
        const QString appName = QStringLiteral("productivity-hub-paths-test-%1").arg(QCoreApplication::applicationPid());
        Settings settings(appName);
        settings.setDataDir(dir1.path());

        CorePaths paths(&settings);
        QCOMPARE(paths.suiteRoot(), QDir::cleanPath(dir1.path()));
        QVERIFY(QFileInfo::exists(paths.notesDir()));
        QVERIFY(QFileInfo::exists(paths.routineDir()));
        QVERIFY(QFileInfo::exists(paths.activeChecklistsDir()));
        QVERIFY(QFileInfo::exists(paths.timersDir()));
        QVERIFY(QFileInfo::exists(paths.remindersDir()));

        QCOMPARE(paths.autosyncEnabled(), false);
        QVERIFY(paths.toggleAutosync());
        QCOMPARE(paths.autosyncEnabled(), true);
        QVERIFY(paths.toggleAutosync());
        QCOMPARE(paths.autosyncEnabled(), false);

        QString err;
        QVERIFY(paths.setDataRoot(dir2.path(), &err));
        QCOMPARE(paths.suiteRoot(), QDir::cleanPath(dir2.path()));
        QCOMPARE(settings.dataDir(), QDir::cleanPath(dir2.path()));
        QVERIFY(CorePaths::writeFileAtomically(paths.todoFile(), "(A) Test task\n", &err));
        QVERIFY(QFileInfo::exists(paths.todoFile()));

        paths.logEvent(QStringLiteral("Test event"));
        QFile logFile(paths.hubLogFile());
        QVERIFY(logFile.open(QIODevice::ReadOnly));
        QVERIFY(QString::fromUtf8(logFile.readAll()).contains(QStringLiteral("Test event")));
    }

    void notifierCrontabHelpers()
    {
        const QString base = QStringLiteral("0 * * * * /usr/bin/echo keep\n");
        QCOMPARE(Notifier::hasCronTag(base, Notifier::kMasterCronTag), false);

        bool added = false;
        const QString withMaster = Notifier::toggleCronTagInText(
            base, Notifier::kMasterCronTag,
            QStringLiteral("0 */4 * * * /usr/bin/productivity-hub --notify --run"), &added);
        QCOMPARE(added, true);
        QCOMPARE(Notifier::hasCronTag(withMaster, Notifier::kMasterCronTag), true);
        QVERIFY(withMaster.contains(QStringLiteral("/usr/bin/echo keep")));

        bool removed = true;
        const QString withoutMaster = Notifier::toggleCronTagInText(
            withMaster, Notifier::kMasterCronTag, QString(), &removed);
        QCOMPARE(removed, false);
        QCOMPARE(Notifier::hasCronTag(withoutMaster, Notifier::kMasterCronTag), false);
        QVERIFY(withoutMaster.contains(QStringLiteral("/usr/bin/echo keep")));
    }

    void gitSyncInitPushPullAndConflict()
    {
        QTemporaryDir rootDir;
        const QString bareRemote = rootDir.filePath(QStringLiteral("remote.git"));
        QVERIFY(runGit(rootDir.path(), {QStringLiteral("init"), QStringLiteral("--bare"), bareRemote}));

        const QString suiteA = rootDir.filePath(QStringLiteral("suiteA"));
        const QString suiteB = rootDir.filePath(QStringLiteral("suiteB"));
        CorePaths pathsA(nullptr, suiteA);
        CorePaths pathsB(nullptr, suiteB);

        // Initial commit + push from A
        writeFile(pathsA.todoFile(), "Task from A\n");
        GitSync syncA(&pathsA);
        syncA.setRemoteUrl(bareRemote, false);
        QCOMPARE(syncA.syncBlocking(), 0);
        QCOMPARE(syncA.hasRemote(), true);

        // B pulls A's commit
        GitSync syncB(&pathsB);
        syncB.setRemoteUrl(bareRemote, false);
        QCOMPARE(syncB.syncBlocking(), 0);
        QFile todoB(pathsB.todoFile());
        QVERIFY(todoB.open(QIODevice::ReadOnly));
        QVERIFY(QString::fromUtf8(todoB.readAll()).contains(QStringLiteral("Task from A")));
        todoB.close();

        // Create divergence: B pushes an edit, A edits same file locally, then A auto-syncs (local wins)
        writeFile(pathsB.todoFile(), "Remote edit from B\n");
        QCOMPARE(syncB.syncBlocking(), 0);

        writeFile(pathsA.todoFile(), "Local edit from A\n");
        QVERIFY(pathsA.setAutosyncEnabled(true));
        QSignalSpy finishedSpy(&syncA, &GitSync::finished);
        syncA.autoSync();
        QTRY_VERIFY_WITH_TIMEOUT(finishedSpy.count() >= 1, 10000);
        QCOMPARE(finishedSpy.last().at(0).toBool(), true);

        QFile todoA(pathsA.todoFile());
        QVERIFY(todoA.open(QIODevice::ReadOnly));
        QCOMPARE(QString::fromUtf8(todoA.readAll()), QStringLiteral("Local edit from A\n"));

        // Lock contention test
        QLockFile lock(pathsA.syncLockFile());
        QVERIFY(lock.tryLock(0));
        QCOMPARE(syncA.syncBlocking(), 0);
        QVERIFY(syncA.logText().contains(QStringLiteral("sync.lock")));
        lock.unlock();
    }

    void routineTagFilteringRolloverAndStreaks()
    {
        QTemporaryDir dir;
        CorePaths paths(nullptr, dir.path());
        RoutineModel model(&paths);

        // Write master tasks covering untagged, @Daily, @Weekday, @Weekend, @Wed
        writeFile(paths.routineDir() + QStringLiteral("/master.txt"),
                  "Drink water\n"
                  "Standup @Weekday\n"
                  "Long hike @Weekend\n"
                  "Midweek review @Wed\n"
                  "10 pushups @Daily\n"
                  "10 pushups @Daily\n");

        // Pre-seed history for streaks: 3 consecutive DONE days for "Drink water", broken for "Standup"
        writeFile(paths.routineDir() + QStringLiteral("/history.log"),
                  "2026-11-29 DONE Drink water\n"
                  "2026-11-29 DONE Standup\n"
                  "2026-11-30 DONE Drink water\n"
                  "2026-11-30 MISSED Standup\n"
                  "2026-12-01 DONE Drink water\n"
                  "2026-12-01 DONE Standup\n");
        writeFile(paths.routineDir() + QStringLiteral("/last_run.txt"), "2026-12-01\n");
        writeFile(paths.routineDir() + QStringLiteral("/done.txt"), "Evening walk\n");
        writeFile(paths.routineDir() + QStringLiteral("/todo.txt"), "Missed yesterday\n");

        // Rollover on explicit Wednesday (2026-12-02)
        const QDate wednesday(2026, 12, 2);
        model.checkRollover(wednesday);
        model.reload();

        // Verify Saturday vs Wednesday filtering
        const QDate saturday(2026, 12, 5);
        QVERIFY(RoutineModel::matchesScheduleTags(QStringLiteral("Drink water"), wednesday));
        QVERIFY(RoutineModel::matchesScheduleTags(QStringLiteral("Standup @Weekday"), wednesday));
        QVERIFY(!RoutineModel::matchesScheduleTags(QStringLiteral("Long hike @Weekend"), wednesday));
        QVERIFY(RoutineModel::matchesScheduleTags(QStringLiteral("Midweek review @Wed"), wednesday));
        QVERIFY(RoutineModel::matchesScheduleTags(QStringLiteral("Long hike @Weekend"), saturday));
        QVERIFY(!RoutineModel::matchesScheduleTags(QStringLiteral("Standup @Weekday"), saturday));

        // Verify duplicate-count subtraction when completing one of two "10 pushups @Daily"
        model.completeTaskByText(QStringLiteral("10 pushups @Daily"));
        QCOMPARE(model.todoTasks().count(QStringLiteral("10 pushups @Daily")), 1);

        // Verify analytics & streaks
        model.refreshAnalytics();
        QVERIFY(!model.streaks().isEmpty());
        QCOMPARE(model.streaks().first().toMap().value(QStringLiteral("task")).toString(),
                 QStringLiteral("Drink water"));
        QCOMPARE(model.streaks().first().toMap().value(QStringLiteral("days")).toInt(), 3);
        QVERIFY(model.statusLine().startsWith(QStringLiteral("Routine:")));
    }

    void timersParseDurationAndPresets()
    {
        QCOMPARE(TimersModel::parseDuration(QStringLiteral("15")), 900);
        QCOMPARE(TimersModel::parseDuration(QStringLiteral("10m")), 600);
        QCOMPARE(TimersModel::parseDuration(QStringLiteral("1h30m")), 5400);
        QCOMPARE(TimersModel::parseDuration(QStringLiteral("45s")), 45);
        QCOMPARE(TimersModel::formatTime(3661), QStringLiteral("01:01:01"));

        QTemporaryDir dir;
        CorePaths paths(nullptr, dir.path());
        TimersModel timers(&paths);

        // Default presets bootstrapped
        QCOMPARE(timers.presets().size(), 3);
        QVERIFY(timers.createPreset(QStringLiteral("Deep Work"), QStringLiteral("45m")));
        QCOMPARE(timers.presets().size(), 4);

        const int id = timers.startPreset(QStringLiteral("Deep Work"));
        QVERIFY(id > 0);
        QVERIFY(timers.hasRunning());
        QVERIFY(QFileInfo::exists(paths.timerStatusFile()));
        timers.stopTimer(id);
        QVERIFY(!timers.hasRunning());
        QVERIFY(!QFileInfo::exists(paths.timerStatusFile()));
        QVERIFY(timers.deletePreset(QStringLiteral("Deep Work")));
        QCOMPARE(timers.presets().size(), 3);

        // Pomodoro skip + reset phase recovery, extendTimer, and clearFinished
        const int pomoId = timers.startPomodoro(QStringLiteral("25m"), QStringLiteral("5m"));
        QVERIFY(pomoId > 0);
        timers.skipTimer(pomoId);
        QCOMPARE(timers.activeTimers().first().toMap().value(QStringLiteral("phase")).toString(),
                 QStringLiteral("await_break"));
        timers.resetTimer(pomoId);
        QCOMPARE(timers.activeTimers().first().toMap().value(QStringLiteral("phase")).toString(),
                 QStringLiteral("work"));
        QCOMPARE(timers.activeTimers().first().toMap().value(QStringLiteral("currentSecs")).toInt(), 1500);
        timers.extendTimer(pomoId, 60);
        QCOMPARE(timers.activeTimers().first().toMap().value(QStringLiteral("currentSecs")).toInt(), 1560);
        timers.stopTimer(pomoId);

        const int cdId = timers.startCountdown(QStringLiteral("1m"), QStringLiteral("Short"));
        QVERIFY(cdId > 0);
        const int cdLong = timers.startCountdown(QStringLiteral("20m"), QStringLiteral("Long"));
        QVERIFY(cdLong > 0);
        QCOMPARE(timers.activeTimers().size(), 2);
        QCOMPARE(timers.activeTimers().first().toMap().value(QStringLiteral("label")).toString(),
                 QStringLiteral("Short"));
        timers.skipTimer(cdId);
        QCOMPARE(timers.activeTimers().size(), 1);
        QCOMPARE(timers.recentTimers().size(), 1);
        QVERIFY(timers.hasFinished());
        timers.clearFinished();
        QCOMPARE(timers.recentTimers().size(), 0);
        QVERIFY(!timers.hasFinished());
        timers.stopTimer(cdLong);
        QCOMPARE(timers.activeTimers().size(), 0);

        // Persistence across TimersModel instances
        {
            TimersModel t1(&paths);
            const int cid = t1.startCountdown(QStringLiteral("10m"), QStringLiteral("Persisted"));
            QVERIFY(cid > 0);
            QVERIFY(QFileInfo::exists(paths.timersStateFile()));
        }
        {
            TimersModel t2(&paths);
            QCOMPARE(t2.activeTimers().size(), 1);
            QCOMPARE(t2.activeTimers().first().toMap().value(QStringLiteral("label")).toString(),
                     QStringLiteral("Persisted"));
            t2.stopTimer(t2.activeTimers().first().toMap().value(QStringLiteral("id")).toInt());
            QVERIFY(!QFileInfo::exists(paths.timersStateFile()));
        }
    }

    void nativeTasksTodoTxtAndChecklists()
    {
        QTemporaryDir dir;
        CorePaths paths(nullptr, dir.path());

        // Seed inbox.txt and a checklist template
        writeFile(paths.inboxFile(), "Captured from phone +mobile due:today\n");
        writeFile(paths.checklistsDir() + QStringLiteral("/weekly_review.txt"),
                  "[ ] Inbox zero\n[x] Backup done\n[ ] Plan next sprint\n");

        TasksModel model(&paths);
        // Inbox should have auto-merged into todo.txt
        QCOMPARE(model.pendingCount(), 1);
        QCOMPARE(model.todayCount(), 1);

        // Add recurring + overdue + project/context tasks
        QVERIFY(model.addTask(QStringLiteral("Pay rent +home @bills due:2025-01-01 rec:+1m"),
                              QStringLiteral("A")));
        QCOMPARE(model.overdueCount(), 1);

        // Toggle done on recurring task -> spawns next month instance due:2025-02-01
        int rentLine = 0;
        for (const auto &it : model.allItems()) {
            if (it.raw.contains(QStringLiteral("Pay rent")))
                rentLine = it.lineNumber;
        }
        QVERIFY(rentLine > 0);
        QVERIFY(model.toggleDone(rentLine));
        QCOMPARE(model.completedCount(), 1);
        QVERIFY(model.allItems().last().raw.contains(QStringLiteral("due:2025-02-01")));

        // Archive completed task to done.txt
        QCOMPARE(model.archiveCompleted(), 1);
        QCOMPARE(model.completedCount(), 0);
        QVERIFY(QFileInfo::exists(paths.doneFile()));

        // Checklists: start from template, verify unchecked sorted before checked, export unchecked
        QVERIFY(model.startChecklistFromTemplate(QStringLiteral("weekly_review.txt")));
        QCOMPARE(model.currentChecklistTitle(), QStringLiteral("weekly_review"));
        QCOMPARE(model.currentChecklistItems().size(), 3);
        QCOMPARE(model.currentChecklistItems().at(0).toMap().value(QStringLiteral("checked")).toBool(), false);
        QCOMPARE(model.currentChecklistItems().at(2).toMap().value(QStringLiteral("checked")).toBool(), true);

        QCOMPARE(model.exportAllUncheckedToTodo(), 2);
        QVERIFY(model.projects().contains(QStringLiteral("checklist")));
        QVERIFY(model.contexts().contains(QStringLiteral("weekly_review")));
    }

    void remindersTimeParsingAndJobLifecycle()
    {
        const QDateTime ref(QDate(2026, 12, 2), QTime(14, 0, 0));
        int secs = 0;
        QString label;

        QVERIFY(RemindersModel::parseReminderTime(QStringLiteral("45"), &secs, &label, ref));
        QCOMPARE(secs, 45 * 60);
        QCOMPARE(label, QStringLiteral("45m"));

        QVERIFY(RemindersModel::parseReminderTime(QStringLiteral("2h"), &secs, &label, ref));
        QCOMPARE(secs, 7200);
        QCOMPARE(label, QStringLiteral("2h"));

        QVERIFY(RemindersModel::parseReminderTime(QStringLiteral("30s"), &secs, &label, ref));
        QCOMPARE(secs, 30);

        // Future time today (14:30) vs past time today (13:00 -> rolls to next day)
        QVERIFY(RemindersModel::parseReminderTime(QStringLiteral("14:30"), &secs, &label, ref));
        QCOMPARE(secs, 1800);
        QVERIFY(RemindersModel::parseReminderTime(QStringLiteral("13:00"), &secs, &label, ref));
        QCOMPARE(secs, 23 * 3600);

        // Date + time & relative day parsing (ref is 2026-12-02 14:00, Wednesday)
        QString rec;
        QVERIFY(RemindersModel::parseReminderTime(QStringLiteral("tomorrow 9am"), &secs, &label, ref, &rec));
        QCOMPARE(secs, 19 * 3600);
        QVERIFY(rec.isEmpty());

        QVERIFY(RemindersModel::parseReminderTime(QStringLiteral("2026-12-04 14:00"), &secs, &label, ref, &rec));
        QCOMPARE(secs, 48 * 3600);
        QVERIFY(rec.isEmpty());

        // Recurring expressions
        QVERIFY(RemindersModel::parseReminderTime(QStringLiteral("every 1h"), &secs, &label, ref, &rec));
        QCOMPARE(secs, 3600);
        QCOMPARE(rec, QStringLiteral("every 1h"));

        QVERIFY(RemindersModel::parseReminderTime(QStringLiteral("daily 09:00"), &secs, &label, ref, &rec));
        QCOMPARE(secs, 19 * 3600);
        QCOMPARE(rec, QStringLiteral("daily 09:00"));

        const QDateTime friRef(QDate(2026, 12, 4), QTime(19, 0, 0)); // Friday 19:00
        QVERIFY(RemindersModel::parseReminderTime(QStringLiteral("weekdays 18:00"), &secs, &label, friRef, &rec));
        // Skips Sat & Sun -> Monday 2026-12-07 18:00 (71h later)
        QCOMPARE(secs, 71 * 3600);
        QCOMPARE(rec, QStringLiteral("weekdays 18:00"));

        // Stale .job cleanup on reload
        QTemporaryDir dir;
        CorePaths paths(nullptr, dir.path());
        writeFile(paths.remindersDir() + QStringLiteral("/reminder_stale.job"),
                  "1000\n60\n99999999\nStale test\n");
        RemindersModel reminders(&paths);
        QCOMPARE(reminders.activeReminders().size(), 0);
        QVERIFY(!QFileInfo::exists(paths.remindersDir() + QStringLiteral("/reminder_stale.job")));
        QCOMPARE(reminders.history().size(), 1);
        QCOMPARE(reminders.missedCount(), 1);
        QCOMPARE(reminders.history().first().toMap().value(QStringLiteral("message")).toString(),
                 QStringLiteral("Stale test"));
        reminders.acknowledgeMissed();
        QCOMPARE(reminders.missedCount(), 0);
        reminders.clearHistory();
        QCOMPARE(reminders.history().size(), 0);
    }

    void notesVaultSearchTagsAndQuickNotes()
    {
        QCOMPARE(NotesModel::slugify(QStringLiteral("Café & DevOps Notes!")),
                 QStringLiteral("cafe-devops-notes"));
        QCOMPARE(NotesModel::stripQuickNoteTimestamp(QStringLiteral("2026-12-02 21:00:00 - Buy milk")),
                 QStringLiteral("Buy milk"));

        QTemporaryDir dir;
        CorePaths paths(nullptr, dir.path());
        NotesModel notes(&paths);

        QVERIFY(notes.createNote(QStringLiteral("Arch Setup Guide"), QStringLiteral("Arch notes")));
        QCOMPARE(notes.notes().size(), 1);
        QCOMPARE(notes.currentNotePath(), QStringLiteral("Arch notes/arch-setup-guide.md"));
        QVERIFY(notes.saveCurrentNote(QStringLiteral("# Arch Setup Guide\n\nTags: #linux #arch\nUse systemctl.")));

        notes.setSearchQuery(QStringLiteral("systemctl"));
        QCOMPARE(notes.searchResults().size(), 1);
        QCOMPARE(notes.searchResults().first().toMap().value(QStringLiteral("line")).toInt(), 4);

        QCOMPARE(notes.tags().size(), 2);
        notes.setSelectedTag(QStringLiteral("#linux"));
        QCOMPARE(notes.tagFilteredNotes().size(), 1);

        QVERIFY(notes.addQuickNote(QStringLiteral("Call plumber")));
        QCOMPARE(notes.quickNotes().size(), 1);
        const QString raw = notes.quickNotes().first().toMap().value(QStringLiteral("raw")).toString();
        QVERIFY(notes.editQuickNote(raw, QStringLiteral("Call electrician")));
        QCOMPARE(notes.quickNotes().first().toMap().value(QStringLiteral("text")).toString(),
                 QStringLiteral("Call electrician"));
        const QString updatedRaw = notes.quickNotes().first().toMap().value(QStringLiteral("raw")).toString();
        QVERIFY(notes.deleteQuickNote(updatedRaw));
        QCOMPARE(notes.quickNotes().size(), 0);

        QVERIFY(notes.deleteNote(QStringLiteral("Arch notes/arch-setup-guide.md")));
        QCOMPARE(notes.notes().size(), 0);
    }

    void liveDataFolderSwitchReloadsAllModels()
    {
        QTemporaryDir dirA;
        QTemporaryDir dirB;
        writeFile(dirA.path() + QStringLiteral("/data/routine/master.txt"), "Task A\n");
        writeFile(dirB.path() + QStringLiteral("/data/routine/master.txt"), "Task B\n");

        const QString appName = QStringLiteral("productivity-hub-switch-test-%1").arg(QCoreApplication::applicationPid());
        Settings settings(appName);
        settings.setDataDir(dirA.path());

        CorePaths paths(&settings);
        GitSync gitSync(&paths);
        RoutineModel routine(&paths, &gitSync);
        TasksModel tasks(&paths, &gitSync);
        TimersModel timers(&paths, &gitSync);
        RemindersModel reminders(&paths);
        NotesModel notes(&paths, &gitSync);

        class FakePicker : public FilePicker {
        public:
            QString folder;
            void saveFile(const QString &, const QString &, Callback cb) override { cb(false, {}, {}); }
            void openDirectory(const QString &, const QString &, Callback cb) override { cb(true, folder, {}); }
        } picker;
        picker.folder = dirB.path();

        HubBackend hub(&paths, &gitSync, &picker, &routine, &tasks, &reminders);
        QCOMPARE(routine.todoTasks(), QStringList{QStringLiteral("Task A")});

        hub.browseDataFolder();
        QCOMPARE(paths.suiteRoot(), QDir::cleanPath(dirB.path()));
        QCOMPARE(routine.todoTasks(), QStringList{QStringLiteral("Task B")});
    }

    void cliCheckTasksRoutingAndSkillInstall()
    {
        QTemporaryDir dir;
        QVERIFY(Cli::isHeadlessInvocation({QStringLiteral("productivity-hub"), QStringLiteral("check"), QStringLiteral("--json")}));
        QVERIFY(Cli::isHeadlessInvocation({QStringLiteral("productivity-hub"), QStringLiteral("tasks"), QStringLiteral("list")}));
        QVERIFY(Cli::isHeadlessInvocation({QStringLiteral("productivity-hub"), QStringLiteral("-r"), QStringLiteral("--status")}));
        QVERIFY(!Cli::isHeadlessInvocation({QStringLiteral("productivity-hub"), QStringLiteral("-n")}));

        // Add task via native CLI & verify via check --json
        const auto addRes = Cli::handleArguments({
            QStringLiteral("productivity-hub"),
            QStringLiteral("--data-dir"), dir.path(),
            QStringLiteral("tasks"), QStringLiteral("add"),
            QStringLiteral("Ship productivity-hub +release due:today")
        });
        QCOMPARE(addRes.exitCode, 0);

        const auto checkRes = Cli::handleArguments({
            QStringLiteral("productivity-hub"),
            QStringLiteral("--data-dir"), dir.path(),
            QStringLiteral("check"), QStringLiteral("--json")
        });
        QCOMPARE(checkRes.exitCode, 0);

        // Legacy GUI routing flags
        const auto notesRes = Cli::handleArguments({QStringLiteral("productivity-hub"), QStringLiteral("-n"), QStringLiteral("-s")});
        QCOMPARE(notesRes.exitCode, -1);
        QCOMPARE(notesRes.guiAction, QStringLiteral("notes"));
        QCOMPARE(notesRes.guiArg, QStringLiteral("search"));

        const auto timerRes = Cli::handleArguments({QStringLiteral("productivity-hub"), QStringLiteral("-t"), QStringLiteral("countdown"), QStringLiteral("10m")});
        QCOMPARE(timerRes.exitCode, -1);
        QCOMPARE(timerRes.guiAction, QStringLiteral("timers"));
        QCOMPARE(timerRes.guiArg, QStringLiteral("countdown|10m"));

        // Skill file embedded in QRC
        QVERIFY(QFileInfo::exists(QStringLiteral(":/skill/SKILL.md")));

        // CLI tasks subcommands (pri, depri, done, archive) and -q quicknote
        QCOMPARE(Cli::handleArguments({QStringLiteral("productivity-hub"), QStringLiteral("--data-dir"), dir.path(),
                                       QStringLiteral("tasks"), QStringLiteral("pri"), QStringLiteral("1"), QStringLiteral("A")}).exitCode, 0);
        QCOMPARE(Cli::handleArguments({QStringLiteral("productivity-hub"), QStringLiteral("--data-dir"), dir.path(),
                                       QStringLiteral("tasks"), QStringLiteral("depri"), QStringLiteral("1")}).exitCode, 0);
        QCOMPARE(Cli::handleArguments({QStringLiteral("productivity-hub"), QStringLiteral("--data-dir"), dir.path(),
                                       QStringLiteral("tasks"), QStringLiteral("done"), QStringLiteral("1")}).exitCode, 0);
        QCOMPARE(Cli::handleArguments({QStringLiteral("productivity-hub"), QStringLiteral("--data-dir"), dir.path(),
                                       QStringLiteral("tasks"), QStringLiteral("archive")}).exitCode, 0);
        QCOMPARE(Cli::handleArguments({QStringLiteral("productivity-hub"), QStringLiteral("--data-dir"), dir.path(),
                                       QStringLiteral("-q"), QStringLiteral("CLI quick note")}).exitCode, 0);
    }

    void securityAndRegressionChecks()
    {
        QTemporaryDir dir;
        CorePaths paths(nullptr, dir.path());

        // 1. TimersModel: reject trailing garbage & overflow, reject duplicate preset, test active lifecycle
        QCOMPARE(TimersModel::parseDuration(QStringLiteral("10m foo")), 0);
        QCOMPARE(TimersModel::parseDuration(QStringLiteral("999999999999999h")), 0);
        TimersModel timers(&paths);
        QVERIFY(timers.createPreset(QStringLiteral("Focus"), QStringLiteral("25m")));
        QVERIFY(!timers.createPreset(QStringLiteral("focus"), QStringLiteral("30m")));
        const int cdId = timers.startCountdown(QStringLiteral("10m"), QStringLiteral("Test CD"));
        QVERIFY(cdId > 0);
        QVERIFY(timers.hasRunning());
        timers.togglePause(cdId);
        timers.resetTimer(cdId);
        timers.stopTimer(cdId);
        const int swId = timers.startStopwatch();
        QVERIFY(swId > 0);
        timers.lapStopwatch(swId);
        timers.stopTimer(swId);
        const int pomoId = timers.startPomodoro(QStringLiteral("25m"), QStringLiteral("5m"));
        QVERIFY(pomoId > 0);
        timers.skipTimer(pomoId);
        timers.stopTimer(pomoId);

        // 2. RemindersModel: overflow & locale-invariant AM/PM
        int secs = 0;
        QString label;
        QVERIFY(!RemindersModel::parseReminderTime(QStringLiteral("99999999999999h"), &secs, &label));
        QVERIFY(RemindersModel::parseReminderTime(QStringLiteral("2:30pm"), &secs, &label,
                                                  QDateTime(QDate(2026, 12, 14), QTime(10, 0))));
        QCOMPARE(secs, 4 * 3600 + 30 * 60);

        // 3. NotesModel: reject path traversal in openNote / deleteNote
        NotesModel notes(&paths);
        QSignalSpy noteErrSpy(&notes, &NotesModel::errorOccurred);
        notes.openNote(QStringLiteral("../../etc/passwd"));
        QVERIFY(noteErrSpy.count() >= 1);
        QVERIFY(notes.currentNotePath().isEmpty());
        QVERIFY(!notes.deleteNote(QStringLiteral("/etc/passwd")));

        // 4. TasksModel: recurring task where created == due advances due: without clobbering
        const QString todayStr = QDate::currentDate().toString(QStringLiteral("yyyy-MM-dd"));
        const QString tomorrowStr = QDate::currentDate().addDays(1).toString(QStringLiteral("yyyy-MM-dd"));
        writeFile(paths.todoFile(),
                  QStringLiteral("%1 Daily standup due:%1 rec:1d\n").arg(todayStr).toUtf8());
        TasksModel tasks(&paths);
        QVERIFY(tasks.toggleDone(1));
        QFile todoF(paths.todoFile());
        QVERIFY(todoF.open(QIODevice::ReadOnly));
        const QString todoContent = QString::fromUtf8(todoF.readAll());
        QVERIFY(todoContent.contains(QStringLiteral("due:") + tomorrowStr));
    }

    void qmlShellLoadsWithoutErrors()
    {
        QTemporaryDir dir;
        QQuickStyle::setStyle(QStringLiteral("Material"));
        Translator translator;
        Settings settings;
        CorePaths paths(&settings, dir.path());
        PortalFilePicker filePicker;
        GitSync gitSync(&paths);
        RoutineModel routine(&paths, &gitSync);
        TimersModel timers(&paths, &gitSync);
        TasksModel tasksModel(&paths, &gitSync);
        RemindersModel reminders(&paths);
        NotesModel notesModel(&paths, &gitSync);
        HubBackend hub(&paths, &gitSync, &filePicker, &routine, &tasksModel, &reminders);
        Theme theme(QStringLiteral("productivity-hub"));

        QQmlApplicationEngine engine;
        engine.rootContext()->setContextProperty(QStringLiteral("translator"), &translator);
        engine.rootContext()->setContextProperty(QStringLiteral("theme"), &theme);
        engine.rootContext()->setContextProperty(QStringLiteral("settings"), &settings);
        engine.rootContext()->setContextProperty(QStringLiteral("paths"), &paths);
        engine.rootContext()->setContextProperty(QStringLiteral("gitSync"), &gitSync);
        engine.rootContext()->setContextProperty(QStringLiteral("routine"), &routine);
        engine.rootContext()->setContextProperty(QStringLiteral("timers"), &timers);
        engine.rootContext()->setContextProperty(QStringLiteral("tasksModel"), &tasksModel);
        engine.rootContext()->setContextProperty(QStringLiteral("reminders"), &reminders);
        engine.rootContext()->setContextProperty(QStringLiteral("notesModel"), &notesModel);
        engine.rootContext()->setContextProperty(QStringLiteral("hub"), &hub);
        engine.rootContext()->setContextProperty(QStringLiteral("trayAvailable"), false);

        engine.load(QUrl(QStringLiteral("qrc:/Main.qml")));
        QVERIFY(!engine.rootObjects().isEmpty());
    }

private:
    static bool runGit(const QString &cwd, const QStringList &args)
    {
        QProcess p;
        p.setWorkingDirectory(cwd);
        p.start(QStringLiteral("git"), args);
        return p.waitForFinished(10000) && p.exitCode() == 0;
    }

    static void writeFile(const QString &path, const QByteArray &contents)
    {
        QDir().mkpath(QFileInfo(path).absolutePath());
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        QCOMPARE(file.write(contents), contents.size());
    }
};

QTEST_MAIN(ProductivityHubTests)
#include "productivity_hub_tests.moc"
