// prodhub — Unified Omarchy productivity hub.

#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QUrl>

#include "corepaths.h"
#include "gitsync.h"
#include "routinemodel.h"
#include "settings.h"
#include "theme.h"
#include "timersmodel.h"
#include "translator.h"

int main(int argc, char *argv[])
{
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
    GitSync gitSync(&paths);
    RoutineModel routine(&paths, &gitSync);
    TimersModel timers(&paths, &gitSync);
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

    engine.load(QUrl(QStringLiteral("qrc:/Main.qml")));
    if (engine.rootObjects().isEmpty())
        return 1;

    return app.exec();
}
