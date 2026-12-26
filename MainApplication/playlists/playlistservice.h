#ifndef PLAYLISTSERVICE_H
#define PLAYLISTSERVICE_H

#include <QObject>
#include <QFutureWatcher>
#include <QPointer>
#include <QStringList>

#include <memory>
#include <vector>

#include "directorytreewatcher.h"
#include "playlistmodel.h"
#include "playlistrepository.h"
#include "playlistduration.h"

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
    ~PlaylistService() override;
    void setActivePlaylist(PlaylistModel *model);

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
    void scheduleDuration(bool invalidateCache = false);
    void startDuration();
    void finishDuration();
    void cancelDuration();

    // Workspace data and owned models.
    QString m_workspacePath;
    PlaylistRepository m_repository;
    std::vector<std::unique_ptr<PlaylistModel>> m_playlists;

    // Only one worker runs at a time; superseded requests are coalesced.
    QPointer<PlaylistModel> m_activePlaylist;
    QMetaObject::Connection m_durationInputsConnection;
    PlaylistDuration::Cache m_durationCache;
    QFutureWatcher<PlaylistDuration::Result> m_durationWatcher;
    std::shared_ptr<std::atomic_bool> m_durationCancelled;
    bool m_durationPending { false };
    bool m_durationRunning { false };
    quint64 m_cacheGeneration { 0 };
    quint64 m_workerCacheGeneration { 0 };

    // Filesystem change monitoring.
    DirectoryTreeWatcher m_mediaTreeWatcher { this };
    DirectoryTreeWatcher m_playlistTreeWatcher { this };
};

#endif // PLAYLISTSERVICE_H
