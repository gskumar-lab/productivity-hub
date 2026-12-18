#pragma once

#include <QObject>
#include <QString>

// Persists user preferences (configured data directory and active workspace tab)
// in INI user scope so they remain separate from the synced data folder.
class Settings : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString dataDir READ dataDir WRITE setDataDir NOTIFY dataDirChanged)
    Q_PROPERTY(int activeTab READ activeTab WRITE setActiveTab NOTIFY activeTabChanged)
    Q_PROPERTY(int autosyncIntervalMinutes READ autosyncIntervalMinutes WRITE setAutosyncIntervalMinutes NOTIFY autosyncIntervalMinutesChanged)
    Q_PROPERTY(bool autosyncOnStartupAndClose READ autosyncOnStartupAndClose WRITE setAutosyncOnStartupAndClose NOTIFY autosyncOnStartupAndCloseChanged)
    Q_PROPERTY(bool minimizeToTray READ minimizeToTray WRITE setMinimizeToTray NOTIFY minimizeToTrayChanged)
    Q_PROPERTY(bool showOverviewOnStartup READ showOverviewOnStartup WRITE setShowOverviewOnStartup NOTIFY showOverviewOnStartupChanged)
    Q_PROPERTY(bool soundEnabled READ soundEnabled WRITE setSoundEnabled NOTIFY soundEnabledChanged)
    Q_PROPERTY(int windowWidth READ windowWidth WRITE setWindowWidth NOTIFY windowGeometryChanged)
    Q_PROPERTY(int windowHeight READ windowHeight WRITE setWindowHeight NOTIFY windowGeometryChanged)
    Q_PROPERTY(int fontScalePercent READ fontScalePercent WRITE setFontScalePercent NOTIFY fontScalePercentChanged)

public:
    explicit Settings(const QString &appName = QStringLiteral("productivity-hub"),
                      QObject *parent = nullptr);

    QString dataDir() const { return m_dataDir; }
    void setDataDir(const QString &path);

    int activeTab() const { return m_activeTab; }
    void setActiveTab(int tab);

    int autosyncIntervalMinutes() const { return m_autosyncIntervalMinutes; }
    void setAutosyncIntervalMinutes(int minutes);

    bool autosyncOnStartupAndClose() const { return m_autosyncOnStartupAndClose; }
    void setAutosyncOnStartupAndClose(bool enabled);

    bool minimizeToTray() const { return m_minimizeToTray; }
    void setMinimizeToTray(bool enabled);

    bool showOverviewOnStartup() const { return m_showOverviewOnStartup; }
    void setShowOverviewOnStartup(bool enabled);

    bool soundEnabled() const { return m_soundEnabled; }
    void setSoundEnabled(bool enabled);

    int windowWidth() const { return m_windowWidth; }
    void setWindowWidth(int w);

    int windowHeight() const { return m_windowHeight; }
    void setWindowHeight(int h);

    int fontScalePercent() const { return m_fontScalePercent; }
    void setFontScalePercent(int percent);

    static QString defaultDataDir();

signals:
    void dataDirChanged();
    void activeTabChanged();
    void autosyncIntervalMinutesChanged();
    void autosyncOnStartupAndCloseChanged();
    void minimizeToTrayChanged();
    void showOverviewOnStartupChanged();
    void soundEnabledChanged();
    void windowGeometryChanged();
    void fontScalePercentChanged();

private:
    void save() const;

    QString m_appName;
    QString m_dataDir;
    int m_activeTab = 0;
    int m_autosyncIntervalMinutes = 0;
    bool m_autosyncOnStartupAndClose = true;
    bool m_minimizeToTray = false;
    bool m_showOverviewOnStartup = false;
    bool m_soundEnabled = true;
    int m_windowWidth = 1140;
    int m_windowHeight = 760;
    int m_fontScalePercent = 100;
};
