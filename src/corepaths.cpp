#include "corepaths.h"
#include "settings.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QSaveFile>
#include <QStandardPaths>

CorePaths::CorePaths(Settings *settings, const QString &overrideRoot, QObject *parent)
    : QObject(parent),
      m_settings(settings),
      m_overrideRoot(normalizePath(overrideRoot)),
      m_usingOverride(!overrideRoot.trimmed().isEmpty())
{
    resolveRoot();
    ensureDirectories();
}

QString CorePaths::normalizePath(const QString &path)
{
    QString trimmed = path.trimmed();
    if (trimmed.isEmpty())
        return {};
    if (trimmed.startsWith(QStringLiteral("~/")))
        trimmed = QDir::homePath() + trimmed.mid(1);
    else if (trimmed == QStringLiteral("~"))
        trimmed = QDir::homePath();
    return QDir::cleanPath(trimmed);
}

void CorePaths::resolveRoot()
{
    QString root = m_overrideRoot;
    if (root.isEmpty()) {
        const QString envSuite = normalizePath(qEnvironmentVariable("SUITE_ROOT"));
        const QString envProd = normalizePath(qEnvironmentVariable("PRODUCTIVITY_HUB_DATA_DIR"));
        if (!envProd.isEmpty()) {
            root = envProd;
            m_usingOverride = true;
        } else if (!envSuite.isEmpty()) {
            root = envSuite;
            m_usingOverride = true;
        }
    }
    if (root.isEmpty() && m_settings && !m_settings->dataDir().isEmpty())
        root = normalizePath(m_settings->dataDir());
    if (root.isEmpty())
        root = Settings::defaultDataDir();

    m_suiteRoot = root;
    m_dataDir = m_suiteRoot + QStringLiteral("/data");
    m_stateDir = m_suiteRoot + QStringLiteral("/state");
}

QString CorePaths::notesDir() const
{
    if (!m_usingOverride) {
        const QString env = normalizePath(qEnvironmentVariable("NOTES_DIR"));
        if (!env.isEmpty())
            return env;
    }
    return m_dataDir + QStringLiteral("/notes");
}

QString CorePaths::quickNotesFile() const
{
    return notesDir() + QStringLiteral("/quick-notes.txt");
}

QString CorePaths::routineDir() const
{
    if (!m_usingOverride) {
        const QString env = normalizePath(qEnvironmentVariable("ROUTINE_DIR"));
        if (!env.isEmpty())
            return env;
    }
    return m_dataDir + QStringLiteral("/routine");
}

QString CorePaths::todoDir() const
{
    if (!m_usingOverride) {
        const QString envTodo = normalizePath(qEnvironmentVariable("TODO_DIR"));
        if (!envTodo.isEmpty())
            return envTodo;
        const QString envTux = normalizePath(qEnvironmentVariable("TUXEDO_DIR"));
        if (!envTux.isEmpty())
            return envTux;
    }
    return m_dataDir + QStringLiteral("/Todo");
}

QString CorePaths::todoFile() const
{
    if (!m_usingOverride) {
        const QString envFile = normalizePath(qEnvironmentVariable("TODO_FILE"));
        if (!envFile.isEmpty())
            return envFile;
    }
    return todoDir() + QStringLiteral("/todo.txt");
}

QString CorePaths::doneFile() const
{
    return QFileInfo(todoFile()).absolutePath() + QStringLiteral("/done.txt");
}

QString CorePaths::inboxFile() const
{
    return QFileInfo(todoFile()).absolutePath() + QStringLiteral("/inbox.txt");
}

QString CorePaths::checklistsDir() const
{
    return todoDir() + QStringLiteral("/checklists");
}

QString CorePaths::activeChecklistsDir() const
{
    return checklistsDir() + QStringLiteral("/active");
}

QString CorePaths::timersDir() const
{
    if (!m_usingOverride) {
        const QString env = normalizePath(qEnvironmentVariable("TIMERS_DATA_DIR"));
        if (!env.isEmpty())
            return env;
    }
    return m_dataDir + QStringLiteral("/timers");
}

QString CorePaths::presetsFile() const
{
    return timersDir() + QStringLiteral("/presets.txt");
}

QString CorePaths::remindersDir() const
{
    return m_stateDir + QStringLiteral("/reminders");
}

QString CorePaths::autosyncFile() const
{
    return m_suiteRoot + QStringLiteral("/.autosync");
}

QString CorePaths::hubLogFile() const
{
    return m_stateDir + QStringLiteral("/hub.log");
}

QString CorePaths::syncLogFile() const
{
    return m_stateDir + QStringLiteral("/sync.log");
}

QString CorePaths::syncLockFile() const
{
    return m_stateDir + QStringLiteral("/sync.lock");
}

QString CorePaths::timerStatusFile() const
{
    return m_stateDir + QStringLiteral("/timer.status");
}

QString CorePaths::timersStateFile() const
{
    return m_stateDir + QStringLiteral("/timers.json");
}

QString CorePaths::timerWorkerPidFile() const
{
    return m_stateDir + QStringLiteral("/timer-worker.pid");
}

QString CorePaths::tmpTimerStatusFile()
{
    return QStringLiteral("/tmp/qtimer.status");
}

bool CorePaths::autosyncEnabled() const
{
    return QFileInfo::exists(autosyncFile());
}

bool CorePaths::setAutosyncEnabled(bool enabled)
{
    if (enabled == autosyncEnabled())
        return true;
    if (enabled) {
        ensureDirectories();
        QFile f(autosyncFile());
        if (!f.open(QIODevice::WriteOnly))
            return false;
        f.close();
    } else {
        if (QFileInfo::exists(autosyncFile()) && !QFile::remove(autosyncFile()))
            return false;
    }
    emit autosyncChanged();
    return true;
}

bool CorePaths::toggleAutosync()
{
    return setAutosyncEnabled(!autosyncEnabled());
}

bool CorePaths::setDataRoot(const QString &path, QString *errorOut)
{
    const QString normalized = normalizePath(path);
    if (normalized.isEmpty()) {
        if (errorOut)
            *errorOut = tr("Data directory path cannot be empty.");
        return false;
    }

    const QFileInfo info(normalized);
    if (info.exists() && !info.isDir()) {
        if (errorOut)
            *errorOut = tr("Selected path is a file, not a folder: %1").arg(normalized);
        return false;
    }

    QDir rootDir;
    if (!rootDir.mkpath(normalized)) {
        if (errorOut)
            *errorOut = tr("Cannot create data directory: %1").arg(normalized);
        return false;
    }

    // Verify write permission with a temporary probe before switching.
    QFile probe(normalized + QStringLiteral("/.productivity_hub_write_probe"));
    if (!probe.open(QIODevice::WriteOnly)) {
        if (errorOut)
            *errorOut = tr("Data directory is not writable: %1").arg(normalized);
        return false;
    }
    probe.close();
    probe.remove();

    const QString prevOverride = m_overrideRoot;
    const bool prevUsingOverride = m_usingOverride;
    const QString prevSuiteRoot = m_suiteRoot;
    const QString prevDataDir = m_dataDir;
    const QString prevStateDir = m_stateDir;
    const QString prevSettingsDir = m_settings ? m_settings->dataDir() : QString();

    m_overrideRoot.clear();
    m_usingOverride = false;
    if (m_settings)
        m_settings->setDataDir(normalized);

    m_suiteRoot = normalized;
    m_dataDir = m_suiteRoot + QStringLiteral("/data");
    m_stateDir = m_suiteRoot + QStringLiteral("/state");

    if (!ensureDirectories(errorOut)) {
        m_overrideRoot = prevOverride;
        m_usingOverride = prevUsingOverride;
        m_suiteRoot = prevSuiteRoot;
        m_dataDir = prevDataDir;
        m_stateDir = prevStateDir;
        if (m_settings)
            m_settings->setDataDir(prevSettingsDir);
        return false;
    }

    emit pathsChanged();
    emit autosyncChanged();
    logEvent(QStringLiteral("Data folder set to %1").arg(m_suiteRoot));
    return true;
}

bool CorePaths::ensureDirectories(QString *errorOut) const
{
    const QStringList dirs{
        m_suiteRoot,
        m_dataDir,
        m_stateDir,
        notesDir(),
        routineDir(),
        todoDir(),
        checklistsDir(),
        activeChecklistsDir(),
        timersDir(),
        remindersDir()
    };

    QDir dir;
    for (const QString &d : dirs) {
        if (!dir.mkpath(d)) {
            if (errorOut)
                *errorOut = tr("Cannot create directory: %1").arg(d);
            return false;
        }
    }
    return true;
}

void CorePaths::logEvent(const QString &message)
{
    const QString stamp = QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss"));
    appendLine(hubLogFile(), QStringLiteral("[%1] %2").arg(stamp, message));
    emit logUpdated();
}

bool CorePaths::writeFileAtomically(const QString &path, const QByteArray &data, QString *errorOut)
{
    const QFileInfo info(path);
    QDir parent = info.dir();
    if (!parent.exists() && !parent.mkpath(QStringLiteral("."))) {
        if (errorOut)
            *errorOut = tr("Cannot create parent folder for %1").arg(path);
        return false;
    }

    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        if (errorOut)
            *errorOut = file.errorString();
        return false;
    }
    if (file.write(data) != data.size()) {
        file.cancelWriting();
        if (errorOut)
            *errorOut = file.errorString();
        return false;
    }
    if (!file.commit()) {
        if (errorOut)
            *errorOut = file.errorString();
        return false;
    }
    return true;
}

bool CorePaths::appendLine(const QString &path, const QString &line, QString *errorOut)
{
    const QFileInfo info(path);
    QDir parent = info.dir();
    if (!parent.exists() && !parent.mkpath(QStringLiteral("."))) {
        if (errorOut)
            *errorOut = tr("Cannot create parent folder for %1").arg(path);
        return false;
    }

    QFile file(path);
    if (!file.open(QIODevice::Append | QIODevice::Text)) {
        if (errorOut)
            *errorOut = file.errorString();
        return false;
    }
    const QByteArray bytes = line.toUtf8() + '\n';
    if (file.write(bytes) != bytes.size()) {
        if (errorOut)
            *errorOut = file.errorString();
        return false;
    }
    return true;
}

QString CorePaths::terminalExecutable()
{
    const QString env = qEnvironmentVariable("TERMINAL").trimmed();
    if (!env.isEmpty() && env != QStringLiteral("xdg-terminal-exec")) {
        const QString found = QStandardPaths::findExecutable(env);
        if (!found.isEmpty())
            return found;
    }
    const QStringList candidates{
        QStringLiteral("xdg-terminal-exec"),
        QStringLiteral("foot"),
        QStringLiteral("kitty"),
        QStringLiteral("alacritty"),
        QStringLiteral("ghostty"),
        QStringLiteral("gnome-terminal"),
        QStringLiteral("konsole"),
        QStringLiteral("xfce4-terminal"),
        QStringLiteral("xterm")
    };
    for (const QString &c : candidates) {
        const QString exe = QStandardPaths::findExecutable(c);
        if (!exe.isEmpty())
            return exe;
    }
    return {};
}

QString CorePaths::editorExecutable()
{
    const QString env = qEnvironmentVariable("EDITOR").trimmed();
    if (!env.isEmpty()) {
        const QStringList parts = QProcess::splitCommand(env);
        const QString bin = parts.value(0);
        const QString found = QStandardPaths::findExecutable(bin);
        if (!found.isEmpty())
            return env;
    }
    for (const QString &c : {QStringLiteral("nvim"), QStringLiteral("vim"),
                              QStringLiteral("nano"), QStringLiteral("vi")}) {
        if (!QStandardPaths::findExecutable(c).isEmpty())
            return c;
    }
    return {};
}

bool CorePaths::launchInTerminal(const QString &appId, const QStringList &commandAndArgs,
                                 QString *errorOut)
{
    const QString term = terminalExecutable();
    if (term.isEmpty()) {
        if (errorOut)
            *errorOut = tr("No terminal emulator found in PATH.");
        return false;
    }

    const QString base = QFileInfo(term).fileName();
    QStringList args;
    if (base == QStringLiteral("foot")) {
        args << QStringLiteral("-a") << appId << QStringLiteral("--title") << appId
             << QStringLiteral("-e") << commandAndArgs;
    } else if (base == QStringLiteral("gnome-terminal")) {
        args << QStringLiteral("--") << commandAndArgs;
    } else if (base == QStringLiteral("xdg-terminal-exec")) {
        args << commandAndArgs;
    } else {
        args << QStringLiteral("-e") << commandAndArgs;
    }

    if (!QProcess::startDetached(term, args)) {
        if (errorOut)
            *errorOut = tr("Failed to launch terminal: %1").arg(term);
        return false;
    }
    return true;
}

bool CorePaths::openInEditor(const QString &appId, const QString &filePath,
                             int lineNumber, QString *errorOut)
{
    const QString editor = editorExecutable();
    if (editor.isEmpty()) {
        if (errorOut)
            *errorOut = tr("No text editor ($EDITOR) found.");
        return false;
    }
    QStringList cmd = QProcess::splitCommand(editor);
    if (lineNumber > 0)
        cmd << QStringLiteral("+%1").arg(lineNumber);
    cmd << filePath;
    return launchInTerminal(appId, cmd, errorOut);
}
