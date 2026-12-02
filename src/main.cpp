// prodhub — Unified Omarchy productivity hub.

#include <QCoreApplication>
#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QUrl>

#include "corepaths.h"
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
    // Detached reminder worker needs no GUI/display connection.
    for (int i = 1; i + 1 < argc; ++i) {
        if (QString::fromLocal8Bit(argv[i]) == QStringLiteral("--reminder-worker")) {
            QCoreApplication workerApp(argc, argv);
            return RemindersModel::runWorker(QString::fromLocal8Bit(argv[i + 1]));
        }
    }

    QGuiApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("prodhub"));
    app.setApplicationVersion(QStringLiteral("0.1.0"));
    app.setDesktopFileName(QStringLiteral("prodhub"));
    app.setWindowIcon(QIcon::fromTheme(QStringLiteral("prodhub")));

    QQuickStyle::setStyle(QStringLiteral("Material"));

    Translator translator;
    app.installTranslator(&translator);

    Settings settings;
    CorePaths paths(&settings);
    PortalFilePicker filePicker;
    GitSync gitSync(&paths);
    RoutineModel routine(&paths, &gitSync);
    TimersModel timers(&paths, &gitSync);
    TasksModel tasksModel(&paths, &gitSync);
    RemindersModel reminders(&paths);
    NotesModel notesModel(&paths, &gitSync);
    HubBackend hub(&paths, &gitSync, &filePicker, &routine, &tasksModel, &reminders);
    Theme theme(QStringLiteral("prodhub"));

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

    return app.exec();
}
