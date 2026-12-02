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

// Markdown vault & quick-notes.txt manager matching prod-notes: nested folder
// creation, ASCII slugification, # Title / Tags / Date template, full-text
// search with line numbers, inline #tag frequency index, live preview/edit,
// optional external $EDITOR launch, and Wayland clipboard copy.
class NotesModel : public QObject {
    Q_OBJECT
    Q_PROPERTY(QStringList notes READ notes NOTIFY stateChanged)
    Q_PROPERTY(QStringList folders READ folders NOTIFY stateChanged)
    Q_PROPERTY(QString folderFilter READ folderFilter WRITE setFolderFilter NOTIFY stateChanged)
    Q_PROPERTY(QString currentNotePath READ currentNotePath NOTIFY currentNoteChanged)
    Q_PROPERTY(QString currentNoteContent READ currentNoteContent NOTIFY currentNoteChanged)
    Q_PROPERTY(int currentHighlightLine READ currentHighlightLine NOTIFY currentNoteChanged)
    Q_PROPERTY(QVariantList tags READ tags NOTIFY stateChanged)
    Q_PROPERTY(QString selectedTag READ selectedTag WRITE setSelectedTag NOTIFY stateChanged)
    Q_PROPERTY(QStringList tagFilteredNotes READ tagFilteredNotes NOTIFY stateChanged)
    Q_PROPERTY(QVariantList searchResults READ searchResults NOTIFY searchChanged)
    Q_PROPERTY(QString searchQuery READ searchQuery WRITE setSearchQuery NOTIFY searchChanged)
    Q_PROPERTY(QVariantList quickNotes READ quickNotes NOTIFY quickNotesChanged)
    Q_PROPERTY(QString quickSearchQuery READ quickSearchQuery WRITE setQuickSearchQuery NOTIFY quickNotesChanged)

public:
    explicit NotesModel(CorePaths *paths, GitSync *gitSync = nullptr, QObject *parent = nullptr);

    QStringList notes() const;
    QStringList folders() const { return m_folders; }
    QString folderFilter() const { return m_folderFilter; }
    void setFolderFilter(const QString &folder);

    QString currentNotePath() const { return m_currentNotePath; }
    QString currentNoteContent() const { return m_currentNoteContent; }
    int currentHighlightLine() const { return m_currentHighlightLine; }

    QVariantList tags() const { return m_tags; }
    QString selectedTag() const { return m_selectedTag; }
    void setSelectedTag(const QString &tag);
    QStringList tagFilteredNotes() const;

    QVariantList searchResults() const { return m_searchResults; }
    QString searchQuery() const { return m_searchQuery; }
    void setSearchQuery(const QString &query);

    QVariantList quickNotes() const;
    QString quickSearchQuery() const { return m_quickSearchQuery; }
    void setQuickSearchQuery(const QString &query);

    int totalNotesCount() const { return m_allNotes.size(); }
    int totalQuickNotesCount() const { return m_quickNotes.size(); }

    Q_INVOKABLE void reload();
    Q_INVOKABLE void openNote(const QString &relPath, int lineNumber = 0);
    Q_INVOKABLE bool createNote(const QString &title, const QString &folder = QStringLiteral("."));
    Q_INVOKABLE bool saveCurrentNote(const QString &content);
    Q_INVOKABLE bool deleteNote(const QString &relPath);
    Q_INVOKABLE bool openNoteInEditor(const QString &relPath, int lineNumber = 0);

    Q_INVOKABLE bool addQuickNote(const QString &text);
    Q_INVOKABLE bool copyQuickNote(const QString &rawLine);
    Q_INVOKABLE bool editQuickNote(const QString &rawLine, const QString &newText);
    Q_INVOKABLE bool deleteQuickNote(const QString &rawLine);
    Q_INVOKABLE bool openQuickNotesInEditor();

    static QString slugify(const QString &title);
    static QString stripQuickNoteTimestamp(const QString &rawLine);

signals:
    void stateChanged();
    void currentNoteChanged();
    void searchChanged();
    void quickNotesChanged();
    void errorOccurred(const QString &message);
    void notice(const QString &message);

private:
    void scanVault();
    void scanTags();
    void loadQuickNotes();
    void runSearch();
    void rearmWatcher();
    void triggerSync();

    CorePaths *m_paths = nullptr;
    GitSync *m_gitSync = nullptr;
    QFileSystemWatcher m_watcher;
    QTimer m_watchDebounce;

    QStringList m_allNotes;
    QStringList m_folders;
    QString m_folderFilter;
    QString m_currentNotePath;
    QString m_currentNoteContent;
    int m_currentHighlightLine = 0;

    QVariantList m_tags;
    QString m_selectedTag;
    QHash<QString, QStringList> m_notesByTag;

    QString m_searchQuery;
    QVariantList m_searchResults;

    QVariantList m_quickNotes;
    QString m_quickSearchQuery;
};
