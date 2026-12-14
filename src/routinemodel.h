#pragma once

#include <QDate>
#include <QFileSystemWatcher>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QVariantList>

class CorePaths;
class GitSync;

// Daily routine & habit planner matching prod-routine: midnight/startup rollover
// into history.log, @Daily/@Weekday/@Weekend/@Mon..@Sun filtering with
// multiplicity-preserving done/skip subtraction, streaks & analytics, 30-day
// history drilldown, and an integrated routine Pomodoro engine.
class RoutineModel : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString todayLabel READ todayLabel NOTIFY stateChanged)
    Q_PROPERTY(QStringList todoTasks READ todoTasks NOTIFY stateChanged)
    Q_PROPERTY(QStringList doneTasks READ doneTasks NOTIFY stateChanged)
    Q_PROPERTY(QStringList skipTasks READ skipTasks NOTIFY stateChanged)
    Q_PROPERTY(QStringList masterTasks READ masterTasks NOTIFY stateChanged)
    Q_PROPERTY(int todoCount READ todoCount NOTIFY stateChanged)
    Q_PROPERTY(int doneCount READ doneCount NOTIFY stateChanged)
    Q_PROPERTY(int skipCount READ skipCount NOTIFY stateChanged)
    Q_PROPERTY(int totalCount READ totalCount NOTIFY stateChanged)
    Q_PROPERTY(int progressPercent READ progressPercent NOTIFY stateChanged)
    Q_PROPERTY(QVariantList topCompleted READ topCompleted NOTIFY analyticsChanged)
    Q_PROPERTY(QVariantList topMissed READ topMissed NOTIFY analyticsChanged)
    Q_PROPERTY(QVariantList topSkipped READ topSkipped NOTIFY analyticsChanged)
    Q_PROPERTY(QVariantList streaks READ streaks NOTIFY analyticsChanged)
    Q_PROPERTY(QVariantList historyDates READ historyDates NOTIFY analyticsChanged)

    // Integrated Routine Pomodoro
    Q_PROPERTY(bool pomoActive READ pomoActive NOTIFY pomoChanged)
    Q_PROPERTY(QString pomoPhase READ pomoPhase NOTIFY pomoChanged)
    Q_PROPERTY(QString pomoTask READ pomoTask NOTIFY pomoChanged)
    Q_PROPERTY(bool pomoPaused READ pomoPaused NOTIFY pomoChanged)
    Q_PROPERTY(int pomoRemainingSecs READ pomoRemainingSecs NOTIFY pomoChanged)
    Q_PROPERTY(int pomoTotalSecs READ pomoTotalSecs NOTIFY pomoChanged)
    Q_PROPERTY(QString pomoTimeText READ pomoTimeText NOTIFY pomoChanged)
    Q_PROPERTY(qreal pomoProgress READ pomoProgress NOTIFY pomoChanged)

public:
    explicit RoutineModel(CorePaths *paths, GitSync *gitSync = nullptr, QObject *parent = nullptr);

    QString todayLabel() const;
    QStringList todoTasks() const { return m_todoTasks; }
    QStringList doneTasks() const { return m_doneTasks; }
    QStringList skipTasks() const { return m_skipTasks; }
    QStringList masterTasks() const { return m_masterTasks; }
    int todoCount() const { return m_todoTasks.size(); }
    int doneCount() const { return m_doneTasks.size(); }
    int skipCount() const { return m_skipTasks.size(); }
    int totalCount() const { return m_todoTasks.size() + m_doneTasks.size() + m_skipTasks.size(); }
    int progressPercent() const;

    QVariantList topCompleted() const { return m_topCompleted; }
    QVariantList topMissed() const { return m_topMissed; }
    QVariantList topSkipped() const { return m_topSkipped; }
    QVariantList streaks() const { return m_streaks; }
    QVariantList historyDates() const { return m_historyDates; }

    bool pomoActive() const { return m_pomoPhase != QStringLiteral("idle"); }
    QString pomoPhase() const { return m_pomoPhase; }
    QString pomoTask() const { return m_pomoTask; }
    bool pomoPaused() const { return m_pomoPaused; }
    int pomoRemainingSecs() const { return m_pomoRemainingSecs; }
    int pomoTotalSecs() const { return m_pomoTotalSecs; }
    QString pomoTimeText() const;
    qreal pomoProgress() const;

    Q_INVOKABLE void reload();
    Q_INVOKABLE bool completeTask(int index);
    Q_INVOKABLE bool completeTaskByText(const QString &task);
    Q_INVOKABLE bool skipTask(int index);
    Q_INVOKABLE bool addTask(const QString &task);
    Q_INVOKABLE bool editTask(const QString &oldTask, const QString &newTask);
    Q_INVOKABLE bool deleteTask(const QString &task);
    Q_INVOKABLE bool undoTask(const QString &task, bool fromDone);
    Q_INVOKABLE bool moveMasterTask(int fromIndex, int toIndex);
    Q_INVOKABLE bool openMasterInEditor();
    Q_INVOKABLE void refreshAnalytics();
    Q_INVOKABLE QVariantList historyForDate(const QString &dateStr) const;

    // Routine Pomodoro actions
    Q_INVOKABLE void startPomodoro(const QString &task, int workSecs = 1500, int breakSecs = 300);
    Q_INVOKABLE void togglePomodoroPause();
    Q_INVOKABLE void completePomodoroTask();
    Q_INVOKABLE void skipPomodoroPhase();
    Q_INVOKABLE void startPomodoroBreak();
    Q_INVOKABLE void restartPomodoroWork();
    Q_INVOKABLE void stopPomodoro();

    QString statusLine() const;
    bool notifyIfRemaining(bool interactiveAction = false) const;

    // Exposed for unit testing with explicit dates
    void checkRollover(const QDate &today = QDate::currentDate());
    void syncTodo(const QDate &today = QDate::currentDate());
    static bool matchesScheduleTags(const QString &taskLine, const QDate &date);

signals:
    void stateChanged();
    void analyticsChanged();
    void pomoChanged();
    void errorOccurred(const QString &message);
    void notice(const QString &message);

private:
    QString masterFile() const;
    QString todoFile() const;
    QString doneFile() const;
    QString skipFile() const;
    QString historyFile() const;
    QString lastRunFile() const;

    static QStringList readLines(const QString &path);
    static bool writeLines(const QString &path, const QStringList &lines, QString *err = nullptr);
    static bool removeFirstOccurrence(const QString &path, const QString &target);
    static bool replaceFirstOccurrence(const QString &path, const QString &oldText, const QString &newText);

    void rearmWatcher();
    void onPomoTick();
    void triggerSync();

    CorePaths *m_paths = nullptr;
    GitSync *m_gitSync = nullptr;
    QFileSystemWatcher m_watcher;
    QTimer m_watchDebounce;
    QTimer m_midnightTimer;
    QDate m_activeDate;
    QDate m_pinnedDate;

    QStringList m_masterTasks;
    QStringList m_todoTasks;
    QStringList m_doneTasks;
    QStringList m_skipTasks;

    QVariantList m_topCompleted;
    QVariantList m_topMissed;
    QVariantList m_topSkipped;
    QVariantList m_streaks;
    QVariantList m_historyDates;

    QTimer m_pomoTimer;
    QString m_pomoPhase = QStringLiteral("idle"); // idle, work, post_work, break
    QString m_pomoTask;
    bool m_pomoPaused = false;
    int m_pomoWorkSecs = 1500;
    int m_pomoBreakSecs = 300;
    int m_pomoRemainingSecs = 0;
    int m_pomoTotalSecs = 1500;
};
