#ifndef PLAYLISTSERVICE_H
#define PLAYLISTSERVICE_H

#include <QFileSystemWatcher>
#include <QObject>
#include <QStringList>
#include <QTimer>

#include <memory>
#include <vector>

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

    bool prepareWorkspacePath(const QString &workspacePath, PreparedWorkspace *prepared,
                              QString *errorString = nullptr) const;
    QStringList commitWorkspace(PreparedWorkspace &&prepared);
    bool setWorkspacePath(const QString &workspacePath, QString *errorString = nullptr);
    QString workspacePath() const;

    QList<PlaylistModel *> playlists() const;
    QStringList playlistPaths() const;
    PlaylistModel *playlistAt(int index) const;
    int indexOfPath(const QString &relativePath) const;

    bool createPlaylist(const QString &relativePath, QString *errorString = nullptr);
    bool removePlaylist(const QString &relativePath, QString *errorString = nullptr);
    QStringList checkPlaylist(const QString &relativePath) const;
    void refreshMediaValidity();
    void reload();

signals:
    void playlistsChanged();
    void errorOccurred(const QString &errorString);
    void loadIssuesFound(const QStringList &issues);

private:
    void clearModels();
    void refreshMediaWatches();
    void refreshPlaylistWatches();
    void refreshPlaylists();

    QString m_workspacePath;
    PlaylistRepository m_repository;
    std::vector<std::unique_ptr<PlaylistModel>> m_playlists;
    QFileSystemWatcher m_mediaWatcher { this };
    QTimer m_mediaRefreshTimer { this };
    QTimer m_mediaFallbackTimer { this };
    QFileSystemWatcher m_playlistWatcher { this };
    QTimer m_playlistRefreshTimer { this };
    QTimer m_playlistFallbackTimer { this };
};

#endif // PLAYLISTSERVICE_H
