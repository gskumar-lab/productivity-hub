#include <QDir>
#include <QFile>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QtTest>

#include "settings.h"
#include "theme.h"
#include "translator.h"

class ProdHubTests : public QObject {
    Q_OBJECT

private slots:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
    }

    void themeFallsBackToDefaults()
    {
        QTemporaryDir dir;
        Theme theme(QStringLiteral("prodhub-test"), dir.path());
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

        Theme theme(QStringLiteral("prodhub-test"), dir.path());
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

        Theme theme(QStringLiteral("prodhub-test"), dir.path(), nullptr, command);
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
        const QString appName = QStringLiteral("prodhub-settings-test-%1").arg(QCoreApplication::applicationPid());
        {
            Settings s(appName);
            s.setDataDir(QStringLiteral("/tmp/custom-prodhub-data/"));
            s.setActiveTab(3);
            QCOMPARE(s.dataDir(), QStringLiteral("/tmp/custom-prodhub-data"));
            QCOMPARE(s.activeTab(), 3);
        }
        {
            Settings reloaded(appName);
            QCOMPARE(reloaded.dataDir(), QStringLiteral("/tmp/custom-prodhub-data"));
            QCOMPARE(reloaded.activeTab(), 3);
            reloaded.setDataDir(QString());
            QVERIFY(reloaded.dataDir().isEmpty());
        }
    }

private:
    static void writeFile(const QString &path, const QByteArray &contents)
    {
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        QCOMPARE(file.write(contents), contents.size());
    }
};

QTEST_MAIN(ProdHubTests)
#include "prodhub_tests.moc"
