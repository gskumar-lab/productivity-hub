#include "gitsync.h"
#include "corepaths.h"
#include "notifier.h"

#include <QDateTime>
#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QProcessEnvironment>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QTimer>

namespace {
QProcessEnvironment nonInteractiveGitEnv(bool editorTrue)
{
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.insert(QStringLiteral("GIT_TERMINAL_PROMPT"), QStringLiteral("0"));
    env.insert(QStringLiteral("GIT_ASKPASS"), QStringLiteral("/bin/true"));
    env.insert(QStringLiteral("GIT_SSH_COMMAND"),
               QStringLiteral("ssh -o BatchMode=yes -o ConnectTimeout=10"));
    if (editorTrue)
        env.insert(QStringLiteral("GIT_EDITOR"), QStringLiteral("true"));
    return env;
}
} // namespace

GitSync::GitSync(CorePaths *paths, QObject *parent)
    : QObject(parent),
      m_paths(paths)
{
    if (m_paths) {
        connect(m_paths, &CorePaths::pathsChanged, this, &GitSync::refresh);
        refresh();
    }
}

GitSync::~GitSync()
{
    if (m_lock)
        m_lock->unlock();
}

bool GitSync::isOfflineError(const QString &output)
{
    const QString lower = output.toLower();
    return lower.contains(QStringLiteral("could not resolve host"))
           || lower.contains(QStringLiteral("temporary failure in name resolution"))
           || lower.contains(QStringLiteral("network is unreachable"))
           || lower.contains(QStringLiteral("no route to host"))
           || lower.contains(QStringLiteral("connection timed out"))
           || lower.contains(QStringLiteral("timed out"));
}

bool GitSync::isMissingRemoteRef(const QString &output)
{
    const QString lower = output.toLower();
    return lower.contains(QStringLiteral("couldn't find remote ref"))
           || lower.contains(QStringLiteral("not found"));
}

GitSync::Result GitSync::runSync(const QStringList &args, int timeoutMs,
                                 bool extraGitEditorTrue) const
{
    Result res;
    if (!m_paths)
        return res;
    const QString gitExe = QStandardPaths::findExecutable(QStringLiteral("git"));
    if (gitExe.isEmpty()) {
        res.output = tr("'git' is not installed.");
        return res;
    }

    QProcess proc;
    proc.setWorkingDirectory(m_paths->dataDir());
    proc.setProcessEnvironment(nonInteractiveGitEnv(extraGitEditorTrue));
    proc.start(gitExe, args);
    if (!proc.waitForStarted(3000)) {
        res.output = tr("Failed to start git.");
        return res;
    }
    if (!proc.waitForFinished(timeoutMs)) {
        proc.kill();
        proc.waitForFinished(1000);
        res.output = tr("Git command timed out.");
        return res;
    }
    res.exitCode = proc.exitCode();
    res.ok = (proc.exitStatus() == QProcess::NormalExit && res.exitCode == 0);
    const QString out = QString::fromUtf8(proc.readAllStandardOutput());
    const QString err = QString::fromUtf8(proc.readAllStandardError());
    res.output = (out + err).trimmed();
    return res;
}

void GitSync::runAsync(const QStringList &args, int timeoutMs,
                       std::function<void(const Result &)> done,
                       bool extraGitEditorTrue)
{
    if (!m_paths) {
        if (done)
            done(Result{false, -1, tr("Missing paths.")});
        return;
    }
    const QString gitExe = QStandardPaths::findExecutable(QStringLiteral("git"));
    if (gitExe.isEmpty()) {
        if (done)
            done(Result{false, -1, tr("'git' is not installed.")});
        return;
    }

    auto *proc = new QProcess(this);
    proc->setWorkingDirectory(m_paths->dataDir());
    proc->setProcessEnvironment(nonInteractiveGitEnv(extraGitEditorTrue));

    auto *timer = new QTimer(proc);
    timer->setSingleShot(true);
    timer->setInterval(timeoutMs);

    auto timedOut = QSharedPointer<bool>::create(false);
    auto completed = QSharedPointer<bool>::create(false);
    connect(timer, &QTimer::timeout, proc, [proc, timedOut] {
        *timedOut = true;
        proc->kill();
    });

    connect(proc, &QProcess::errorOccurred, this, [proc, timer, timedOut, completed, done](QProcess::ProcessError) {
        if (*completed)
            return;
        *completed = true;
        timer->stop();
        Result res;
        res.output = *timedOut ? tr("Git command timed out.") : proc->errorString();
        proc->deleteLater();
        if (done)
            done(res);
    });

    connect(proc, &QProcess::finished, this,
            [proc, timer, timedOut, completed, done](int code, QProcess::ExitStatus status) {
                if (*completed)
                    return;
                *completed = true;
                timer->stop();
                Result res;
                res.exitCode = code;
                res.ok = (!*timedOut && status == QProcess::NormalExit && code == 0);
                const QString out = QString::fromUtf8(proc->readAllStandardOutput());
                const QString err = QString::fromUtf8(proc->readAllStandardError());
                res.output = *timedOut ? tr("Git command timed out.") : (out + err).trimmed();
                proc->deleteLater();
                if (done)
                    done(res);
            });

    timer->start();
    proc->start(gitExe, args);
}

void GitSync::refresh()
{
    if (!m_paths)
        return;

    m_remoteUrl.clear();
    m_needsRemote = false;

    if (QFileInfo::exists(m_paths->dataDir() + QStringLiteral("/.git"))) {
        const Result remote = runSync({QStringLiteral("remote"), QStringLiteral("get-url"),
                                       QStringLiteral("origin")}, 5000);
        if (remote.ok)
            m_remoteUrl = remote.output.trimmed();
    }

    const QFileInfo syncLogInfo(m_paths->syncLogFile());
    if (syncLogInfo.exists()) {
        QFile f(m_paths->syncLogFile());
        if (f.open(QIODevice::ReadOnly)) {
            constexpr qint64 maxBytes = 64 * 1024;
            if (f.size() > maxBytes) {
                f.seek(f.size() - maxBytes);
                f.readLine(); // align to next line boundary (also avoids partial UTF-8 lead bytes)
            }
            m_log = QString::fromUtf8(f.readAll());
        }
    }

    if (m_statusText.isEmpty())
        m_statusText = m_remoteUrl.isEmpty() ? tr("No remote configured") : tr("Ready");
    emit stateChanged();
}

void GitSync::appendLog(const QString &line)
{
    const QString stamp = QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss"));
    const QString entry = QStringLiteral("[%1] %2").arg(stamp, line);
    if (!m_log.isEmpty())
        m_log += QLatin1Char('\n');
    m_log += entry;
    if (m_paths)
        CorePaths::appendLine(m_paths->syncLogFile(), entry);
    emit stateChanged();
}

void GitSync::setStatus(const QString &text)
{
    m_statusText = text;
    emit stateChanged();
}

bool GitSync::prepareRepository(QString *errorOut)
{
    if (!m_paths || !m_paths->ensureDirectories(errorOut))
        return false;

    const QString gitDir = m_paths->dataDir() + QStringLiteral("/.git");
    if (!QFileInfo::exists(gitDir)) {
        appendLog(QStringLiteral("Initializing Git repository in %1").arg(m_paths->dataDir()));
        if (!runSync({QStringLiteral("init")}, 10000).ok) {
            if (errorOut)
                *errorOut = tr("Failed to initialize git repository.");
            return false;
        }
        runSync({QStringLiteral("config"), QStringLiteral("user.name"),
                 QStringLiteral("Productivity Hub")}, 5000);
        runSync({QStringLiteral("config"), QStringLiteral("user.email"),
                 QStringLiteral("hub@local")}, 5000);

        const QString keepFile = m_paths->dataDir() + QStringLiteral("/.sync_keep");
        QFile keep(keepFile);
        if (keep.open(QIODevice::WriteOnly))
            keep.close();
        runSync({QStringLiteral("add"), QStringLiteral(".sync_keep")}, 5000);
        runSync({QStringLiteral("commit"), QStringLiteral("-m"),
                 QStringLiteral("Initial automated commit")}, 10000);
    }

    const Result remoteRes = runSync({QStringLiteral("remote"), QStringLiteral("get-url"),
                                      QStringLiteral("origin")}, 5000);
    m_remoteUrl = remoteRes.ok ? remoteRes.output.trimmed() : QString();
    return true;
}

void GitSync::sync(bool interactive)
{
    begin(false, interactive);
}

void GitSync::autoSync()
{
    if (!m_paths || !m_paths->autosyncEnabled())
        return;
    if (m_syncing) {
        m_autoPending = true;
        return;
    }
    m_paths->logEvent(QStringLiteral("Autosync triggered"));
    begin(true, false);
}

void GitSync::setRemoteUrl(const QString &url, bool syncAfter)
{
    const QString clean = url.trimmed();
    if (clean.isEmpty() || !m_paths)
        return;
    if (m_syncing) {
        setStatus(tr("Cannot change remote while sync is in progress."));
        return;
    }
    if (clean.startsWith(QLatin1Char('-')) || clean.startsWith(QStringLiteral("ext::"), Qt::CaseInsensitive)) {
        setStatus(tr("Invalid Git remote URL."));
        return;
    }

    QString err;
    if (!prepareRepository(&err)) {
        appendLog(err);
        setStatus(err);
        return;
    }

    const Result existing = runSync({QStringLiteral("remote"), QStringLiteral("get-url"),
                                     QStringLiteral("origin")}, 5000);
    const QString subcmd = existing.ok ? QStringLiteral("set-url") : QStringLiteral("add");
    const Result res = runSync({QStringLiteral("remote"), subcmd,
                                QStringLiteral("origin"), clean}, 5000);
    if (!res.ok) {
        appendLog(res.output);
        setStatus(res.output);
        return;
    }

    m_remoteUrl = clean;
    m_needsRemote = false;
    appendLog(QStringLiteral("Remote origin set to %1").arg(clean));
    emit stateChanged();
    if (syncAfter)
        sync(true);
}

void GitSync::removeRemote()
{
    if (!m_paths)
        return;
    runSync({QStringLiteral("remote"), QStringLiteral("remove"), QStringLiteral("origin")}, 5000);
    m_remoteUrl.clear();
    m_needsRemote = false;
    setStatus(tr("No remote configured"));
    appendLog(QStringLiteral("Remote origin removed"));
}

void GitSync::begin(bool automatic, bool interactive)
{
    if (m_syncing || !m_paths)
        return;

    m_syncing = true;
    m_automatic = automatic;
    m_interactive = interactive;
    m_conflict = false;
    m_needsRemote = false;
    setStatus(tr("Preparing sync..."));

    m_lock = std::make_unique<QLockFile>(m_paths->syncLockFile());
    m_lock->setStaleLockTime(120000);
    if (!m_lock->tryLock(0)) {
        m_lock.reset();
        m_syncing = false;
        appendLog(QStringLiteral("Sync skipped: another sync process holds sync.lock."));
        setStatus(tr("Sync already running"));
        emit finished(true, tr("Sync skipped: already running."));
        return;
    }

    QString err;
    if (!prepareRepository(&err)) {
        finish(false, err, QStringLiteral("critical"), 0);
        return;
    }

    if (m_remoteUrl.isEmpty()) {
        if (m_interactive) {
            m_needsRemote = true;
            m_syncing = false;
            if (m_lock) {
                m_lock->unlock();
                m_lock.reset();
            }
            setStatus(tr("Remote missing. Enter a Git remote URL."));
            emit remoteUrlRequired();
            return;
        }
        finish(false, tr("No Git remote URL configured."), QStringLiteral("critical"), 0);
        return;
    }

    const Result coRes = runSync({QStringLiteral("checkout"), QStringLiteral("-B"), m_branch}, 10000);
    if (!coRes.ok) {
        finish(false, tr("Branch checkout failed: %1").arg(coRes.output), QStringLiteral("critical"), 0);
        return;
    }

    const Result statusRes = runSync({QStringLiteral("status"), QStringLiteral("--porcelain")}, 10000);
    if (statusRes.ok && !statusRes.output.isEmpty()) {
        const Result addRes = runSync({QStringLiteral("add"), QStringLiteral(".")}, 10000);
        if (!addRes.ok) {
            finish(false, tr("Staging changes failed: %1").arg(addRes.output), QStringLiteral("critical"), 0);
            return;
        }
        const QString msg = QStringLiteral("Auto-commit: %1")
                                .arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss")));
        const Result commitRes = runSync({QStringLiteral("commit"), QStringLiteral("-m"), msg}, 15000);
        if (!commitRes.ok) {
            finish(false, tr("Commit failed: %1").arg(commitRes.output), QStringLiteral("critical"), 0);
            return;
        }
        appendLog(msg);
    }

    fetchRemote();
}

void GitSync::fetchRemote()
{
    setStatus(tr("Fetching origin/%1...").arg(m_branch));
    runAsync({QStringLiteral("fetch"), QStringLiteral("origin"), m_branch}, 30000,
             [this](const Result &res) {
                 if (!res.ok) {
                     if (isOfflineError(res.output)) {
                         finish(true, tr("Offline Mode: Local changes committed."),
                                QStringLiteral("normal"), 3000);
                         return;
                     }
                     // Remote branch does not exist yet -> push initial branch.
                     if (isMissingRemoteRef(res.output)) {
                         setStatus(tr("Pushing initial branch..."));
                         runAsync({QStringLiteral("push"), QStringLiteral("-u"),
                                   QStringLiteral("origin"), m_branch}, 30000,
                                  [this](const Result &pushRes) {
                                      if (pushRes.ok) {
                                          finish(true, tr("Initial branch pushed to remote."),
                                                 QStringLiteral("normal"), 3000);
                                      } else if (isOfflineError(pushRes.output)) {
                                          finish(true, tr("Offline Mode: Local changes committed."),
                                                 QStringLiteral("normal"), 3000);
                                      } else {
                                          finish(false, tr("Failed to push initial branch: %1").arg(pushRes.output),
                                                 QStringLiteral("critical"), 0);
                                      }
                                  });
                         return;
                     }
                     finish(false, tr("Fetch failed: %1").arg(res.output), QStringLiteral("critical"), 0);
                     return;
                 }
                 reconcileWithRemote();
             });
}

void GitSync::reconcileWithRemote()
{
    const Result countsRes =
        runSync({QStringLiteral("rev-list"), QStringLiteral("--left-right"),
                 QStringLiteral("--count"),
                 QStringLiteral("%1...origin/%1").arg(m_branch)}, 5000);

    int ahead = 0;
    int behind = 0;
    if (countsRes.ok) {
        const QStringList parts = countsRes.output.split(QRegularExpression(QStringLiteral("\\s+")),
                                                         Qt::SkipEmptyParts);
        if (parts.size() >= 2) {
            ahead = parts.at(0).toInt();
            behind = parts.at(1).toInt();
        }
    }

    if (ahead == 0 && behind == 0) {
        finish(true, tr("Data is already synchronized."), QStringLiteral("normal"), 1000);
        return;
    }

    if (ahead == 0 && behind > 0) {
        setStatus(tr("Pulling remote updates..."));
        runAsync({QStringLiteral("pull"), QStringLiteral("--rebase"),
                  QStringLiteral("origin"), m_branch}, 30000,
                 [this](const Result &res) {
                     if (!res.ok) {
                         runSync({QStringLiteral("rebase"), QStringLiteral("--abort")}, 5000);
                         finish(false, tr("Pull failed: %1").arg(res.output), QStringLiteral("critical"), 0);
                         return;
                     }
                     emit dataReloaded();
                     finish(true, tr("Pulled latest updates from remote."), QStringLiteral("normal"), 3000);
                 });
        return;
    }

    if (ahead > 0 && behind == 0) {
        pushToRemote();
        return;
    }

    handleDivergence();
}

void GitSync::pushToRemote()
{
    setStatus(tr("Pushing local updates..."));
    runAsync({QStringLiteral("push"), QStringLiteral("origin"), m_branch}, 30000,
             [this](const Result &res) {
                 if (!res.ok) {
                     finish(false, tr("Push failed: %1").arg(res.output), QStringLiteral("critical"), 0);
                     return;
                 }
                 finish(true, tr("Pushed local updates to remote."), QStringLiteral("normal"), 1500);
             });
}

void GitSync::handleDivergence()
{
    setStatus(tr("Divergence detected, rebasing..."));
    runAsync({QStringLiteral("rebase"), QStringLiteral("origin/%1").arg(m_branch)}, 30000,
             [this](const Result &res) {
                 if (res.ok) {
                     emit dataReloaded();
                     runAsync({QStringLiteral("push"), QStringLiteral("origin"), m_branch}, 30000,
                              [this](const Result &pushRes) {
                                  if (pushRes.ok) {
                                      finish(true, tr("Rebase and push successful."),
                                             QStringLiteral("normal"), 2000);
                                  } else {
                                      finish(false, tr("Push after rebase failed: %1").arg(pushRes.output),
                                             QStringLiteral("critical"), 0);
                                  }
                              });
                     return;
                 }

                 if (m_interactive && !m_automatic) {
                     m_conflict = true;
                     setStatus(tr("Conflict detected. Choose Keep Local, Use Remote, or Abort."));
                     appendLog(QStringLiteral("Rebase conflict awaiting user choice."));
                     emit stateChanged();
                     emit conflictDetected();
                     return;
                 }

                 // Automatic background autosync follows core.sh local-wins strategy.
                 resolveConflict(KeepLocal);
             });
}

void GitSync::resolveConflict(int choice)
{
    if (!m_paths || !m_syncing)
        return;

    if (choice == Abort) {
        runSync({QStringLiteral("rebase"), QStringLiteral("--abort")}, 5000);
        m_conflict = false;
        finish(false, tr("Sync aborted due to conflicts."), QStringLiteral("critical"), 0);
        return;
    }

    const QString sideFlag = (choice == UseRemote) ? QStringLiteral("--ours")
                                                   : QStringLiteral("--theirs");
    appendLog(choice == UseRemote ? QStringLiteral("Resolving conflict keeping remote changes.")
                                  : QStringLiteral("Resolving conflict applying local preference."));

    Result cont;
    for (int step = 0; step < 20; ++step) {
        const Result coRes = runSync({QStringLiteral("checkout"), sideFlag, QStringLiteral(".")}, 10000);
        const Result addRes = runSync({QStringLiteral("add"), QStringLiteral(".")}, 10000);
        if (!coRes.ok || !addRes.ok) {
            runSync({QStringLiteral("rebase"), QStringLiteral("--abort")}, 5000);
            m_conflict = false;
            finish(false, tr("Rebase failed. Manual review required."), QStringLiteral("critical"), 0);
            return;
        }
        cont = runSync({QStringLiteral("rebase"), QStringLiteral("--continue")}, 30000, true);
        if (cont.ok || !QFileInfo::exists(m_paths->dataDir() + QStringLiteral("/.git/rebase-merge")))
            break;
    }
    m_conflict = false;
    if (!cont.ok) {
        runSync({QStringLiteral("rebase"), QStringLiteral("--abort")}, 5000);
        finish(false, tr("Rebase failed. Manual review required."), QStringLiteral("critical"), 0);
        return;
    }

    emit dataReloaded();
    runAsync({QStringLiteral("push"), QStringLiteral("origin"), m_branch}, 30000,
             [this](const Result &pushRes) {
                 if (pushRes.ok) {
                     finish(true, tr("Conflict resolved automatically. Sync complete."),
                            QStringLiteral("normal"), 3000);
                 } else {
                     finish(false, tr("Push after conflict resolution failed: %1").arg(pushRes.output),
                            QStringLiteral("critical"), 0);
                 }
             });
}

void GitSync::finish(bool ok, const QString &message, const QString &urgency, int notifyMs)
{
    m_syncing = false;
    m_conflict = false;
    if (m_lock) {
        m_lock->unlock();
        m_lock.reset();
    }
    setStatus(message);
    appendLog(message);
    if (m_paths)
        m_paths->logEvent(QStringLiteral("GitSync: %1").arg(message));
    Notifier::send(ok ? tr("Productivity Hub") : tr("Sync Error"), message, urgency, notifyMs);
    emit finished(ok, message);

    if (m_autoPending) {
        m_autoPending = false;
        QTimer::singleShot(100, this, &GitSync::autoSync);
    }
}

int GitSync::syncBlocking()
{
    QEventLoop loop;
    bool resultOk = false;
    const QMetaObject::Connection conn =
        connect(this, &GitSync::finished, &loop, [&](bool ok, const QString &) {
            resultOk = ok;
            loop.quit();
        });
    sync(false);
    if (m_syncing)
        loop.exec();
    disconnect(conn);
    return resultOk ? 0 : 1;
}
