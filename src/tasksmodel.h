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

// Self-contained native todo.txt task engine and checklists manager (zero
// external tuxedo/fzf dependencies) with full format compatibility for
// todo.txt, done.txt, inbox.txt, and checklists/*.txt.
class TasksModel : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList tasks READ tasks NOTIFY stateChanged)
    Q_PROPERTY(QStringList projects READ projects NOTIFY stateChanged)
    Q_PROPERTY(QStringList contexts READ contexts NOTIFY stateChanged)
    Q_PROPERTY(int pendingCount READ pendingCount NOTIFY stateChanged)
    Q_PROPERTY(int todayCount READ todayCount NOTIFY stateChanged)
    Q_PROPERTY(int overdueCount READ overdueCount NOTIFY stateChanged)
    Q_PROPERTY(int completedCount READ completedCount NOTIFY stateChanged)

    Q_PROPERTY(QString filterMode READ filterMode WRITE setFilterMode NOTIFY filterChanged)
    Q_PROPERTY(QString projectFilter READ projectFilter WRITE setProjectFilter NOTIFY filterChanged)
    Q_PROPERTY(QString contextFilter READ contextFilter WRITE setContextFilter NOTIFY filterChanged)
    Q_PROPERTY(QString searchQuery READ searchQuery WRITE setSearchQuery NOTIFY filterChanged)
    Q_PROPERTY(QString sortMode READ sortMode WRITE setSortMode NOTIFY filterChanged)
    Q_PROPERTY(bool showHiddenThreshold READ showHiddenThreshold WRITE setShowHiddenThreshold NOTIFY filterChanged)

    // Checklists
    Q_PROPERTY(QStringList checklistTemplates READ checklistTemplates NOTIFY checklistsChanged)
    Q_PROPERTY(QVariantList activeChecklists READ activeChecklists NOTIFY checklistsChanged)
    Q_PROPERTY(QString currentChecklistFile READ currentChecklistFile NOTIFY checklistsChanged)
    Q_PROPERTY(QString currentChecklistTitle READ currentChecklistTitle NOTIFY checklistsChanged)
    Q_PROPERTY(QVariantList currentChecklistItems READ currentChecklistItems NOTIFY checklistsChanged)

    // Cron states
    Q_PROPERTY(bool todayCronEnabled READ todayCronEnabled NOTIFY cronChanged)
    Q_PROPERTY(bool overdueCronEnabled READ overdueCronEnabled NOTIFY cronChanged)

public:
    struct TodoItem {
        int lineNumber = 0; // 1-based line in todo.txt
        QString raw;
        bool done = false;
        QString priority;
        QString created;
        QString completed;
        QStringList projects;
        QStringList contexts;
        QString due;
        QString rec;
        QString threshold;
    };

    explicit TasksModel(CorePaths *paths, GitSync *gitSync = nullptr, QObject *parent = nullptr);

    QVariantList tasks() const { return m_cachedTasks; }
    QStringList projects() const { return m_projects; }
    QStringList contexts() const { return m_contexts; }
    int pendingCount() const { return m_pendingCount; }
    int todayCount() const { return m_todayCount; }
    int overdueCount() const { return m_overdueCount; }
    int completedCount() const { return m_completedCount; }

    QString filterMode() const { return m_filterMode; }
    void setFilterMode(const QString &mode);
    QString projectFilter() const { return m_projectFilter; }
    void setProjectFilter(const QString &project);
    QString contextFilter() const { return m_contextFilter; }
    void setContextFilter(const QString &context);
    QString searchQuery() const { return m_searchQuery; }
    void setSearchQuery(const QString &query);
    QString sortMode() const { return m_sortMode; }
    void setSortMode(const QString &mode);
    bool showHiddenThreshold() const { return m_showHiddenThreshold; }
    void setShowHiddenThreshold(bool show);

    QStringList checklistTemplates() const { return m_checklistTemplates; }
    QVariantList activeChecklists() const { return m_activeChecklists; }
    QString currentChecklistFile() const { return m_currentChecklistFile; }
    QString currentChecklistTitle() const { return m_currentChecklistTitle; }
    QVariantList currentChecklistItems() const { return m_currentChecklistItems; }

    bool todayCronEnabled() const;
    bool overdueCronEnabled() const;

    // Task operations
    Q_INVOKABLE void reload();
    Q_INVOKABLE bool addTask(const QString &rawText, const QString &priority = {},
                             const QString &dueExpr = {});
    Q_INVOKABLE bool replaceTask(int lineNumber, const QString &newRawText);
    Q_INVOKABLE bool appendTask(int lineNumber, const QString &suffix);
    Q_INVOKABLE bool prependTask(int lineNumber, const QString &prefix);
    Q_INVOKABLE bool setPriority(int lineNumber, const QString &priority);
    Q_INVOKABLE bool toggleDone(int lineNumber);
    Q_INVOKABLE bool deleteTask(int lineNumber);
    Q_INVOKABLE int archiveCompleted();
    Q_INVOKABLE int mergeInbox();

    // Checklists operations
    Q_INVOKABLE void reloadChecklists();
    Q_INVOKABLE bool startChecklistFromTemplate(const QString &templateFile);
    Q_INVOKABLE bool createBlankChecklist(const QString &name, const QString &itemsText);
    Q_INVOKABLE bool saveChecklistTemplate(const QString &name, const QString &itemsText);
    Q_INVOKABLE bool deleteChecklistTemplate(const QString &templateFile);
    Q_INVOKABLE void openChecklist(const QString &activeFileName);
    Q_INVOKABLE bool toggleChecklistItem(int itemIndex);
    Q_INVOKABLE bool addChecklistItem(const QString &text);
    Q_INVOKABLE bool removeChecklistItem(int itemIndex);
    Q_INVOKABLE int exportChecklistItemsToTodo(const QVariantList &itemIndices);
    Q_INVOKABLE int exportAllUncheckedToTodo();
    Q_INVOKABLE bool deleteActiveChecklist(const QString &activeFileName);
    Q_INVOKABLE bool openChecklistInEditor(const QString &activeFileName);

    // Reminders & Cron
    Q_INVOKABLE int countReminders(const QString &mode, const QDate &today = QDate::currentDate()) const;
    Q_INVOKABLE bool notifyReminders(const QString &mode, bool interactiveAction = false) const;
    Q_INVOKABLE bool toggleTasksCron(const QString &mode);

    // CLI / JSON helpers
    QList<TodoItem> allItems() const { return m_items; }
    QVariantList itemsAsVariant(const QStringList &terms = {}) const;

    // Pure parsing helpers (unit-testable)
    static TodoItem parseLine(const QString &line, int lineNumber = 0);
    static QString expandNaturalDates(const QString &text, const QDate &today = QDate::currentDate());
    static QDate parseDateExpression(const QString &expr, const QDate &today = QDate::currentDate());
    static QString advanceRecurrence(const QDate &baseDate, const QString &recSpec);
    static QString checklistBaseName(const QString &fileName);

signals:
    void stateChanged();
    void filterChanged();
    void checklistsChanged();
    void cronChanged();
    void errorOccurred(const QString &message);
    void notice(const QString &message);

private:
    bool saveLines(const QStringList &lines, QString *err = nullptr);
    QStringList readTodoLines() const;
    void rearmWatcher();
    void rebuildTasksCache();
    void triggerSync();
    bool writeSortedChecklist(const QString &filePath, const QStringList &rawLines);

    CorePaths *m_paths = nullptr;
    GitSync *m_gitSync = nullptr;
    QFileSystemWatcher m_watcher;
    QTimer m_watchDebounce;

    QList<TodoItem> m_items;
    QVariantList m_cachedTasks;
    QStringList m_projects;
    QStringList m_contexts;
    int m_pendingCount = 0;
    int m_todayCount = 0;
    int m_overdueCount = 0;
    int m_completedCount = 0;

    QString m_filterMode = QStringLiteral("pending");
    QString m_sortMode = QStringLiteral("priority");
    QString m_projectFilter;
    QString m_contextFilter;
    QString m_searchQuery;
    bool m_showHiddenThreshold = false;

    QStringList m_checklistTemplates;
    QVariantList m_activeChecklists;
    QString m_currentChecklistFile;
    QString m_currentChecklistTitle;
    QVariantList m_currentChecklistItems;
};
