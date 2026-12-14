#include "notesmodel.h"
#include "corepaths.h"
#include "gitsync.h"
#include "notifier.h"

#include <QClipboard>
#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QHash>
#include <QProcess>
#include <QRegularExpression>
#include <QSet>
#include <QVariantMap>
#include <algorithm>

namespace {
bool resolveSafeNotePath(const QString &notesDir, const QString &relPath, QString *absOut)
{
    if (notesDir.isEmpty() || relPath.isEmpty())
        return false;
    if (QDir::isAbsolutePath(relPath))
        return false;
    const QString cleaned = QDir::cleanPath(relPath);
    if (cleaned.isEmpty() || cleaned == QStringLiteral(".")
        || cleaned == QStringLiteral("..")
        || cleaned.startsWith(QStringLiteral("../"))) {
        return false;
    }
    const QDir root(notesDir);
    const QString candidate = root.filePath(cleaned);
    const QString rootCanon = QFileInfo(root.absolutePath()).canonicalFilePath();
    const QString targetCanon = QFileInfo(candidate).canonicalFilePath();
    if (!rootCanon.isEmpty() && !targetCanon.isEmpty()) {
        const QString prefix = rootCanon.endsWith(QLatin1Char('/')) ? rootCanon : (rootCanon + QLatin1Char('/'));
        if (!targetCanon.startsWith(prefix))
            return false;
    }
    if (absOut)
        *absOut = candidate;
    return true;
}
} // namespace

NotesModel::NotesModel(CorePaths *paths, GitSync *gitSync, QObject *parent)
    : QObject(parent),
      m_paths(paths),
      m_gitSync(gitSync)
{
    m_watchDebounce.setSingleShot(true);
    m_watchDebounce.setInterval(150);
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, [this] { m_watchDebounce.start(); });
    connect(&m_watcher, &QFileSystemWatcher::fileChanged, this, [this] { m_watchDebounce.start(); });
    connect(&m_watchDebounce, &QTimer::timeout, this, &NotesModel::reload);

    if (m_paths) {
        connect(m_paths, &CorePaths::pathsChanged, this, [this] {
            m_currentNotePath.clear();
            m_currentNoteContent.clear();
            reload();
        });
        if (m_gitSync)
            connect(m_gitSync, &GitSync::dataReloaded, this, &NotesModel::reload);
        reload();
    }
}

QString NotesModel::slugify(const QString &title)
{
    // Strip diacritics via NFKD decomposition, map non-alnum runs to '-', lowercase.
    const QString decomposed = title.normalized(QString::NormalizationForm_KD);
    QString ascii;
    ascii.reserve(decomposed.size());
    for (const QChar &ch : decomposed) {
        if (ch.category() == QChar::Mark_NonSpacing)
            continue;
        if (ch.isLetterOrNumber() && ch.unicode() < 128)
            ascii.append(ch.toLower());
        else
            ascii.append(QLatin1Char('-'));
    }
    static const QRegularExpression multiDash(QStringLiteral("-+"));
    ascii.replace(multiDash, QStringLiteral("-"));
    while (ascii.startsWith(QLatin1Char('-')))
        ascii.remove(0, 1);
    while (ascii.endsWith(QLatin1Char('-')))
        ascii.chop(1);
    return ascii.isEmpty() ? QStringLiteral("note") : ascii;
}

QString NotesModel::stripQuickNoteTimestamp(const QString &rawLine)
{
    static const QRegularExpression tsPrefix(
        QStringLiteral("^\\d{4}-\\d{2}-\\d{2} \\d{2}:\\d{2}:\\d{2} - "));
    QString out = rawLine;
    out.remove(tsPrefix);
    return out;
}

void NotesModel::reload()
{
    if (!m_paths)
        return;
    m_paths->ensureDirectories();
    scanVault();
    scanTags();
    loadQuickNotes();
    if (!m_searchQuery.trimmed().isEmpty())
        runSearch();
    if (!m_currentNotePath.isEmpty()) {
        if (m_allNotes.contains(m_currentNotePath))
            openNote(m_currentNotePath, m_currentHighlightLine);
        else {
            m_currentNotePath.clear();
            m_currentNoteContent.clear();
            emit currentNoteChanged();
        }
    }
    rearmWatcher();
    emit stateChanged();
}

void NotesModel::scanVault()
{
    m_allNotes.clear();
    m_folders = QStringList{QStringLiteral(".")};
    QSet<QString> folderSet;

    const QDir root(m_paths->notesDir());
    QDirIterator it(root.absolutePath(),
                    QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot,
                    QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QString abs = it.next();
        const QString rel = root.relativeFilePath(abs);
        if (rel.startsWith(QStringLiteral(".git")) || rel.contains(QStringLiteral("/.git")))
            continue;
        const QFileInfo fi(abs);
        if (fi.isDir()) {
            folderSet.insert(rel);
        } else if (fi.isFile() && rel.endsWith(QStringLiteral(".md"), Qt::CaseInsensitive)) {
            m_allNotes << rel;
        }
    }

    QStringList subFolders = folderSet.values();
    subFolders.sort(Qt::CaseInsensitive);
    m_folders << subFolders;

    std::sort(m_allNotes.begin(), m_allNotes.end(), std::greater<QString>());
}

void NotesModel::scanTags()
{
    m_tags.clear();
    m_notesByTag.clear();
    QHash<QString, int> counts;
    static const QRegularExpression tagRe(QStringLiteral("(?:^|\\s)(#[a-zA-Z0-9_-]+)"));
    const QDir root(m_paths->notesDir());

    for (const QString &rel : m_allNotes) {
        QFile f(root.filePath(rel));
        if (!f.open(QIODevice::ReadOnly | QIODevice::Text))
            continue;
        QSet<QString> tagsInFile;
        while (!f.atEnd()) {
            const QString line = QString::fromUtf8(f.readLine());
            auto matchIt = tagRe.globalMatch(line);
            while (matchIt.hasNext()) {
                const QString tag = matchIt.next().captured(1);
                counts[tag] += 1;
                tagsInFile.insert(tag);
            }
        }
        for (const QString &t : tagsInFile)
            m_notesByTag[t] << rel;
    }

    QList<QPair<QString, int>> pairs;
    for (auto it = counts.begin(); it != counts.end(); ++it)
        pairs.append({it.key(), it.value()});
    std::sort(pairs.begin(), pairs.end(), [](const auto &a, const auto &b) {
        if (a.second != b.second)
            return a.second > b.second;
        return a.first < b.first;
    });
    for (const auto &p : pairs) {
        QVariantMap m;
        m.insert(QStringLiteral("tag"), p.first);
        m.insert(QStringLiteral("count"), p.second);
        m_tags << m;
    }
}

void NotesModel::loadQuickNotes()
{
    m_quickNotes.clear();
    QFile f(m_paths->quickNotesFile());
    if (f.open(QIODevice::ReadOnly | QIODevice::Text)) {
        QStringList rawLines;
        while (!f.atEnd()) {
            const QString l = QString::fromUtf8(f.readLine()).trimmed();
            if (!l.isEmpty())
                rawLines << l;
        }
        // Reverse chronological order (tac)
        for (int i = rawLines.size() - 1; i >= 0; --i) {
            const QString &raw = rawLines.at(i);
            const QString clean = stripQuickNoteTimestamp(raw);
            QString ts;
            if (clean != raw)
                ts = raw.left(19);
            QVariantMap m;
            m.insert(QStringLiteral("raw"), raw);
            m.insert(QStringLiteral("timestamp"), ts);
            m.insert(QStringLiteral("text"), clean);
            m_quickNotes << m;
        }
    }
    emit quickNotesChanged();
}

void NotesModel::rearmWatcher()
{
    const auto existing = m_watcher.files() + m_watcher.directories();
    if (!existing.isEmpty())
        m_watcher.removePaths(existing);
    if (!m_paths)
        return;

    m_watcher.addPath(m_paths->notesDir());
    for (const QString &f : m_folders) {
        if (f == QStringLiteral("."))
            continue;
        const QString abs = m_paths->notesDir() + QLatin1Char('/') + f;
        if (QFileInfo::exists(abs))
            m_watcher.addPath(abs);
    }
    if (QFileInfo::exists(m_paths->quickNotesFile()))
        m_watcher.addPath(m_paths->quickNotesFile());
}

void NotesModel::triggerSync()
{
    // Sync runs on app startup, close, and optional interval instead of per-edit.
}

QStringList NotesModel::notes() const
{
    if (m_folderFilter.isEmpty() || m_folderFilter == QStringLiteral("."))
        return m_allNotes;
    const QString prefix = m_folderFilter + QLatin1Char('/');
    QStringList out;
    for (const QString &rel : m_allNotes) {
        if (rel.startsWith(prefix))
            out << rel;
    }
    return out;
}

void NotesModel::setFolderFilter(const QString &folder)
{
    if (m_folderFilter == folder)
        return;
    m_folderFilter = folder;
    emit stateChanged();
}

void NotesModel::setSelectedTag(const QString &tag)
{
    if (m_selectedTag == tag)
        return;
    m_selectedTag = tag;
    emit stateChanged();
}

QStringList NotesModel::tagFilteredNotes() const
{
    if (m_selectedTag.isEmpty())
        return {};
    return m_notesByTag.value(m_selectedTag);
}

void NotesModel::setSearchQuery(const QString &query)
{
    if (m_searchQuery == query)
        return;
    m_searchQuery = query;
    runSearch();
}

void NotesModel::runSearch()
{
    m_searchResults.clear();
    const QString needle = m_searchQuery.trimmed();
    if (!m_paths || needle.isEmpty()) {
        emit searchChanged();
        return;
    }

    const QDir root(m_paths->notesDir());
    for (const QString &rel : m_allNotes) {
        QFile f(root.filePath(rel));
        if (!f.open(QIODevice::ReadOnly | QIODevice::Text))
            continue;
        int lineNum = 0;
        while (!f.atEnd()) {
            ++lineNum;
            const QString line = QString::fromUtf8(f.readLine()).trimmed();
            if (line.contains(needle, Qt::CaseInsensitive)) {
                QVariantMap m;
                m.insert(QStringLiteral("relPath"), rel);
                m.insert(QStringLiteral("line"), lineNum);
                m.insert(QStringLiteral("text"), line);
                m_searchResults << m;
                if (m_searchResults.size() >= 250)
                    break;
            }
        }
        if (m_searchResults.size() >= 250)
            break;
    }

    if (m_searchResults.size() < 250 && QFileInfo::exists(m_paths->quickNotesFile())) {
        QFile qf(m_paths->quickNotesFile());
        if (qf.open(QIODevice::ReadOnly | QIODevice::Text)) {
            int lineNum = 0;
            while (!qf.atEnd() && m_searchResults.size() < 250) {
                ++lineNum;
                const QString line = QString::fromUtf8(qf.readLine()).trimmed();
                if (line.contains(needle, Qt::CaseInsensitive)) {
                    QVariantMap m;
                    m.insert(QStringLiteral("relPath"), QStringLiteral("quick-notes.txt"));
                    m.insert(QStringLiteral("isQuickNote"), true);
                    m.insert(QStringLiteral("line"), lineNum);
                    m.insert(QStringLiteral("text"), line);
                    m_searchResults << m;
                }
            }
        }
    }
    emit searchChanged();
}

QVariantList NotesModel::quickNotes() const
{
    const QString needle = m_quickSearchQuery.trimmed();
    if (needle.isEmpty())
        return m_quickNotes;
    QVariantList filtered;
    for (const QVariant &v : m_quickNotes) {
        const QVariantMap m = v.toMap();
        if (m.value(QStringLiteral("raw")).toString().contains(needle, Qt::CaseInsensitive))
            filtered << m;
    }
    return filtered;
}

void NotesModel::setQuickSearchQuery(const QString &query)
{
    if (m_quickSearchQuery == query)
        return;
    m_quickSearchQuery = query;
    emit quickNotesChanged();
}

void NotesModel::openNote(const QString &relPath, int lineNumber)
{
    if (!m_paths || relPath.isEmpty())
        return;
    QString fullPath;
    if (!resolveSafeNotePath(m_paths->notesDir(), relPath, &fullPath)) {
        emit errorOccurred(tr("Invalid note path: %1").arg(relPath));
        return;
    }
    QFile f(fullPath);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) {
        emit errorOccurred(tr("Cannot open note: %1").arg(relPath));
        return;
    }
    m_currentNotePath = relPath;
    m_currentNoteContent = QString::fromUtf8(f.readAll());
    m_currentHighlightLine = qMax(0, lineNumber);
    emit currentNoteChanged();
}

bool NotesModel::createNote(const QString &title, const QString &folder)
{
    if (!m_paths)
        return false;
    const QString cleanTitle = title.trimmed();
    if (cleanTitle.isEmpty()) {
        emit errorOccurred(tr("Note title cannot be empty."));
        return false;
    }

    QString targetDir = folder.trimmed();
    while (targetDir.startsWith(QLatin1Char('/')))
        targetDir.remove(0, 1);
    targetDir = QDir::cleanPath(targetDir);
    if (targetDir.isEmpty() || targetDir == QStringLiteral(".") || targetDir.startsWith(QStringLiteral("..")))
        targetDir = QStringLiteral(".");

    const QDir root(m_paths->notesDir());
    if (targetDir != QStringLiteral(".") && !root.mkpath(targetDir)) {
        emit errorOccurred(tr("Cannot create folder: %1").arg(targetDir));
        return false;
    }

    const QString fileName = slugify(cleanTitle) + QStringLiteral(".md");
    const QString relPath = (targetDir == QStringLiteral("."))
                                ? fileName
                                : (targetDir + QLatin1Char('/') + fileName);
    const QString absPath = root.filePath(relPath);

    if (!QFileInfo::exists(absPath)) {
        const QString initial =
            QStringLiteral("# %1\n\nTags: \nDate: %2\n")
                .arg(cleanTitle, QDate::currentDate().toString(QStringLiteral("yyyy-MM-dd")));
        QString err;
        if (!CorePaths::writeFileAtomically(absPath, initial.toUtf8(), &err)) {
            emit errorOccurred(err);
            return false;
        }
    }

    reload();
    openNote(relPath, 0);
    triggerSync();
    emit notice(tr("Opened note %1").arg(relPath));
    return true;
}

bool NotesModel::saveCurrentNote(const QString &content)
{
    if (!m_paths || m_currentNotePath.isEmpty())
        return false;
    QString absPath;
    if (!resolveSafeNotePath(m_paths->notesDir(), m_currentNotePath, &absPath)) {
        emit errorOccurred(tr("Invalid note path: %1").arg(m_currentNotePath));
        return false;
    }
    QString err;
    if (!CorePaths::writeFileAtomically(absPath, content.toUtf8(), &err)) {
        emit errorOccurred(err);
        return false;
    }
    m_currentNoteContent = content;
    scanTags();
    emit stateChanged();
    emit currentNoteChanged();
    triggerSync();
    emit notice(tr("Saved %1").arg(m_currentNotePath));
    return true;
}

bool NotesModel::deleteNote(const QString &relPath)
{
    if (!m_paths || relPath.isEmpty())
        return false;
    QString absPath;
    if (!resolveSafeNotePath(m_paths->notesDir(), relPath, &absPath)) {
        emit errorOccurred(tr("Invalid note path: %1").arg(relPath));
        return false;
    }
    if (!QFile::remove(absPath)) {
        emit errorOccurred(tr("Failed to delete %1").arg(relPath));
        return false;
    }
    if (m_currentNotePath == relPath) {
        m_currentNotePath.clear();
        m_currentNoteContent.clear();
        m_currentHighlightLine = 0;
        emit currentNoteChanged();
    }
    reload();
    triggerSync();
    emit notice(tr("Deleted %1").arg(relPath));
    return true;
}

bool NotesModel::openNoteInEditor(const QString &relPath, int lineNumber)
{
    if (!m_paths || relPath.isEmpty())
        return false;
    const QString editor = CorePaths::editorExecutable();
    if (editor.isEmpty()) {
        emit errorOccurred(tr("No text editor ($EDITOR) found."));
        return false;
    }
    QString absPath;
    if (!resolveSafeNotePath(m_paths->notesDir(), relPath, &absPath)) {
        emit errorOccurred(tr("Invalid note path: %1").arg(relPath));
        return false;
    }
    QStringList cmd = QProcess::splitCommand(editor);
    if (lineNumber > 0)
        cmd << QStringLiteral("+%1").arg(lineNumber);
    cmd << absPath;

    QString err;
    if (!CorePaths::launchInTerminal(QStringLiteral("Integrated Notetaker"), cmd, &err)) {
        emit errorOccurred(err);
        return false;
    }
    return true;
}

bool NotesModel::addQuickNote(const QString &text)
{
    if (!m_paths)
        return false;
    const QString clean = text.trimmed();
    if (clean.isEmpty()) {
        emit errorOccurred(tr("Quick note cannot be empty."));
        return false;
    }

    const QString stamp = QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss"));
    const QString line = QStringLiteral("%1 - %2").arg(stamp, clean);
    QString err;
    if (!CorePaths::appendLine(m_paths->quickNotesFile(), line, &err)) {
        emit errorOccurred(err);
        return false;
    }
    Notifier::send(tr("Quick Note"), tr("Saved successfully!"), QStringLiteral("normal"), 2000);
    loadQuickNotes();
    triggerSync();
    emit notice(tr("Quick note saved."));
    return true;
}

bool NotesModel::copyQuickNote(const QString &rawLine)
{
    const QString clean = stripQuickNoteTimestamp(rawLine);
    if (clean.isEmpty())
        return false;
    if (auto *cb = QGuiApplication::clipboard())
        cb->setText(clean);
    emit notice(tr("Copied to clipboard: %1").arg(clean));
    return true;
}

bool NotesModel::editQuickNote(const QString &rawLine, const QString &newText)
{
    if (!m_paths || rawLine.isEmpty() || newText.trimmed().isEmpty()) {
        emit errorOccurred(tr("Quick note cannot be empty."));
        return false;
    }

    QFile f(m_paths->quickNotesFile());
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) {
        emit errorOccurred(tr("Failed to open quick notes file."));
        return false;
    }

    QStringList lines;
    bool replaced = false;
    while (!f.atEnd()) {
        const QString line = QString::fromUtf8(f.readLine()).trimmed();
        if (line.isEmpty())
            continue;
        if (!replaced && line == rawLine) {
            const QString cleanOrig = stripQuickNoteTimestamp(rawLine);
            if (cleanOrig != rawLine && rawLine.size() > 22) {
                lines << rawLine.left(22) + newText.trimmed();
            } else {
                const QString stamp = QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss"));
                lines << QStringLiteral("%1 - %2").arg(stamp, newText.trimmed());
            }
            replaced = true;
        } else {
            lines << line;
        }
    }
    f.close();
    if (!replaced)
        return false;

    QByteArray out;
    for (const QString &l : lines) {
        out += l.toUtf8();
        out += '\n';
    }
    QString err;
    if (!CorePaths::writeFileAtomically(m_paths->quickNotesFile(), out, &err)) {
        emit errorOccurred(err);
        return false;
    }
    loadQuickNotes();
    triggerSync();
    emit notice(tr("Quick note updated."));
    return true;
}

bool NotesModel::deleteQuickNote(const QString &rawLine)
{
    if (!m_paths || rawLine.isEmpty())
        return false;
    QFile f(m_paths->quickNotesFile());
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) {
        emit errorOccurred(tr("Failed to open quick notes file."));
        return false;
    }

    QStringList lines;
    bool removed = false;
    while (!f.atEnd()) {
        const QString line = QString::fromUtf8(f.readLine()).trimmed();
        if (line.isEmpty())
            continue;
        if (!removed && line == rawLine) {
            removed = true;
            continue;
        }
        lines << line;
    }
    f.close();
    if (!removed)
        return false;

    QByteArray out;
    for (const QString &l : lines) {
        out += l.toUtf8();
        out += '\n';
    }
    QString err;
    if (!CorePaths::writeFileAtomically(m_paths->quickNotesFile(), out, &err)) {
        emit errorOccurred(err);
        return false;
    }
    loadQuickNotes();
    triggerSync();
    emit notice(tr("Quick note deleted."));
    return true;
}

bool NotesModel::openQuickNotesInEditor()
{
    if (!m_paths)
        return false;
    const QString editor = CorePaths::editorExecutable();
    if (editor.isEmpty()) {
        emit errorOccurred(tr("No text editor ($EDITOR) found."));
        return false;
    }
    QStringList cmd = QProcess::splitCommand(editor);
    cmd << m_paths->quickNotesFile();
    QString err;
    if (!CorePaths::launchInTerminal(QStringLiteral("quick-notes"), cmd, &err)) {
        emit errorOccurred(err);
        return false;
    }
    return true;
}
