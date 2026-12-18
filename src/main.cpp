// productivity-hub — Unified Omarchy productivity hub.

#include <QApplication>
#include <QCoreApplication>
#include <QEventLoop>
#include <QIcon>
#include <QMenu>
#include <QMetaObject>
#include <QProcess>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QSystemTrayIcon>
#include <QTimer>
#include <QUrl>
#include <memory>

#include "cli.h"
#include "corepaths.h"
#include "dbusactivation.h"
#include "gitsync.h"
#include "hubbackend.h"
#include "notesmodel.h"
#include "portalfilepicker.h"
#include "remindersmodel.h"
#include "routinemodel.h"
#include "settings.h"
#include "tasksmodel.h"
#include "theme.h"
#include "timersmodel.h"
#include "translator.h"

int main(int argc, char *argv[])
{
    QStringList rawArgs;
    rawArgs.reserve(argc);
    for (int i = 0; i < argc; ++i)
        rawArgs << QString::fromLocal8Bit(argv[i]);

    // Detached reminder/timer workers need no GUI/display connection.
    for (int i = 1; i + 1 < rawArgs.size(); ++i) {
        if (rawArgs.at(i) == QStringLiteral("--reminder-worker")) {
            QCoreApplication workerApp(argc, argv);
            return RemindersModel::runWorker(rawArgs.at(i + 1));
        }
        if (rawArgs.at(i) == QStringLiteral("--timer-worker")) {
            QCoreApplication workerApp(argc, argv);
            return TimersModel::runWorker(rawArgs.at(i + 1));
        }
    }

    if (Cli::isHeadlessInvocation(rawArgs) && qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM"))
        qputenv("QT_QPA_PLATFORM", "offscreen");

    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("productivity-hub"));
    app.setApplicationVersion(QStringLiteral("0.7.0"));
    app.setDesktopFileName(QStringLiteral("productivity-hub"));
    const QIcon appIcon = QIcon::fromTheme(QStringLiteral("productivity-hub"),
                                           QIcon(QStringLiteral(":/icon.svg")));
    app.setWindowIcon(appIcon);

    const Cli::ParseResult cliRes = Cli::handleArguments(app.arguments());
    if (cliRes.exitCode >= 0)
        return cliRes.exitCode;

    // Single-instance D-Bus activation: raise & route existing window if running.
    if (cliRes.dataDirOverride.isEmpty()
        && DBusActivation::sendActivateIfRunning(cliRes.guiAction, cliRes.guiArg)) {
        return 0;
    }

    QQuickStyle::setStyle(QStringLiteral("Material"));

    Translator translator;
    app.installTranslator(&translator);

    Settings settings;
    CorePaths paths(&settings, cliRes.dataDirOverride);
    PortalFilePicker filePicker;
    GitSync gitSync(&paths);
    RoutineModel routine(&paths, &gitSync);
    TimersModel timers(&paths, &gitSync);
    TasksModel tasksModel(&paths, &gitSync);
    RemindersModel reminders(&paths);
    NotesModel notesModel(&paths, &gitSync);
    HubBackend hub(&paths, &gitSync, &filePicker, &routine, &tasksModel, &reminders);
    Theme theme(QStringLiteral("productivity-hub"));

    DBusActivation activation;
    if (!activation.registerService())
        qWarning("productivity-hub: failed to register D-Bus activation service.");

    const bool trayAvailable = QSystemTrayIcon::isSystemTrayAvailable();

    QQmlApplicationEngine engine;
    QObject::connect(&translator, &Translator::changed, &engine, &QQmlEngine::retranslate);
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
    engine.rootContext()->setContextProperty(QStringLiteral("trayAvailable"), trayAvailable);

    engine.load(QUrl(QStringLiteral("qrc:/Main.qml")));
    if (engine.rootObjects().isEmpty())
        return 1;

    QObject *rootObj = engine.rootObjects().first();
    auto applyActivation = [rootObj](const QString &action, const QString &arg) {
        QMetaObject::invokeMethod(rootObj, "applyActivation",
                                  Q_ARG(QVariant, action),
                                  Q_ARG(QVariant, arg));
        if (auto *win = qobject_cast<QQuickWindow *>(rootObj)) {
            win->show();
            win->raise();
            win->requestActivate();
        }
    };

    QObject::connect(&activation, &DBusActivation::activated, rootObj, applyActivation);
    if (!cliRes.guiAction.isEmpty() && cliRes.guiAction != QStringLiteral("open"))
        applyActivation(cliRes.guiAction, cliRes.guiArg);

    // System tray integration
    auto syncQuitOnClose = [&app, &settings, trayAvailable]() {
        app.setQuitOnLastWindowClosed(!(trayAvailable && settings.minimizeToTray()));
    };
    syncQuitOnClose();
    QObject::connect(&settings, &Settings::minimizeToTrayChanged, &app, syncQuitOnClose);

    std::unique_ptr<QSystemTrayIcon> trayIcon;
    std::unique_ptr<QMenu> trayMenu;
    if (trayAvailable) {
        trayMenu = std::make_unique<QMenu>();
        auto *toggleAct = trayMenu->addAction(QObject::tr("Show / Hide"));
        auto *quickNoteAct = trayMenu->addAction(QObject::tr("Quick Note"));
        auto *quickRemAct = trayMenu->addAction(QObject::tr("Quick Reminder"));
        auto *syncAct = trayMenu->addAction(QObject::tr("Sync Now"));
        syncAct->setEnabled(gitSync.hasRemote());
        QObject::connect(&gitSync, &GitSync::stateChanged, syncAct, [syncAct, &gitSync]() {
            syncAct->setEnabled(gitSync.hasRemote() && !gitSync.syncing());
        });
        trayMenu->addSeparator();
        auto *quitAct = trayMenu->addAction(QObject::tr("Quit"));

        auto toggleWindow = [rootObj]() {
            if (auto *win = qobject_cast<QQuickWindow *>(rootObj)) {
                if (win->isVisible()) {
                    win->hide();
                } else {
                    win->show();
                    win->raise();
                    win->requestActivate();
                }
            }
        };
        QObject::connect(toggleAct, &QAction::triggered, rootObj, toggleWindow);
        QObject::connect(quickNoteAct, &QAction::triggered, rootObj, [applyActivation]() {
            applyActivation(QStringLiteral("quicknote"), QString());
        });
        QObject::connect(quickRemAct, &QAction::triggered, rootObj, [applyActivation]() {
            applyActivation(QStringLiteral("reminders"), QString());
        });
        QObject::connect(syncAct, &QAction::triggered, &gitSync, [&gitSync]() {
            gitSync.sync(true);
        });
        QObject::connect(quitAct, &QAction::triggered, &app, &QCoreApplication::quit);

        trayIcon = std::make_unique<QSystemTrayIcon>(appIcon);
        trayIcon->setToolTip(QStringLiteral("Productivity Hub"));
        trayIcon->setContextMenu(trayMenu.get());
        QObject::connect(&timers, &TimersModel::timersChanged, trayIcon.get(), [&trayIcon, &timers]() {
            const QVariantList active = timers.activeTimers();
            if (!active.isEmpty() && !active.first().toMap().value(QStringLiteral("finished")).toBool()) {
                const QVariantMap first = active.first().toMap();
                trayIcon->setToolTip(QStringLiteral("Productivity Hub — %1: %2")
                                         .arg(first.value(QStringLiteral("label")).toString(),
                                              first.value(QStringLiteral("timeText")).toString()));
            } else {
                trayIcon->setToolTip(QStringLiteral("Productivity Hub"));
            }
        });
        QObject::connect(trayIcon.get(), &QSystemTrayIcon::activated, rootObj,
                         [toggleWindow](QSystemTrayIcon::ActivationReason reason) {
                             if (reason == QSystemTrayIcon::Trigger
                                 || reason == QSystemTrayIcon::DoubleClick) {
                                 toggleWindow();
                             }
                         });
        trayIcon->show();
    }

    // Autosync on startup, optional interval, and app close
    QTimer autosyncTimer;
    auto updateAutosyncTimer = [&autosyncTimer, &paths, &settings]() {
        const int mins = settings.autosyncIntervalMinutes();
        if (paths.autosyncEnabled() && mins > 0)
            autosyncTimer.start(mins * 60 * 1000);
        else
            autosyncTimer.stop();
    };
    QObject::connect(&autosyncTimer, &QTimer::timeout, &gitSync, [&paths, &gitSync]() {
        if (paths.autosyncEnabled())
            gitSync.autoSync();
    });
    QObject::connect(&settings, &Settings::autosyncIntervalMinutesChanged, &app, updateAutosyncTimer);
    QObject::connect(&paths, &CorePaths::autosyncChanged, &app, updateAutosyncTimer);
    updateAutosyncTimer();

    if (paths.autosyncEnabled() && settings.autosyncOnStartupAndClose()) {
        QTimer::singleShot(1500, &gitSync, [&paths, &settings, &gitSync]() {
            if (paths.autosyncEnabled() && settings.autosyncOnStartupAndClose())
                gitSync.autoSync();
        });
    }

    QObject::connect(&app, &QCoreApplication::aboutToQuit, &app, [&paths, &settings]() {
        if (!paths.autosyncEnabled() || !settings.autosyncOnStartupAndClose())
            return;
        QProcess::startDetached(
            QCoreApplication::applicationFilePath(),
            {QStringLiteral("--data-dir"), paths.suiteRoot(), QStringLiteral("--sync-bg")});
    });

    return app.exec();
}
