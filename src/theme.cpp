// Theme watching follows Omacut (MIT, David Heinemeier Hansson).
#include "theme.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMap>
#include <QRegularExpression>
#include <QSettings>
#include <QStandardPaths>
#include <cmath>

Theme::Theme(const QString &appName, const QString &directory, QObject *parent, const QString &hyprctl)
    : QObject(parent),
      m_appName(appName.isEmpty() ? QStringLiteral("productivity-hub") : appName),
      m_directory(directory.isEmpty() ? QDir::homePath() + QStringLiteral("/.local/state/omarchy/current")
                                      : directory),
      m_persistSettings(directory.isEmpty())
{
    if (m_persistSettings)
        loadSettings();

    m_debounce.setSingleShot(true);
    m_debounce.setInterval(80);
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, [this] { m_debounce.start(); });
    connect(&m_watcher, &QFileSystemWatcher::fileChanged, this, [this] { m_debounce.start(); });
    connect(&m_debounce, &QTimer::timeout, this, &Theme::reload);

    // Query Hyprland's effective rounding only when running under Hyprland (or
    // when a test injects a fake hyprctl binary).
    m_hyprctl = !hyprctl.isEmpty() ? hyprctl
              : directory.isEmpty() && !qEnvironmentVariableIsEmpty("HYPRLAND_INSTANCE_SIGNATURE")
                  ? QStandardPaths::findExecutable(QStringLiteral("hyprctl"))
                  : QString();

    m_roundingTimeout.setSingleShot(true);
    m_roundingTimeout.setInterval(500);
    connect(&m_roundingTimeout, &QTimer::timeout, &m_roundingProcess, &QProcess::kill);
    connect(&m_roundingProcess, &QProcess::errorOccurred, this, [this] { m_roundingTimeout.stop(); });
    connect(&m_roundingProcess, &QProcess::finished, this,
            [this](int code, QProcess::ExitStatus status) {
                m_roundingTimeout.stop();
                const auto doc = QJsonDocument::fromJson(m_roundingProcess.readAllStandardOutput());
                const auto value = doc.object().value(QStringLiteral("int"));
                if (code != 0 || status != QProcess::NormalExit || !value.isDouble() || value.toInt(-1) < 0)
                    return;
                const int newRadius = value.toInt();
                if (newRadius != m_radius) {
                    m_radius = newRadius;
                    emit changed();
                }
            });

    m_roundingPoll.setInterval(1000);
    connect(&m_roundingPoll, &QTimer::timeout, this, &Theme::refreshRounding);
    if (!m_hyprctl.isEmpty())
        m_roundingPoll.start();

    reload();
}

Theme::~Theme()
{
    if (m_roundingProcess.state() != QProcess::NotRunning) {
        m_roundingProcess.kill();
        m_roundingProcess.waitForFinished(1000);
    }
}

void Theme::setFontScale(qreal scale)
{
    const qreal clamped = std::clamp(scale, 0.80, 1.60);
    if (qFuzzyCompare(m_fontScale, clamped))
        return;
    m_fontScale = clamped;
    if (m_persistSettings)
        saveSettings();
    emit changed();
}

void Theme::increaseFont()
{
    setFontScale(m_fontScale + 0.10);
}

void Theme::decreaseFont()
{
    setFontScale(m_fontScale - 0.10);
}

void Theme::resetFont()
{
    setFontScale(1.0);
}

void Theme::loadSettings()
{
    QSettings settings(QSettings::IniFormat, QSettings::UserScope, m_appName, m_appName);
    m_fontScale = settings.value(QStringLiteral("ui/fontScale"), 1.0).toReal();
    if (m_fontScale < 0.80 || m_fontScale > 1.60)
        m_fontScale = 1.0;
}

void Theme::saveSettings() const
{
    QSettings settings(QSettings::IniFormat, QSettings::UserScope, m_appName, m_appName);
    settings.setValue(QStringLiteral("ui/fontScale"), m_fontScale);
}

void Theme::refreshRounding()
{
    if (m_hyprctl.isEmpty() || m_roundingProcess.state() != QProcess::NotRunning)
        return;
    m_roundingProcess.start(m_hyprctl, {QStringLiteral("-j"), QStringLiteral("getoption"),
                                        QStringLiteral("decoration:rounding")});
    m_roundingTimeout.start();
}

QColor Theme::readColor(const QString &path, const QString &key)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    const QString pattern =
        QStringLiteral(R"(^\s*%1\s*=\s*["'](#[0-9a-fA-F]{6})["'])").arg(QRegularExpression::escape(key));
    const QRegularExpression re(pattern, QRegularExpression::MultilineOption);
    const auto match = re.match(QString::fromUtf8(file.readAll()));
    return match.hasMatch() ? QColor(match.captured(1)) : QColor();
}

void Theme::loadColors(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return;

    const QString content = QString::fromUtf8(file.readAll());
    static const QRegularExpression re(
        QStringLiteral(R"(^\s*([a-zA-Z0-9_]+)\s*=\s*["']([^"']+)["'])"),
        QRegularExpression::MultilineOption);
    auto it = re.globalMatch(content);
    QMap<QString, QString> map;
    while (it.hasNext()) {
        const auto m = it.next();
        map[m.captured(1)] = m.captured(2);
    }

    auto setColor = [&map](const QString &key, QColor &target) {
        if (map.contains(key)) {
            const QColor c(map.value(key));
            if (c.isValid())
                target = c;
        }
    };

    if (map.contains(QStringLiteral("mode")))
        m_mode = map.value(QStringLiteral("mode"));

    setColor(QStringLiteral("accent"), m_accent);
    setColor(QStringLiteral("background"), m_background);
    setColor(QStringLiteral("dark_background"), m_darkBackground);
    setColor(QStringLiteral("darker_background"), m_darkerBackground);
    if (map.contains(QStringLiteral("lighter_background")))
        setColor(QStringLiteral("lighter_background"), m_cardBackground);
    else if (map.contains(QStringLiteral("panel")))
        setColor(QStringLiteral("panel"), m_cardBackground);

    setColor(QStringLiteral("foreground"), m_foreground);
    setColor(QStringLiteral("muted"), m_muted);

    if (map.contains(QStringLiteral("selection"))) {
        setColor(QStringLiteral("selection"), m_selection);
        m_border = m_selection;
    }
    setColor(QStringLiteral("border"), m_border);

    setColor(QStringLiteral("red"), m_red);
    setColor(QStringLiteral("green"), m_green);
    setColor(QStringLiteral("yellow"), m_yellow);
    setColor(QStringLiteral("blue"), m_blue);
}

QColor Theme::accentForeground() const
{
    auto linear = [](double v) {
        return v <= .04045 ? v / 12.92 : std::pow((v + .055) / 1.055, 2.4);
    };
    const double luminance = .2126 * linear(m_accent.redF()) + .7152 * linear(m_accent.greenF())
                             + .0722 * linear(m_accent.blueF());
    return luminance > .179 ? QColor(QStringLiteral("#000000")) : QColor(QStringLiteral("#ffffff"));
}

void Theme::reload()
{
    refreshRounding();

    const auto paths = m_watcher.files() + m_watcher.directories();
    if (!paths.isEmpty())
        m_watcher.removePaths(paths);

    // Watch existing ancestors so live theme symlink replacements re-arm cleanly.
    QString ancestor = m_directory;
    while (!QFileInfo::exists(ancestor) && ancestor != QStringLiteral("/"))
        ancestor = QFileInfo(ancestor).absolutePath();

    QStringList candidates{ancestor,
                           QFileInfo(ancestor).absolutePath(),
                           m_directory,
                           m_directory + QStringLiteral("/theme"),
                           m_directory + QStringLiteral("/theme/colors.toml")};
    candidates.removeDuplicates();
    for (const auto &path : candidates) {
        if (QFileInfo::exists(path))
            m_watcher.addPath(path);
    }

    loadColors(m_directory + QStringLiteral("/theme/colors.toml"));
    emit changed();
}
