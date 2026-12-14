#pragma once

#include <QDateTime>
#include <QFileSystemWatcher>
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

public:
    explicit RemindersModel(CorePaths *paths, QObject *parent = nullptr);

    QVariantList activeReminders() const { return m_reminders; }

    Q_INVOKABLE void reload();
    Q_INVOKABLE bool addReminder(const QString &timeExpr, const QString &message);
    Q_INVOKABLE bool cancelReminder(int id);
    Q_INVOKABLE bool notifySummary(bool interactiveAction = false) const;

    QStringList listLines() const;

    // Pure time parser (unit-testable with explicit reference QDateTime).
    static bool parseReminderTime(const QString &rawInput, int *secsOut, QString *labelOut,
                                  const QDateTime &now = QDateTime::currentDateTime());

    // Runs inside the detached worker process (`productivity-hub --reminder-worker <jobFile>`).
    static int runWorker(const QString &jobFilePath);

signals:
    void remindersChanged();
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
    };

    static bool isPidAlive(qint64 pid);
    static QString formatRemaining(qint64 secs);

    CorePaths *m_paths = nullptr;
    QFileSystemWatcher m_watcher;
    QTimer m_refreshTimer;
    QList<Job> m_jobs;
    QVariantList m_reminders;
};
