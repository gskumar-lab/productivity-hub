#include "settings.h"

#include <QDir>
#include <QSettings>

Settings::Settings(const QString &appName, QObject *parent)
    : QObject(parent),
      m_appName(appName.isEmpty() ? QStringLiteral("productivity-hub") : appName)
{
    QSettings settings(QSettings::IniFormat, QSettings::UserScope, m_appName, m_appName);
    m_dataDir = QDir::cleanPath(settings.value(QStringLiteral("storage/dataDir")).toString().trimmed());
    if (m_dataDir == QStringLiteral("."))
        m_dataDir.clear();
    m_activeTab = qBound(0, settings.value(QStringLiteral("ui/activeTab"), 0).toInt(), 5);
    m_autosyncIntervalMinutes = qBound(0, settings.value(QStringLiteral("sync/intervalMinutes"), 0).toInt(), 120);
    m_autosyncOnStartupAndClose = settings.value(QStringLiteral("sync/onStartupAndClose"), true).toBool();
    m_minimizeToTray = settings.value(QStringLiteral("ui/minimizeToTray"), false).toBool();
    m_showOverviewOnStartup = settings.value(QStringLiteral("ui/showOverviewOnStartup"), false).toBool();
    m_soundEnabled = settings.value(QStringLiteral("notifications/soundEnabled"), true).toBool();
}

QString Settings::defaultDataDir()
{
    return QDir::homePath() + QStringLiteral("/.productivity-suite");
}

void Settings::setDataDir(const QString &path)
{
    QString normalized = path.trimmed();
    if (normalized.startsWith(QStringLiteral("~/")))
        normalized = QDir::homePath() + normalized.mid(1);
    else if (normalized == QStringLiteral("~"))
        normalized = QDir::homePath();
    if (!normalized.isEmpty())
        normalized = QDir::cleanPath(normalized);

    if (normalized == m_dataDir)
        return;
    m_dataDir = normalized;
    save();
    emit dataDirChanged();
}

void Settings::setActiveTab(int tab)
{
    const int clamped = qBound(0, tab, 5);
    if (clamped == m_activeTab)
        return;
    m_activeTab = clamped;
    save();
    emit activeTabChanged();
}

void Settings::setAutosyncIntervalMinutes(int minutes)
{
    const int clamped = qBound(0, minutes, 120);
    if (clamped == m_autosyncIntervalMinutes)
        return;
    m_autosyncIntervalMinutes = clamped;
    save();
    emit autosyncIntervalMinutesChanged();
}

void Settings::setAutosyncOnStartupAndClose(bool enabled)
{
    if (enabled == m_autosyncOnStartupAndClose)
        return;
    m_autosyncOnStartupAndClose = enabled;
    save();
    emit autosyncOnStartupAndCloseChanged();
}

void Settings::setMinimizeToTray(bool enabled)
{
    if (enabled == m_minimizeToTray)
        return;
    m_minimizeToTray = enabled;
    save();
    emit minimizeToTrayChanged();
}

void Settings::setShowOverviewOnStartup(bool enabled)
{
    if (enabled == m_showOverviewOnStartup)
        return;
    m_showOverviewOnStartup = enabled;
    save();
    emit showOverviewOnStartupChanged();
}

void Settings::setSoundEnabled(bool enabled)
{
    if (enabled == m_soundEnabled)
        return;
    m_soundEnabled = enabled;
    save();
    emit soundEnabledChanged();
}

void Settings::save() const
{
    QSettings settings(QSettings::IniFormat, QSettings::UserScope, m_appName, m_appName);
    if (m_dataDir.isEmpty())
        settings.remove(QStringLiteral("storage/dataDir"));
    else
        settings.setValue(QStringLiteral("storage/dataDir"), m_dataDir);
    settings.setValue(QStringLiteral("ui/activeTab"), m_activeTab);
    settings.setValue(QStringLiteral("sync/intervalMinutes"), m_autosyncIntervalMinutes);
    settings.setValue(QStringLiteral("sync/onStartupAndClose"), m_autosyncOnStartupAndClose);
    settings.setValue(QStringLiteral("ui/minimizeToTray"), m_minimizeToTray);
    settings.setValue(QStringLiteral("ui/showOverviewOnStartup"), m_showOverviewOnStartup);
    settings.setValue(QStringLiteral("notifications/soundEnabled"), m_soundEnabled);
}
