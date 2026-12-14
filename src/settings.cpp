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

void Settings::save() const
{
    QSettings settings(QSettings::IniFormat, QSettings::UserScope, m_appName, m_appName);
    if (m_dataDir.isEmpty())
        settings.remove(QStringLiteral("storage/dataDir"));
    else
        settings.setValue(QStringLiteral("storage/dataDir"), m_dataDir);
    settings.setValue(QStringLiteral("ui/activeTab"), m_activeTab);
}
