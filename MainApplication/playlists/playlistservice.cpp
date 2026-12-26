#include "playlistservice.h"
#include "mediapath.h"

#include <QCoreApplication>
#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QSet>
#include <utility>
#include <QtConcurrentRun>

namespace
{
QStringList checkPlaylistData(const QString &workspacePath, const PlaylistData &playlist, bool *hasIssues = nullptr)
{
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
    connect(&m_durationWatcher, &QFutureWatcher<PlaylistDuration::Result>::finished, this,
            &PlaylistService::finishDuration);
    configureDirectoryWatchers();
}

PlaylistService::~PlaylistService()
{
    cancelDuration();
}

void PlaylistService::configureDirectoryWatchers()
{
    m_mediaTreeWatcher.setRootPath(m_workspacePath, QStringLiteral("SONGS"), [this] { refreshMediaValidity(); });
    m_playlistTreeWatcher.setRootPath(m_workspacePath, QStringLiteral("PLAYLIST"), [this] { refreshPlaylists(); });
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

    m_mediaTreeWatcher.clear();
    m_playlistTreeWatcher.clear();
    clearModels();
    m_durationCache.clear();
    ++m_cacheGeneration;
    m_workspacePath = prepared.workspacePath;
    m_playlists = std::move(newPlaylists);
    configureDirectoryWatchers();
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
                    ? QCoreApplication::translate("UiCore", "Playlist already exists")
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

QStringList PlaylistService::checkPlaylist(const QString &relativePath)
{
    PlaylistData playlist;
    if (m_workspacePath.isEmpty() || !m_repository.loadPlaylist(m_workspacePath, relativePath, &playlist))
        return { QCoreApplication::translate("UiCore", "Playlist not found: %1").arg(relativePath) };

    bool hasIssues = false;
    const QStringList diagnostics = checkPlaylistData(m_workspacePath, playlist, &hasIssues);

    const int playlistIndex = indexOfPath(relativePath);
    PlaylistModel *const model = playlistAt(playlistIndex);
    if (model && model->hasIssues() != hasIssues)
    {
        model->setHasIssues(hasIssues);
        emit playlistIssuesChanged(relativePath);
    }

    if (model && model == m_activePlaylist)
        scheduleDuration(true);
    return diagnostics;
}

void PlaylistService::refreshMediaValidity()
{
    for (const auto &playlist : m_playlists)
        playlist->refreshMediaValidity();
    scheduleDuration(true);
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

    configureDirectoryWatchers();
}

void PlaylistService::refreshPlaylists()
{
    if (m_workspacePath.isEmpty())
        return;

    QString repositoryError;
    const QStringList discovered = m_repository.listPlaylistDirectories(m_workspacePath, &repositoryError);
    if (!repositoryError.isEmpty())
    {
        emit errorOccurred(
                QCoreApplication::translate("PlaylistService", "Unable to refresh playlists: %1").arg(repositoryError));
        return;
    }

    const QSet<QString> discoveredPaths(discovered.cbegin(), discovered.cend());

    // Reconcile removals as well as additions. A filesystem rename is reported
    // as a directory change on the parent, so the old identifier must be
    // removed before the newly named directory is appended.
    bool changed = false;
    for (auto it = m_playlists.begin(); it != m_playlists.end();)
    {
        if (!discoveredPaths.contains((*it)->playlistPath()))
        {
            if (it->get() == m_activePlaylist)
                setActivePlaylist(nullptr);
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
    for (const QString &relativePath : discovered)
    {
        if (knownPaths.contains(relativePath))
            continue;

        PlaylistData playlist;
        if (!m_repository.loadPlaylist(m_workspacePath, relativePath, &playlist))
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
    setActivePlaylist(nullptr);
    m_playlists.clear();
}

void PlaylistService::setActivePlaylist(PlaylistModel *model)
{
    if (m_activePlaylist == model)
        return;
    cancelDuration();
    disconnect(m_durationInputsConnection);
    if (m_activePlaylist && m_activePlaylist->durationState() == PlaylistModel::DurationCalculating)
        m_activePlaylist->setDuration(PlaylistModel::DurationUnavailable);

    m_activePlaylist = model;
    if (model)
    {
        m_durationInputsConnection = connect(model, &PlaylistModel::durationInputsChanged, this,
                                             [this] { scheduleDuration(); });
        scheduleDuration();
    }
}

void PlaylistService::cancelDuration()
{
    m_durationPending = false;
    if (m_durationCancelled)
        m_durationCancelled->store(true);
}

void PlaylistService::scheduleDuration(bool invalidateCache)
{
    if (invalidateCache)
    {
        m_durationCache.clear();
        ++m_cacheGeneration;
    }
    cancelDuration();
    if (!m_activePlaylist)
        return;
    if (m_activePlaylist->isCorrupted())
    {
        m_activePlaylist->setDuration(PlaylistModel::DurationUnavailable);
        return;
    }
    if (m_activePlaylist->m_songList.isEmpty())
    {
        m_activePlaylist->setDuration(PlaylistModel::DurationReady);
        return;
    }

    m_activePlaylist->setDuration(PlaylistModel::DurationCalculating);
    m_durationPending = true;
    if (!m_durationRunning)
        startDuration();
}

void PlaylistService::startDuration()
{
    if (!m_durationPending || !m_activePlaylist)
        return;

    m_durationPending = false;
    m_durationRunning = true;
    m_workerCacheGeneration = m_cacheGeneration;
    m_durationCancelled = std::make_shared<std::atomic_bool>(false);
    const auto cancelled = m_durationCancelled;
    const auto workspace = m_workspacePath;
    const auto songs = m_activePlaylist->m_songList;
    const auto cache = m_durationCache;
    m_durationWatcher.setFuture(QtConcurrent::run([workspace, songs, cache, cancelled]
                                                { return PlaylistDuration::calculate(workspace, songs, cache, *cancelled); }));
}

void PlaylistService::finishDuration()
{
    auto result = m_durationWatcher.result();
    const bool cancelled = m_durationCancelled->load();
    if (m_workerCacheGeneration == m_cacheGeneration)
        m_durationCache = std::move(result.cache);
    m_durationCancelled.reset();
    m_durationRunning = false;

    if (!cancelled && m_activePlaylist)
    {
        if (result.durationMs)
            m_activePlaylist->setDuration(PlaylistModel::DurationReady, *result.durationMs);
        else
            m_activePlaylist->setDuration(PlaylistModel::DurationUnavailable);
    }
    if (m_durationPending)
        startDuration();
}
