#pragma once

#include <QDateTime>
#include <QFileSystemWatcher>
#include <QHash>
#include <QObject>
#include <QString>
#include <QTimer>
#include <QVariantList>

class CorePaths;

// Background reminder scheduler matching prod-reminders: parses durations
// (15m, 2h, 45 -> minutes, 14:30 clock time), persists 4-line .job files,
// spawns detached worker processes that survive closing the window, and
// supports interactive Snooze 10m / Dismiss notifications + k<id> cancel.
class RemindersModel : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList activeReminders READ activeReminders NOTIFY remindersChanged)
    Q_PROPERTY(QVariantList history READ history NOTIFY historyChanged)
    Q_PROPERTY(int missedCount READ missedCount NOTIFY historyChanged)
    Q_PROPERTY(int tick READ tick NOTIFY tickUpdated)

public:
    explicit RemindersModel(CorePaths *paths, QObject *parent = nullptr);

    QVariantList activeReminders() const { return m_reminders; }
    QVariantList history() const { return m_history; }
    int missedCount() const;
    int tick() const { return m_tick; }
    Q_INVOKABLE QVariantMap reminderLive(int id) const;

    Q_INVOKABLE void reload();
    Q_INVOKABLE bool addReminder(const QString &timeExpr, const QString &message,
                                 const QString &kind = QString());
    Q_INVOKABLE bool cancelReminder(int id);
    Q_INVOKABLE bool extendReminder(int id, int minutes = 10);
    Q_INVOKABLE bool updateReminder(int id, const QString &timeExpr, const QString &message);
    Q_INVOKABLE QVariantMap taskReminderStatus(const QString &taskRaw) const;
    Q_INVOKABLE bool rerunHistory(int index);
    Q_INVOKABLE void clearHistory();
    Q_INVOKABLE void acknowledgeMissed();
    Q_INVOKABLE bool notifySummary(bool interactiveAction = false) const;

    QStringList listLines() const;

    // Pure time parser (unit-testable with explicit reference QDateTime).
    static bool parseReminderTime(const QString &rawInput, int *secsOut, QString *labelOut,
                                  const QDateTime &now = QDateTime::currentDateTime(),
                                  QString *recurrenceOut = nullptr);

    // Runs inside the detached worker process (`productivity-hub --reminder-worker <jobFile>`).
    static int runWorker(const QString &jobFilePath);

signals:
    void remindersChanged();
    void tickUpdated();
    void historyChanged();
    void reminderFired(const QString &message);
    void errorOccurred(const QString &message);
    void notice(const QString &message);

private:
    struct Job {
        int id = 0;
        QString filePath;
        qint64 startEpoch = 0;
        qint64 secs = 0;
        qint64 pid = 0;
        QString message;
        QString recurrence;
        QString kind; // "" (general) or "task"
    };

    static bool isPidAlive(qint64 pid);
    static QString formatRemaining(qint64 secs);
    static QString formatFireAt(qint64 targetEpoch);
    static void appendHistoryToDir(const QString &remindersDir, const QString &message,
                                   qint64 firedAtEpoch, const QString &status,
                                   const QString &recurrence = QString());

    void tickCountdowns();
    void rebuildRemindersList(qint64 nowEpoch);
    void loadHistory();
    void saveHistory(const QVariantList &entries) const;

    CorePaths *m_paths = nullptr;
    QFileSystemWatcher m_watcher;
    QTimer m_refreshTimer;
    QList<Job> m_jobs;
    QVariantList m_reminders;
    QVariantList m_history;
    QHash<QString, Job> m_lastSeenJobs;
    int m_tick = 0;
};
