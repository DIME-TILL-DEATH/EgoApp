#include "playlistservice.h"
#include "mediapath.h"

#include <QCoreApplication>
#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSet>
#include <utility>

namespace
{
QStringList checkPlaylistData(const QString &workspacePath, const PlaylistData &playlist, bool *hasIssues = nullptr)
{
    const QRegularExpression englishRegex(QStringLiteral("^[a-zA-Z0-9\\\\:/._\\-\\s()&]+$"));
    QStringList result;
    QStringList errors;
    result.append(playlist.relativePath + QStringLiteral(":"));

    for (const QString &loadError : playlist.loadErrors)
        errors.append(QStringLiteral("\t") + QCoreApplication::translate("UiCore", "Cannot load .ego record: ")
                      + loadError);

    for (const Song &song : playlist.songs)
    {
        // Report the actual numbered .ego record, not its current display row.
        const QString songNumber = QString::number(song.fileNum);

        if (song.t1Path.isEmpty() && song.t2Path.isEmpty())
        {
            errors.append(QStringLiteral("\t")
                          + QCoreApplication::translate("UiCore", "Song %1 has no linked tracks").arg(songNumber));
        }

        const auto appendTrackError = [&](const QString &message) { errors.append(QStringLiteral("\t") + message); };
        const auto validateTrack = [&](const QString &storedPath, const QString &trackLabel)
        {
            if (storedPath.isEmpty())
                return;

            QString resolvedPath;
            if (!MediaPath::resolveWorkspacePath(workspacePath, storedPath, &resolvedPath))
            {
                appendTrackError(QCoreApplication::translate("UiCore", "Song %1 (%2) has an invalid workspace path: %3")
                                         .arg(songNumber)
                                         .arg(trackLabel)
                                         .arg(storedPath));
            }
            else
            {
                const QFileInfo trackInfo(resolvedPath);
                if (!trackInfo.exists() || !trackInfo.isFile())
                {
                    appendTrackError(QCoreApplication::translate("UiCore", "Song %1 (%2) not found: %3")
                                             .arg(songNumber, trackLabel, storedPath));
                }
            }

            if (!englishRegex.match(storedPath).hasMatch())
            {
                appendTrackError(QCoreApplication::translate("UiCore", "Song %1 (%2) contains non-Latin characters.")
                                         .arg(songNumber, trackLabel));
            }
        };

        validateTrack(song.t1Path, QCoreApplication::translate("UiCore", "track 1"));
        validateTrack(song.t2Path, QCoreApplication::translate("UiCore", "track 2"));
    }

    if (hasIssues)
        *hasIssues = !errors.isEmpty();

    if (errors.isEmpty())
        result.append(QStringLiteral("\t") + QCoreApplication::translate("UiCore", "Playlist is OK"));
    else
        result.append(errors);

    result.append(QString());
    return result;
}

}

PlaylistService::PlaylistService(QObject *parent)
    : QObject { parent }
{
    m_mediaRefreshTimer.setSingleShot(true);
    m_mediaRefreshTimer.setInterval(100);
    m_mediaFallbackTimer.setSingleShot(true);
    m_mediaFallbackTimer.setInterval(2000);

    m_playlistRefreshTimer.setSingleShot(true);
    m_playlistRefreshTimer.setInterval(100);
    m_playlistFallbackTimer.setSingleShot(true);
    m_playlistFallbackTimer.setInterval(2000);

    connect(&m_mediaWatcher, &QFileSystemWatcher::directoryChanged, this,
            [this](const QString &) { m_mediaRefreshTimer.start(); });
    connect(&m_mediaRefreshTimer, &QTimer::timeout, this,
            [this]
            {
                refreshMediaValidity();
                refreshMediaWatches();
            });
    connect(&m_mediaFallbackTimer, &QTimer::timeout, this,
            [this]
            {
                refreshMediaValidity();
                refreshMediaWatches();
            });

    connect(&m_playlistWatcher, &QFileSystemWatcher::directoryChanged, this,
            [this](const QString &) { m_playlistRefreshTimer.start(); });
    connect(&m_playlistRefreshTimer, &QTimer::timeout, this,
            [this]
            {
                refreshPlaylists();
                refreshPlaylistWatches();
            });
    connect(&m_playlistFallbackTimer, &QTimer::timeout, this,
            [this]
            {
                refreshPlaylists();
                refreshPlaylistWatches();
            });
}

bool PlaylistService::prepareWorkspacePath(const QString &workspacePath, PreparedWorkspace *prepared,
                                           QString *errorString) const
{
    if (errorString)
        errorString->clear();
    if (!prepared)
    {
        if (errorString)
            *errorString = QStringLiteral("No workspace snapshot target was provided");
        return false;
    }

    PreparedWorkspace candidate;
    candidate.workspacePath = workspacePath.isEmpty() ? QString() : QDir(workspacePath).absolutePath();

    if (!candidate.workspacePath.isEmpty())
    {
        QString repositoryError;
        candidate.playlists = m_repository.load(candidate.workspacePath, &repositoryError);
        if (!repositoryError.isEmpty())
        {
            if (errorString)
                *errorString = repositoryError;
            return false;
        }
    }

    candidate.isValid = true;
    *prepared = std::move(candidate);
    return true;
}

QStringList PlaylistService::commitWorkspace(PreparedWorkspace &&prepared)
{
    if (!prepared.isValid)
        return {};

    std::vector<std::unique_ptr<PlaylistModel>> newPlaylists;
    QStringList loadIssues;
    newPlaylists.reserve(static_cast<std::size_t>(prepared.playlists.size()));

    for (const PlaylistData &playlist : prepared.playlists)
    {
        bool hasIssues = false;
        const QStringList diagnostics = checkPlaylistData(prepared.workspacePath, playlist, &hasIssues);
        if (hasIssues)
            loadIssues.append(diagnostics);

        auto model = std::make_unique<PlaylistModel>(playlist.songs);
        model->setPlaylistName(playlist.name);
        model->setPlaylistPath(playlist.relativePath);
        model->setWorkspacePath(prepared.workspacePath);
        model->setCorrupted(!playlist.loadErrors.isEmpty());
        model->setHasIssues(hasIssues);
        model->setDir(QDir(playlist.directoryPath));

        connect(model.get(), &PlaylistModel::errorOccurred, this, &PlaylistService::errorOccurred);
        newPlaylists.push_back(std::move(model));
    }

    m_mediaRefreshTimer.stop();
    m_mediaFallbackTimer.stop();
    m_playlistRefreshTimer.stop();
    m_playlistFallbackTimer.stop();
    const QStringList watchedPlaylistDirectories = m_playlistWatcher.directories();
    if (!watchedPlaylistDirectories.isEmpty())
        m_playlistWatcher.removePaths(watchedPlaylistDirectories);
    const QStringList watchedDirectories = m_mediaWatcher.directories();
    if (!watchedDirectories.isEmpty())
        m_mediaWatcher.removePaths(watchedDirectories);

    clearModels();
    m_workspacePath = prepared.workspacePath;
    m_playlists = std::move(newPlaylists);
    refreshMediaWatches();
    refreshPlaylistWatches();
    return loadIssues;
}

bool PlaylistService::setWorkspacePath(const QString &workspacePath, QString *errorString)
{
    PreparedWorkspace prepared;
    if (!prepareWorkspacePath(workspacePath, &prepared, errorString))
        return false;

    const QStringList loadIssues = commitWorkspace(std::move(prepared));
    if (!loadIssues.isEmpty())
        emit loadIssuesFound(loadIssues);
    return true;
}

QString PlaylistService::workspacePath() const
{
    return m_workspacePath;
}

QList<PlaylistModel *> PlaylistService::playlists() const
{
    QList<PlaylistModel *> result;
    result.reserve(static_cast<qsizetype>(m_playlists.size()));
    for (const auto &playlist : m_playlists)
        result.append(playlist.get());
    return result;
}

QStringList PlaylistService::playlistPaths() const
{
    QStringList paths;
    paths.reserve(static_cast<qsizetype>(m_playlists.size()));

    for (const auto &playlist : m_playlists)
        paths.append(playlist->playlistPath());

    return paths;
}

PlaylistModel *PlaylistService::playlistAt(int index) const
{
    if (index < 0 || static_cast<std::size_t>(index) >= m_playlists.size())
        return nullptr;

    return m_playlists.at(static_cast<std::size_t>(index)).get();
}

int PlaylistService::indexOfPath(const QString &relativePath) const
{
    for (std::size_t i = 0; i < m_playlists.size(); ++i)
    {
        if (m_playlists.at(i)->playlistPath() == relativePath)
            return static_cast<int>(i);
    }

    return -1;
}

bool PlaylistService::createPlaylist(const QString &relativePath, QString *errorString)
{
    if (m_workspacePath.isEmpty())
    {
        if (errorString)
            *errorString = QCoreApplication::translate("UiCore", "Can't create playlist");
        return false;
    }

    if (!m_repository.create(m_workspacePath, relativePath))
    {
        const QString targetPath = QDir(m_workspacePath).filePath(QStringLiteral("PLAYLIST/") + relativePath);

        if (errorString)
        {
            *errorString = QFileInfo::exists(targetPath)
                    ? QCoreApplication::translate("UiCore", "Playlist already exist")
                    : QCoreApplication::translate("UiCore", "Can't create playlist");
        }
        return false;
    }

    // App-owned creation is a full reload, matching the established model-lifetime
    // contract. Only filesystem discovery appends models without replacing existing ones.
    reload();
    return true;
}

bool PlaylistService::removePlaylist(const QString &relativePath, QString *errorString)
{
    if (m_workspacePath.isEmpty())
    {
        if (errorString)
            *errorString = QCoreApplication::translate("UiCore", "Refusing to delete a folder outside of PLAYLIST");
        return false;
    }

    if (!m_repository.remove(m_workspacePath, relativePath))
    {
        if (errorString)
            *errorString = QCoreApplication::translate("UiCore", "Refusing to delete a folder outside of PLAYLIST");
        return false;
    }

    reload();
    return true;
}

QStringList PlaylistService::checkPlaylist(const QString &relativePath) const
{
    PlaylistData playlist;
    if (m_workspacePath.isEmpty() || !m_repository.loadPlaylist(m_workspacePath, relativePath, &playlist))
        return { QCoreApplication::translate("UiCore", "Playlist not found: %1").arg(relativePath) };

    return checkPlaylistData(m_workspacePath, playlist);
}

void PlaylistService::refreshMediaValidity()
{
    for (const auto &playlist : m_playlists)
        playlist->refreshMediaValidity();
}

void PlaylistService::refreshMediaWatches()
{
    QStringList desiredDirectories;
    if (!m_workspacePath.isEmpty())
    {
        const QFileInfo workspaceInfo(m_workspacePath);
        if (workspaceInfo.isDir())
            desiredDirectories.append(workspaceInfo.absoluteFilePath());

        const QString songsRoot = QDir(m_workspacePath).filePath(QStringLiteral("SONGS"));
        const QFileInfo songsInfo(songsRoot);
        if (songsInfo.isDir() && !songsInfo.isSymLink())
        {
            desiredDirectories.append(songsInfo.absoluteFilePath());

            QDirIterator iterator(songsRoot, QDir::Dirs | QDir::NoDotAndDotDot | QDir::NoSymLinks,
                                  QDirIterator::Subdirectories);
            while (iterator.hasNext())
            {
                iterator.next();
                const QFileInfo directoryInfo = iterator.fileInfo();
                if (directoryInfo.isDir() && !directoryInfo.isSymLink())
                    desiredDirectories.append(directoryInfo.absoluteFilePath());
            }
        }
    }
    desiredDirectories.removeDuplicates();

    const QStringList currentlyWatched = m_mediaWatcher.directories();
    for (const QString &directory : currentlyWatched)
    {
        if (!desiredDirectories.contains(directory))
            m_mediaWatcher.removePath(directory);
    }

    const QStringList watchedAfterRemoval = m_mediaWatcher.directories();
    QStringList missingDirectories;
    for (const QString &directory : desiredDirectories)
    {
        if (!watchedAfterRemoval.contains(directory))
            missingDirectories.append(directory);
    }

    const QStringList failedDirectories = m_mediaWatcher.addPaths(missingDirectories);
    if (failedDirectories.isEmpty())
        m_mediaFallbackTimer.stop();
    else
        m_mediaFallbackTimer.start();
}

void PlaylistService::reload()
{
    clearModels();

    if (m_workspacePath.isEmpty())
        return;

    QString repositoryError;
    const QList<PlaylistData> playlistData = m_repository.load(m_workspacePath, &repositoryError);
    m_playlists.reserve(static_cast<std::size_t>(playlistData.size()));
    QStringList loadIssues;

    if (!repositoryError.isEmpty())
        loadIssues.append(
                QCoreApplication::translate("PlaylistService", "Unable to load playlists: %1").arg(repositoryError));

    for (const PlaylistData &playlist : playlistData)
    {
        bool hasIssues = false;
        const QStringList diagnostics = checkPlaylistData(m_workspacePath, playlist, &hasIssues);
        if (hasIssues)
            loadIssues.append(diagnostics);

        auto model = std::make_unique<PlaylistModel>(playlist.songs);
        model->setPlaylistName(playlist.name);
        model->setPlaylistPath(playlist.relativePath);
        model->setWorkspacePath(m_workspacePath);
        model->setCorrupted(!playlist.loadErrors.isEmpty());
        model->setHasIssues(hasIssues);
        model->setDir(QDir(playlist.directoryPath));

        connect(model.get(), &PlaylistModel::errorOccurred, this, &PlaylistService::errorOccurred);

        m_playlists.push_back(std::move(model));
    }

    if (!loadIssues.isEmpty())
        emit loadIssuesFound(loadIssues);

    refreshMediaWatches();
    refreshPlaylistWatches();
}

void PlaylistService::refreshPlaylistWatches()
{
    QStringList desiredDirectories;
    if (!m_workspacePath.isEmpty())
    {
        const QFileInfo workspaceInfo(m_workspacePath);
        if (workspaceInfo.isDir() && !workspaceInfo.isSymLink())
            desiredDirectories.append(workspaceInfo.absoluteFilePath());

        const QString playlistRoot = QDir(m_workspacePath).filePath(QStringLiteral("PLAYLIST"));
        const QFileInfo playlistInfo(playlistRoot);
        if (playlistInfo.isDir() && !playlistInfo.isSymLink())
        {
            desiredDirectories.append(playlistInfo.absoluteFilePath());
            QDirIterator iterator(playlistRoot, QDir::Dirs | QDir::NoDotAndDotDot | QDir::NoSymLinks,
                                  QDirIterator::Subdirectories);
            while (iterator.hasNext())
            {
                iterator.next();
                const QFileInfo directoryInfo = iterator.fileInfo();
                if (directoryInfo.isDir() && !directoryInfo.isSymLink())
                    desiredDirectories.append(directoryInfo.absoluteFilePath());
            }
        }
    }
    desiredDirectories.removeDuplicates();

    const QStringList currentlyWatched = m_playlistWatcher.directories();
    for (const QString &directory : currentlyWatched)
    {
        if (!desiredDirectories.contains(directory))
            m_playlistWatcher.removePath(directory);
    }

    const QStringList watchedAfterRemoval = m_playlistWatcher.directories();
    QStringList missingDirectories;
    for (const QString &directory : desiredDirectories)
    {
        if (!watchedAfterRemoval.contains(directory))
            missingDirectories.append(directory);
    }

    const QStringList failedDirectories = m_playlistWatcher.addPaths(missingDirectories);
    if (failedDirectories.isEmpty())
        m_playlistFallbackTimer.stop();
    else
        m_playlistFallbackTimer.start();
}

void PlaylistService::refreshPlaylists()
{
    if (m_workspacePath.isEmpty())
        return;

    QString repositoryError;
    const QList<PlaylistData> discovered = m_repository.load(m_workspacePath, &repositoryError);
    if (!repositoryError.isEmpty())
    {
        emit errorOccurred(
                QCoreApplication::translate("PlaylistService", "Unable to refresh playlists: %1").arg(repositoryError));
        return;
    }

    QSet<QString> discoveredPaths;
    for (const PlaylistData &playlist : discovered)
        discoveredPaths.insert(playlist.relativePath);

    // Reconcile removals as well as additions. A filesystem rename is reported
    // as a directory change on the parent, so the old identifier must be
    // removed before the newly named directory is appended.
    bool changed = false;
    for (auto it = m_playlists.begin(); it != m_playlists.end();)
    {
        if (!discoveredPaths.contains((*it)->playlistPath()))
        {
            it = m_playlists.erase(it);
            changed = true;
        }
        else
        {
            ++it;
        }
    }

    QSet<QString> knownPaths;
    for (const auto &playlist : m_playlists)
        knownPaths.insert(playlist->playlistPath());

    QStringList loadIssues;
    for (const PlaylistData &playlist : discovered)
    {
        if (knownPaths.contains(playlist.relativePath))
            continue;

        bool hasIssues = false;
        const QStringList diagnostics = checkPlaylistData(m_workspacePath, playlist, &hasIssues);
        if (hasIssues)
            loadIssues.append(diagnostics);

        auto model = std::make_unique<PlaylistModel>(playlist.songs);
        model->setPlaylistName(playlist.name);
        model->setPlaylistPath(playlist.relativePath);
        model->setWorkspacePath(m_workspacePath);
        model->setCorrupted(!playlist.loadErrors.isEmpty());
        model->setHasIssues(hasIssues);
        model->setDir(QDir(playlist.directoryPath));
        connect(model.get(), &PlaylistModel::errorOccurred, this, &PlaylistService::errorOccurred);
        m_playlists.push_back(std::move(model));
        knownPaths.insert(playlist.relativePath);
        changed = true;
    }

    if (!loadIssues.isEmpty())
        emit loadIssuesFound(loadIssues);
    if (changed)
        emit playlistsChanged();
}

void PlaylistService::clearModels()
{
    m_playlists.clear();
}
