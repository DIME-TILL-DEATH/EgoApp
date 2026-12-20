#ifndef LIBRARYMANAGER_H
#define LIBRARYMANAGER_H

#include <QObject>
#include <QQmlEngine>
#include <QVariantMap>

#include "librarycontentmodel.h"
#include "songlibrary.h"

class LibraryManager : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(LibraryContentModel *contentModel READ contentModel CONSTANT)
    Q_PROPERTY(LibraryContentProxyModel *proxyModel READ proxyModel CONSTANT)
    Q_PROPERTY(QString workspacePath READ workspacePath NOTIFY workspacePathChanged)

public:
    enum ContentRole
    {
        NameRole = LibraryContentModel::NameRole,
        RelativePathRole = LibraryContentModel::RelativePathRole,
        IsDirectoryRole = LibraryContentModel::IsDirectoryRole
    };
    Q_ENUM(ContentRole)

    explicit LibraryManager(QObject *parent = nullptr);

    // Models and workspace lifecycle.
    LibraryContentModel *contentModel() { return &m_contentModel; }
    LibraryContentProxyModel *proxyModel() { return &m_proxyModel; }
    QString workspacePath() const;
    void setWorkspacePath(const QString &workspacePath);
    Q_INVOKABLE bool refresh();

    // Library entry management.
    Q_INVOKABLE bool createFolder(const QString &parentDirectory, const QString &name);
    Q_INVOKABLE bool renameEntry(const QString &relativePath, const QString &newName);
    Q_INVOKABLE bool deleteEntry(const QString &relativePath);
    Q_INVOKABLE QVariantMap deleteEntries(const QStringList &relativePaths);

    // Playlist/library transfer and playback.
    Q_INVOKABLE bool copyPlaylistSongToLibrary(const QString &playlistPath, quint16 sourceFileNum,
                                               const QString &libraryDirectory, const QString &destinationFileName,
                                               bool replaceExisting = false);
    Q_INVOKABLE QVariantMap copySongsToPlaylist(const QStringList &sourceRelativePaths, const QString &playlistPath,
                                                int insertionPosition);
    Q_INVOKABLE QString suggestedFileName(const QString &playlistPath, quint16 sourceFileNum) const;
    Q_INVOKABLE bool songExists(const QString &libraryDirectory, const QString &fileName) const;
    Q_INVOKABLE QVariantMap playbackInfo(const QString &relativePath);

signals:
    void workspacePathChanged();
    void errorOccurred(const QString &errorString);
    void playlistModified(const QString &playlistPath);

private:
    LibraryContentModel m_contentModel;
    LibraryContentProxyModel m_proxyModel;
    SongLibrary m_library;
    QString m_workspacePath;

    bool refreshAfterMutation();
    void reportError(const QString &errorString);
};

#endif // LIBRARYMANAGER_H
