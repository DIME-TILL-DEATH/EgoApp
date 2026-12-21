#ifndef PLAYLISTSERVICE_H
#define PLAYLISTSERVICE_H

#include <QObject>
#include <QStringList>

#include <memory>
#include <vector>

#include "directorytreewatcher.h"
#include "playlistmodel.h"
#include "playlistrepository.h"

// Coordinates playlist discovery, lifecycle, and model construction.
// It deliberately contains no QML-facing API.
class PlaylistService : public QObject
{
    Q_OBJECT

public:
    struct PreparedWorkspace
    {
        QString workspacePath;
        QList<PlaylistData> playlists;
        bool isValid { false };
    };

    explicit PlaylistService(QObject *parent = nullptr);

    // Transactional workspace preparation and activation.
    bool prepareWorkspacePath(const QString &workspacePath, PreparedWorkspace *prepared,
                              QString *errorString = nullptr) const;
    QStringList commitWorkspace(PreparedWorkspace &&prepared);
    bool setWorkspacePath(const QString &workspacePath, QString *errorString = nullptr);
    QString workspacePath() const;

    // Playlist lookup and lifecycle operations.
    QList<PlaylistModel *> playlists() const;
    QStringList playlistPaths() const;
    PlaylistModel *playlistAt(int index) const;
    int indexOfPath(const QString &relativePath) const;
    bool createPlaylist(const QString &relativePath, QString *errorString = nullptr);
    bool removePlaylist(const QString &relativePath, QString *errorString = nullptr);

    // Validation and refresh.
    QStringList checkPlaylist(const QString &relativePath);
    void refreshMediaValidity();
    void reload();

signals:
    void playlistsChanged();
    void playlistIssuesChanged(const QString &relativePath);
    void errorOccurred(const QString &errorString);
    void loadIssuesFound(const QStringList &issues);

private:
    void clearModels();
    void configureDirectoryWatchers();
    void refreshPlaylists();

    // Workspace data and owned models.
    QString m_workspacePath;
    PlaylistRepository m_repository;
    std::vector<std::unique_ptr<PlaylistModel>> m_playlists;

    // Filesystem change monitoring.
    DirectoryTreeWatcher m_mediaTreeWatcher { this };
    DirectoryTreeWatcher m_playlistTreeWatcher { this };
};

#endif // PLAYLISTSERVICE_H
