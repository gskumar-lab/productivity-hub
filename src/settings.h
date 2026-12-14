#pragma once

#include <QObject>
#include <QString>

// Persists user preferences (configured data directory and active workspace tab)
// in INI user scope so they remain separate from the synced data folder.
class Settings : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString dataDir READ dataDir WRITE setDataDir NOTIFY dataDirChanged)
    Q_PROPERTY(int activeTab READ activeTab WRITE setActiveTab NOTIFY activeTabChanged)

public:
    explicit Settings(const QString &appName = QStringLiteral("productivity-hub"),
                      QObject *parent = nullptr);

    QString dataDir() const { return m_dataDir; }
    void setDataDir(const QString &path);

    int activeTab() const { return m_activeTab; }
    void setActiveTab(int tab);

    static QString defaultDataDir();

signals:
    void dataDirChanged();
    void activeTabChanged();

private:
    void save() const;

    QString m_appName;
    QString m_dataDir;
    int m_activeTab = 0;
};
