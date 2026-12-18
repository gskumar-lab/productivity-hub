#pragma once

#include <QObject>
#include <QString>
#include <QVariantList>

class CorePaths;
class FilePicker;
class GitSync;
class RemindersModel;
class RoutineModel;
class TasksModel;

// Master coordinator for cross-module actions: folder selection in Settings,
// master notification dispatch, master 4-hourly cron toggle, log viewing,
// and reference manuals for all 7 suite modules.
class HubBackend : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool masterCronEnabled READ masterCronEnabled NOTIFY cronChanged)
    Q_PROPERTY(QString hubLogText READ hubLogText NOTIFY logsChanged)
    Q_PROPERTY(QString syncLogText READ syncLogText NOTIFY logsChanged)
    Q_PROPERTY(QVariantList dependencies READ dependencies NOTIFY dependenciesChanged)

public:
    HubBackend(CorePaths *paths, GitSync *gitSync, FilePicker *filePicker,
               RoutineModel *routine, TasksModel *tasks, RemindersModel *reminders,
               QObject *parent = nullptr);

    bool masterCronEnabled() const;
    QString hubLogText() const { return m_hubLogText; }
    QString syncLogText() const { return m_syncLogText; }
    QVariantList dependencies() const { return m_dependencies; }

    Q_INVOKABLE void browseDataFolder();
    Q_INVOKABLE bool applyDataFolder(const QString &path);
    Q_INVOKABLE bool toggleMasterCron(const QString &schedule = QStringLiteral("4h"));
    Q_INVOKABLE void runMasterCheck(bool interactiveActions = false);
    Q_INVOKABLE void sendTestNotification();
    Q_INVOKABLE void refreshLogs();
    Q_INVOKABLE void refreshDependencies();
    Q_INVOKABLE bool installDependencies();
    Q_INVOKABLE QString manualText(const QString &topic) const;

signals:
    void cronChanged();
    void logsChanged();
    void dependenciesChanged();
    void notice(const QString &message);
    void errorOccurred(const QString &message);

private:
    static QString readTail(const QString &path, int maxBytes = 65536);

    CorePaths *m_paths = nullptr;
    GitSync *m_gitSync = nullptr;
    FilePicker *m_filePicker = nullptr;
    RoutineModel *m_routine = nullptr;
    TasksModel *m_tasks = nullptr;
    RemindersModel *m_reminders = nullptr;

    QString m_hubLogText;
    QString m_syncLogText;
    QVariantList m_dependencies;
};
