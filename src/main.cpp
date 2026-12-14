// productivity-hub — Unified Omarchy productivity hub.

#include <QCoreApplication>
#include <QGuiApplication>
#include <QIcon>
#include <QMetaObject>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QUrl>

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

    // Detached reminder worker needs no GUI/display connection.
    for (int i = 1; i + 1 < rawArgs.size(); ++i) {
        if (rawArgs.at(i) == QStringLiteral("--reminder-worker")) {
            QCoreApplication workerApp(argc, argv);
            return RemindersModel::runWorker(rawArgs.at(i + 1));
        }
    }

    if (Cli::isHeadlessInvocation(rawArgs) && qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM"))
        qputenv("QT_QPA_PLATFORM", "offscreen");

    QGuiApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("productivity-hub"));
    app.setApplicationVersion(QStringLiteral("0.1.0"));
    app.setDesktopFileName(QStringLiteral("productivity-hub"));
    app.setWindowIcon(QIcon::fromTheme(QStringLiteral("productivity-hub")));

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
    activation.registerService();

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

    return app.exec();
}
