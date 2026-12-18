#pragma once

#include <QObject>
#include <QString>
#include <QStringList>

class Settings;

// Resolves the user-configurable data root (CLI/test override -> env ->
// Settings -> ~/.productivity-suite), maintains exact legacy directory layout,
// and provides atomic file persistence and event logging.
class CorePaths : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString suiteRoot READ suiteRoot NOTIFY pathsChanged)
    Q_PROPERTY(QString dataDir READ dataDir NOTIFY pathsChanged)
    Q_PROPERTY(QString stateDir READ stateDir NOTIFY pathsChanged)
    Q_PROPERTY(QString notesDir READ notesDir NOTIFY pathsChanged)
    Q_PROPERTY(QString routineDir READ routineDir NOTIFY pathsChanged)
    Q_PROPERTY(QString todoDir READ todoDir NOTIFY pathsChanged)
    Q_PROPERTY(QString timersDir READ timersDir NOTIFY pathsChanged)
    Q_PROPERTY(QString remindersDir READ remindersDir NOTIFY pathsChanged)
    Q_PROPERTY(bool autosyncEnabled READ autosyncEnabled NOTIFY autosyncChanged)

public:
    explicit CorePaths(Settings *settings = nullptr,
                       const QString &overrideRoot = {},
                       QObject *parent = nullptr);

    QString suiteRoot() const { return m_suiteRoot; }
    QString dataDir() const { return m_dataDir; }
    QString stateDir() const { return m_stateDir; }

    QString notesDir() const;
    QString quickNotesFile() const;
    QString routineDir() const;
    QString todoDir() const;
    QString todoFile() const;
    QString doneFile() const;
    QString inboxFile() const;
    QString checklistsDir() const;
    QString activeChecklistsDir() const;
    QString timersDir() const;
    QString presetsFile() const;
    QString remindersDir() const;

    QString autosyncFile() const;
    QString hubLogFile() const;
    QString syncLogFile() const;
    QString syncLockFile() const;
    QString timerStatusFile() const;
    QString timersStateFile() const;
    QString timerWorkerPidFile() const;
    static QString tmpTimerStatusFile();

    bool autosyncEnabled() const;
    Q_INVOKABLE bool setAutosyncEnabled(bool enabled);
    Q_INVOKABLE bool toggleAutosync();

    Q_INVOKABLE bool setDataRoot(const QString &path, QString *errorOut = nullptr);
    Q_INVOKABLE bool ensureDirectories(QString *errorOut = nullptr) const;
    Q_INVOKABLE void logEvent(const QString &message);

    static bool writeFileAtomically(const QString &path, const QByteArray &data,
                                    QString *errorOut = nullptr);
    static bool appendLine(const QString &path, const QString &line,
                           QString *errorOut = nullptr);
    static QString terminalExecutable();
    static QString editorExecutable();
    static bool launchInTerminal(const QString &appId, const QStringList &commandAndArgs,
                                 QString *errorOut = nullptr);
    static bool openInEditor(const QString &appId, const QString &filePath,
                             int lineNumber = 0, QString *errorOut = nullptr);
    static QString normalizePath(const QString &path);

signals:
    void pathsChanged();
    void autosyncChanged();
    void logUpdated();

private:
    void resolveRoot();

    Settings *m_settings = nullptr;
    QString m_overrideRoot;
    bool m_usingOverride = false;
    QString m_suiteRoot;
    QString m_dataDir;
    QString m_stateDir;
};
