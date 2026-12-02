#pragma once

#include <QLockFile>
#include <QObject>
#include <QString>
#include <QStringList>
#include <functional>
#include <memory>

class CorePaths;

// Asynchronous Git synchronization engine matching ~/.productivity-suite/lib/core.sh:
// advisory lock on state/sync.lock, non-interactive SSH/HTTPS env, auto-init,
// auto-commit, fetch/ahead/behind calculation, pull --rebase, push, and both
// automatic (autosync) and interactive (GUI) conflict handling.
class GitSync : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool syncing READ syncing NOTIFY stateChanged)
    Q_PROPERTY(bool hasRemote READ hasRemote NOTIFY stateChanged)
    Q_PROPERTY(bool needsRemote READ needsRemote NOTIFY stateChanged)
    Q_PROPERTY(bool conflict READ conflict NOTIFY stateChanged)
    Q_PROPERTY(QString remoteUrl READ remoteUrl NOTIFY stateChanged)
    Q_PROPERTY(QString branch READ branch NOTIFY stateChanged)
    Q_PROPERTY(QString statusText READ statusText NOTIFY stateChanged)
    Q_PROPERTY(QString logText READ logText NOTIFY stateChanged)

public:
    enum ConflictChoice {
        KeepLocal = 0,
        UseRemote = 1,
        Abort = 2
    };
    Q_ENUM(ConflictChoice)

    explicit GitSync(CorePaths *paths, QObject *parent = nullptr);
    ~GitSync() override;

    bool syncing() const { return m_syncing; }
    bool hasRemote() const { return !m_remoteUrl.isEmpty(); }
    bool needsRemote() const { return m_needsRemote; }
    bool conflict() const { return m_conflict; }
    QString remoteUrl() const { return m_remoteUrl; }
    QString branch() const { return m_branch; }
    QString statusText() const { return m_statusText; }
    QString logText() const { return m_log; }

    Q_INVOKABLE void refresh();
    Q_INVOKABLE void sync(bool interactive = true);
    Q_INVOKABLE void autoSync();
    Q_INVOKABLE void setRemoteUrl(const QString &url, bool syncAfter = true);
    Q_INVOKABLE void removeRemote();
    Q_INVOKABLE void resolveConflict(int choice);

    // Synchronous entry point for headless CLI (--sync). Returns 0 on success, 1 on failure.
    int syncBlocking();

signals:
    void stateChanged();
    void remoteUrlRequired();
    void conflictDetected();
    void dataReloaded();
    void finished(bool ok, const QString &message);

private:
    struct Result {
        bool ok = false;
        int exitCode = -1;
        QString output;
    };

    Result runSync(const QStringList &args, int timeoutMs = 30000, bool extraGitEditorTrue = false) const;
    void runAsync(const QStringList &args, int timeoutMs,
                  std::function<void(const Result &)> done,
                  bool extraGitEditorTrue = false);

    bool prepareRepository(QString *errorOut);
    void begin(bool automatic, bool interactive);
    void fetchRemote();
    void reconcileWithRemote();
    void pushToRemote();
    void handleDivergence();
    void finish(bool ok, const QString &message, const QString &urgency = QStringLiteral("normal"),
                int notifyMs = 3000);
    void appendLog(const QString &line);
    void setStatus(const QString &text);

    static bool isOfflineError(const QString &output);
    static bool isMissingRemoteRef(const QString &output);

    CorePaths *m_paths = nullptr;
    std::unique_ptr<QLockFile> m_lock;
    bool m_syncing = false;
    bool m_needsRemote = false;
    bool m_conflict = false;
    bool m_automatic = false;
    bool m_interactive = true;
    bool m_autoPending = false;
    QString m_remoteUrl;
    QString m_branch = QStringLiteral("main");
    QString m_statusText;
    QString m_log;
};
