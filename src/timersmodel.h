#pragma once

#include <QFileSystemWatcher>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QVariantList>

class CorePaths;
class GitSync;

// Multi-timer engine matching prod-timers: Countdown, Stopwatch (with laps),
// Pomodoro (classic 25/5 + custom intervals), Presets (presets.txt), and
// live status file mirroring (/tmp/qtimer.status & state/timer.status).
class TimersModel : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList activeTimers READ activeTimers NOTIFY timersChanged)
    Q_PROPERTY(QVariantList recentTimers READ recentTimers NOTIFY timersChanged)
    Q_PROPERTY(QVariantList presets READ presets NOTIFY presetsChanged)
    Q_PROPERTY(bool hasRunning READ hasRunning NOTIFY timersChanged)
    Q_PROPERTY(bool hasFinished READ hasFinished NOTIFY timersChanged)
    Q_PROPERTY(bool autoAdvancePomodoro READ autoAdvancePomodoro WRITE setAutoAdvancePomodoro NOTIFY autoAdvanceChanged)
    Q_PROPERTY(int tick READ tick NOTIFY tickUpdated)

public:
    explicit TimersModel(CorePaths *paths, GitSync *gitSync = nullptr, QObject *parent = nullptr);
    ~TimersModel() override;

    QVariantList activeTimers() const;
    QVariantList recentTimers() const;
    QVariantList presets() const { return m_presets; }
    bool hasRunning() const;
    bool hasFinished() const;
    bool autoAdvancePomodoro() const { return m_autoAdvancePomodoro; }
    void setAutoAdvancePomodoro(bool autoAdvance);
    int tick() const { return m_tick; }
    Q_INVOKABLE QVariantMap timerLive(int id) const;

    Q_INVOKABLE int startCountdown(const QString &durationExpr, const QString &label = {});
    Q_INVOKABLE int startCountdownSecs(int secs, const QString &label = {});
    Q_INVOKABLE int startStopwatch(const QString &label = {});
    Q_INVOKABLE int startPomodoro(const QString &workExpr = QStringLiteral("25m"),
                                  const QString &breakExpr = QStringLiteral("5m"));
    Q_INVOKABLE int startPomodoroSecs(int workSecs, int breakSecs);
    Q_INVOKABLE int startPreset(const QString &name);

    Q_INVOKABLE void togglePause(int id);
    Q_INVOKABLE void skipTimer(int id);
    Q_INVOKABLE void resetTimer(int id);
    Q_INVOKABLE void stopTimer(int id);
    Q_INVOKABLE void extendTimer(int id, int seconds);
    Q_INVOKABLE void clearFinished();
    Q_INVOKABLE void lapStopwatch(int id);
    Q_INVOKABLE void copyLaps(int id);
    Q_INVOKABLE void advancePomodoro(int id);

    Q_INVOKABLE bool createPreset(const QString &name, const QString &durationExpr);
    Q_INVOKABLE bool deletePreset(const QString &name);
    Q_INVOKABLE void reloadPresets();

    static int parseDuration(const QString &input);
    static QString formatTime(int seconds);
    static int runWorker(const QString &stateDir);

signals:
    void timersChanged();
    void tickUpdated();
    void presetsChanged();
    void autoAdvanceChanged();
    void errorOccurred(const QString &message);
    void notice(const QString &message);

private:
    struct TimerEntry {
        int id = 0;
        QString kind;       // countdown, stopwatch, pomodoro
        QString label;
        int totalSecs = 0;
        int currentSecs = 0; // remaining for countdown/pomodoro, elapsed for stopwatch
        bool paused = false;
        bool finished = false;
        qint64 finishedEpoch = 0;
        QString phase;       // work, break, await_break, await_work
        int workSecs = 1500;
        int breakSecs = 300;
        int cycle = 1;
        QStringList laps;
    };

    static QVariantMap timerToMap(const TimerEntry &t);
    static QJsonObject timerToJson(const TimerEntry &t);
    static TimerEntry timerFromJson(const QJsonObject &obj);
    static QByteArray serializeTimersPayload(const QList<TimerEntry> &timers, int nextId,
                                             bool autoAdvance, qint64 savedAt);
    static void handleTimerReachedZero(TimerEntry &t, bool autoAdvance, qint64 nowEpoch);
    static QString formatTimerStatusLine(const TimerEntry &t);
    void startTicking();
    void onTick();
    void saveState() const;
    void loadState();
    void stopBackgroundWorker() const;
    void updateStatusFiles(bool writeStateFile = true);
    void clearStatusFiles();
    void ensureDefaultPresets();
    bool savePresets(QString *err = nullptr);
    int findIndex(int id) const;

    CorePaths *m_paths = nullptr;
    GitSync *m_gitSync = nullptr;
    QFileSystemWatcher m_watcher;
    QTimer m_tickTimer;
    QList<TimerEntry> m_timers;
    QVariantList m_presets;
    int m_nextId = 1;
    int m_tick = 0;
    qint64 m_lastTickEpoch = 0;
    bool m_autoAdvancePomodoro = false;
};
