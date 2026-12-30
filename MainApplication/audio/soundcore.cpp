#include "soundcore.h"

#include "sdcontentmodel.h"
#include "playlists/playlistmodel.h"

#include <QFileInfo>
#include <QDir>
#include <cmath>
#include <utility>

namespace
{
float normalizedMonitorGain(float value)
{
    return std::isfinite(value) ? qBound(0.0f, value, 1.0f) : 0.0f;
}

TrackMixSettings readTrackMixSettings(const QSettings &settings, const QString &prefix)
{
    TrackMixSettings result;
    result.mode = settings.value(prefix + QStringLiteral("DualMono"), false).toBool() ? TrackMixMode::DualMono
                                                                                     : TrackMixMode::Stereo;
    result.leftVolume = normalizedMonitorGain(settings.value(prefix + QStringLiteral("MonoLeftVolume"), 1.0).toFloat());
    result.rightVolume = normalizedMonitorGain(settings.value(prefix + QStringLiteral("MonoRightVolume"), 1.0).toFloat());
    result.leftMuted = settings.value(prefix + QStringLiteral("MonoLeftMuted"), false).toBool();
    result.rightMuted = settings.value(prefix + QStringLiteral("MonoRightMuted"), false).toBool();
    return result;
}

struct PlaylistPlaybackRequest
{
    const PlaylistModel *model { nullptr };
    QString track1StoredPath;
    QString track2StoredPath;
    QString track1Path;
    QString track2Path;
    QString track1Name;
    QString track2Name;
};

bool resolvePlaylistPlaybackRequest(const QModelIndex &contentIndex, PlaylistPlaybackRequest *request,
                                    QString *errorString)
{
    const auto *model = qobject_cast<const PlaylistModel *>(contentIndex.model());
    if (!model || !contentIndex.isValid() || contentIndex.row() < 0
        || contentIndex.row() >= model->rowCount(QModelIndex()))
    {
        *errorString = QObject::tr("Can't play the selected playlist track.");
        return false;
    }

    if (model->isCorrupted())
    {
        *errorString =
                QObject::tr("Playback is disabled because the playlist contains invalid or unreadable .ego files.");
        return false;
    }

    PlaylistPlaybackRequest resolved;
    resolved.model = model;
    resolved.track1StoredPath = model->data(contentIndex, PlaylistModel::T1PathRole).toString();
    resolved.track2StoredPath = model->data(contentIndex, PlaylistModel::T2PathRole).toString();

    const bool hasTrack1 = !resolved.track1StoredPath.isEmpty();
    const bool hasTrack2 = !resolved.track2StoredPath.isEmpty();
    if (!hasTrack1 && !hasTrack2)
    {
        *errorString = QObject::tr("The selected song has no linked audio tracks.");
        return false;
    }

    if (hasTrack1)
    {
        if (!model->resolveMediaPath(resolved.track1StoredPath, &resolved.track1Path))
        {
            *errorString = QObject::tr("Track 1 has an invalid workspace path.");
            return false;
        }
        const QFileInfo trackInfo(resolved.track1Path);
        if (!trackInfo.exists() || !trackInfo.isFile())
        {
            *errorString = QObject::tr("Track 1 not found.");
            return false;
        }
    }

    if (hasTrack2)
    {
        if (!model->resolveMediaPath(resolved.track2StoredPath, &resolved.track2Path))
        {
            *errorString = QObject::tr("Track 2 has an invalid workspace path.");
            return false;
        }
        const QFileInfo trackInfo(resolved.track2Path);
        if (!trackInfo.exists() || !trackInfo.isFile())
        {
            *errorString = QObject::tr("Track 2 not found.");
            return false;
        }
    }

    resolved.track1Name = model->data(contentIndex, PlaylistModel::T1NameRole).toString();
    resolved.track2Name = model->data(contentIndex, PlaylistModel::T2NameRole).toString();
    *request = resolved;
    return true;
}
} // namespace

SoundCore::SoundCore(QObject *parent)
    : SoundCore(std::unique_ptr<AudioOutput> {}, parent)
{
}

SoundCore::SoundCore(std::unique_ptr<AudioOutput> audioOutput, QObject *parent)
    : QObject { parent }
    , m_soundPlayer(std::move(audioOutput))
{
    m_track1Volume = m_settings.value("track1Volume", 1.0).toFloat();
    m_track2Volume = m_settings.value("track2Volume", 1.0).toFloat();
    m_sdTrackVolume = m_settings.value("sdTrackVolume", 1.0).toFloat();
    m_libraryTrack1Volume = m_settings.value("libraryTrack1Volume", 1.0).toFloat();
    m_libraryTrack2Volume = m_settings.value("libraryTrack2Volume", 1.0).toFloat();

    m_track1LEnabled = m_settings.value("track1LEnabled", true).toBool();
    m_track1REnabled = m_settings.value("track1REnabled", true).toBool();
    m_track2LEnabled = m_settings.value("track2LEnabled", true).toBool();
    m_track2REnabled = m_settings.value("track2REnabled", true).toBool();
    m_sdTrackLEnabled = m_settings.value("sdTrackLEnabled", true).toBool();
    m_sdTrackREnabled = m_settings.value("sdTrackREnabled", true).toBool();
    m_libraryTrack1LEnabled = m_settings.value("libraryTrack1LEnabled", true).toBool();
    m_libraryTrack1REnabled = m_settings.value("libraryTrack1REnabled", true).toBool();
    m_libraryTrack2LEnabled = m_settings.value("libraryTrack2LEnabled", true).toBool();
    m_libraryTrack2REnabled = m_settings.value("libraryTrack2REnabled", true).toBool();

    m_track1Muted = m_settings.value("track1Muted", false).toBool();
    m_track2Muted = m_settings.value("track2Muted", false).toBool();
    m_sdTrackMuted = m_settings.value("sdTrackMuted", false).toBool();
    m_libraryTrack1Muted = m_settings.value("libraryTrack1Muted", false).toBool();
    m_libraryTrack2Muted = m_settings.value("libraryTrack2Muted", false).toBool();

    m_egoTrack1MixSettings = readTrackMixSettings(m_settings, QStringLiteral("track1"));
    m_egoTrack2MixSettings = readTrackMixSettings(m_settings, QStringLiteral("track2"));
    m_libraryTrack1MixSettings = readTrackMixSettings(m_settings, QStringLiteral("libraryTrack1"));
    m_libraryTrack2MixSettings = readTrackMixSettings(m_settings, QStringLiteral("libraryTrack2"));
    applyTrackMixSettings(SoundPlayer::PlayEgo);
    applyTrackMixSettings(SoundPlayer::PlayLibrary);

    m_soundPlayer.setTracksVolume(SoundPlayer::PlayEgo, m_track1Volume, m_track2Volume);
    m_soundPlayer.setTracksEn(SoundPlayer::PlayEgo, m_track1LEnabled, m_track1REnabled, m_track2LEnabled,
                              m_track2REnabled);
    m_soundPlayer.setTracksVolume(SoundPlayer::PlaySd, m_sdTrackVolume);
    m_soundPlayer.setTracksEn(SoundPlayer::PlaySd, m_sdTrackLEnabled, m_sdTrackREnabled);
    m_soundPlayer.setTracksVolume(SoundPlayer::PlayLibrary, m_libraryTrack1Volume, m_libraryTrack2Volume);
    m_soundPlayer.setTracksEn(SoundPlayer::PlayLibrary, m_libraryTrack1LEnabled, m_libraryTrack1REnabled,
                              m_libraryTrack2LEnabled, m_libraryTrack2REnabled);

    m_soundPlayer.setMuted(m_track1Muted, m_track2Muted, m_sdTrackMuted);
    m_soundPlayer.setLibraryMuted(m_libraryTrack1Muted, m_libraryTrack2Muted);

    connect(&m_soundPlayer, &SoundPlayer::playbackDurationChanged, this, &SoundCore::trackDurationChanged);
    connect(&m_soundPlayer, &SoundPlayer::errorOccurred, this,
            [this](const QString &errorString)
            {
                clearPlaybackSelection();
                emit errorOccurred(errorString);
            });
    connect(&m_soundPlayer, &SoundPlayer::positionUpdated, this, &SoundCore::trackPositionChanged);
    connect(&m_soundPlayer, &SoundPlayer::playbackStateChanged, this, &SoundCore::playbackStateChanged);
    connect(&m_soundPlayer, &SoundPlayer::playingFinished, this, &SoundCore::playingFinished);
}

void SoundCore::playContent(const QModelIndex &contentIndex)
{
    const auto *proxy = qobject_cast<const SdProxyModel *>(contentIndex.model());
    if (!proxy || !contentIndex.isValid())
    {
        emit errorOccurred(QObject::tr("Can't play the selected audio track."));
        return;
    }

    const auto *model = qobject_cast<const SdContentModel *>(proxy->sourceModel());
    if (!model)
    {
        emit errorOccurred(QObject::tr("Can't play the selected audio track."));
        return;
    }

    const QModelIndex sourceIndex = proxy->mapToSource(contentIndex);
    if (!sourceIndex.isValid())
    {
        emit errorOccurred(QObject::tr("Can't play the selected audio track."));
        return;
    }

    const QString filePath = model->filePath(sourceIndex);
    const QFileInfo fileInfo(filePath);
    if (!fileInfo.isFile() || fileInfo.suffix().compare(QStringLiteral("wav"), Qt::CaseInsensitive) != 0)
        return;

    const QString absolutePath = fileInfo.absoluteFilePath();
    m_egoTrackPosition = 0;
    m_sdTrackPosition = 0;
    m_egoTrackDuration = 0;
    m_sdTrackDuration = 0;
    emit qmlTrackPositionChanged();
    emit qmlTrackDurationChanged();

    m_wavPlaying = QDir::fromNativeSeparators(QDir(model->rootPath()).relativeFilePath(absolutePath));
    if (!m_wavPlaying.startsWith(QLatin1Char('/')))
        m_wavPlaying.prepend(QLatin1Char('/'));

    m_egoSongPlaying.clear();
    m_playingEgoTrack1Path.clear();
    m_playingEgoTrack2Path.clear();
    m_playingEgoModel.clear();
    m_playingEgoIndex = QPersistentModelIndex {};
    m_playingSdModel = const_cast<SdContentModel *>(model);
    m_playingSdFilePath = absolutePath;
    emit playingStringChanged();

    // Publish the selection before starting asynchronous decoding: a decoder
    // may fail immediately, and its error handler must clear this selection.
    if (!m_soundPlayer.play(SoundPlayer::PlaySd, absolutePath))
    {
        stop();
        emit errorOccurred(QObject::tr("Unable to open the selected audio track."));
        return;
    }
}

void SoundCore::playEgo(const QModelIndex &contentIndex)
{
    PlaylistPlaybackRequest request;
    QString errorString;
    if (!resolvePlaylistPlaybackRequest(contentIndex, &request, &errorString))
    {
        emit errorOccurred(errorString);
        return;
    }

    m_egoTrackPosition = 0;
    m_sdTrackPosition = 0;
    m_egoTrackDuration = 0;
    m_sdTrackDuration = 0;
    emit qmlTrackPositionChanged();
    emit qmlTrackDurationChanged();

    m_egoSongPlaying = request.track1Name.isEmpty()
            ? request.track2Name
            : (request.track2Name.isEmpty() ? request.track1Name : request.track1Name + "|" + request.track2Name);
    m_playingEgoTrack1Path = request.track1StoredPath;
    m_playingEgoTrack2Path = request.track2StoredPath;
    m_playingEgoModel = const_cast<PlaylistModel *>(request.model);
    m_playingEgoIndex = QPersistentModelIndex(contentIndex);
    m_playingSdModel.clear();
    m_playingSdFilePath.clear();

    m_wavPlaying.clear();
    emit playingStringChanged();

    // Publish the selection before starting asynchronous decoding: a decoder
    // may fail immediately, and its error handler must clear this selection.
    if (!m_soundPlayer.play(SoundPlayer::PlayEgo, request.track1Path, request.track2Path))
    {
        stop();
        emit errorOccurred(QObject::tr("Unable to open the selected audio track."));
        return;
    }
}

void SoundCore::playLibrary(const QString &track1Path, const QString &track2Path, const QString &songName,
                            const QString &libraryIdentity)
{
    if (track1Path.isEmpty() && track2Path.isEmpty())
    {
        emit errorOccurred(QObject::tr("The selected library song has no linked audio tracks."));
        return;
    }

    const auto validTrack = [](const QString &path)
    {
        if (path.isEmpty())
            return true;
        const QFileInfo info(path);
        return info.exists() && info.isFile() && !info.isSymLink();
    };
    if (!validTrack(track1Path) || !validTrack(track2Path))
    {
        emit errorOccurred(QObject::tr("A linked audio track in the selected library song could not be found."));
        return;
    }

    m_egoTrackPosition = 0;
    m_sdTrackPosition = 0;
    m_libraryTrackPosition = 0;
    m_egoTrackDuration = 0;
    m_sdTrackDuration = 0;
    m_libraryTrackDuration = 0;
    emit qmlTrackPositionChanged();
    emit qmlTrackDurationChanged();

    m_librarySongPlaying = songName;
    m_playingLibraryIdentity = libraryIdentity;
    m_playingLibraryTrack1Path = track1Path;
    m_playingLibraryTrack2Path = track2Path;
    m_egoSongPlaying.clear();
    m_wavPlaying.clear();
    m_playingEgoTrack1Path.clear();
    m_playingEgoTrack2Path.clear();
    m_playingEgoModel.clear();
    m_playingEgoIndex = QPersistentModelIndex {};
    m_playingSdModel.clear();
    m_playingSdFilePath.clear();
    emit playingStringChanged();

    if (!m_soundPlayer.play(SoundPlayer::PlayLibrary, track1Path, track2Path))
    {
        stop();
        emit errorOccurred(QObject::tr("Unable to open the selected library song."));
    }
}

void SoundCore::playPauseLibrary(const QString &track1Path, const QString &track2Path, const QString &songName,
                                 const QString &libraryIdentity)
{
    const bool sameSelection = m_soundPlayer.state() == SoundPlayer::PlayLibrary
            && m_playingLibraryIdentity == libraryIdentity && m_playingLibraryTrack1Path == track1Path
            && m_playingLibraryTrack2Path == track2Path;
    if (sameSelection)
        m_soundPlayer.pauseResume();
    else
        playLibrary(track1Path, track2Path, songName, libraryIdentity);
}

void SoundCore::PlayPause(SoundPlayer::State mode, const QModelIndex &contentIndex)
{
    if (mode == SoundPlayer::PlayEgo)
    {
        const auto *model = qobject_cast<const PlaylistModel *>(contentIndex.model());
        if (!model || !contentIndex.isValid())
        {
            playEgo(contentIndex);
            return;
        }

        const QString track1 = model->data(contentIndex, PlaylistModel::T1PathRole).toString();
        const QString track2 = model->data(contentIndex, PlaylistModel::T2PathRole).toString();
        const bool sameSelection = m_soundPlayer.state() == mode && m_playingEgoModel == model
                && m_playingEgoIndex == QPersistentModelIndex(contentIndex) && m_playingEgoTrack1Path == track1
                && m_playingEgoTrack2Path == track2;

        if (sameSelection)
            m_soundPlayer.pauseResume();
        else
            playEgo(contentIndex);
        return;
    }

    if (mode == SoundPlayer::PlaySd)
    {
        const auto *proxy = qobject_cast<const SdProxyModel *>(contentIndex.model());
        if (!proxy || !contentIndex.isValid())
        {
            playContent(contentIndex);
            return;
        }

        const auto *model = qobject_cast<const SdContentModel *>(proxy->sourceModel());
        if (!model)
        {
            playContent(contentIndex);
            return;
        }

        const QModelIndex sourceIndex = proxy->mapToSource(contentIndex);
        if (!sourceIndex.isValid())
        {
            playContent(contentIndex);
            return;
        }

        const QFileInfo fileInfo(model->filePath(sourceIndex));
        if (!fileInfo.isFile() || fileInfo.suffix().compare(QStringLiteral("wav"), Qt::CaseInsensitive) != 0)
            return;

        const QString requestedPath = fileInfo.absoluteFilePath();
        const bool sameSelection =
                m_soundPlayer.state() == mode && m_playingSdModel == model && m_playingSdFilePath == requestedPath;

        if (sameSelection)
            m_soundPlayer.pauseResume();
        else
            playContent(contentIndex);
    }
}

void SoundCore::stop()
{
    clearPlaybackSelection();
    m_soundPlayer.stop();
}

void SoundCore::setPosition(SoundPlayer::State mode, qint64 msPosition)
{
    if (mode != m_soundPlayer.state())
        return;

    m_soundPlayer.setPlayPosition(msPosition);
}

void SoundCore::trackDurationChanged(qint64 duration)
{
    switch (m_soundPlayer.state())
    {
    case SoundPlayer::PlayEgo:
    {
        m_egoTrackDuration = duration;
        m_sdTrackDuration = 0;
        m_libraryTrackDuration = 0;
        break;
    }

    case SoundPlayer::PlaySd:
    {
        m_sdTrackDuration = duration;
        m_egoTrackDuration = 0;
        m_libraryTrackDuration = 0;
        break;
    }

    case SoundPlayer::PlayLibrary:
        m_libraryTrackDuration = duration;
        m_egoTrackDuration = 0;
        m_sdTrackDuration = 0;
        break;

    default:
        break;
    }

    emit qmlTrackDurationChanged();
}

void SoundCore::trackPositionChanged(qint64 position)
{
    switch (m_soundPlayer.state())
    {
    case SoundPlayer::PlayEgo:
    {
        m_egoTrackPosition = position;
        m_sdTrackPosition = 0;
        m_libraryTrackPosition = 0;
        break;
    }

    case SoundPlayer::PlaySd:
    {
        m_sdTrackPosition = position;
        m_egoTrackPosition = 0;
        m_libraryTrackPosition = 0;
        break;
    }

    case SoundPlayer::PlayLibrary:
        m_libraryTrackPosition = position;
        m_egoTrackPosition = 0;
        m_sdTrackPosition = 0;
        break;

    default:
        break;
    }

    emit qmlTrackPositionChanged();
}

void SoundCore::playingFinished()
{
    clearPlaybackSelection();
}

void SoundCore::clearPlaybackSelection()
{
    m_egoSongPlaying.clear();
    m_wavPlaying.clear();
    m_librarySongPlaying.clear();
    m_playingLibraryIdentity.clear();
    m_playingLibraryTrack1Path.clear();
    m_playingLibraryTrack2Path.clear();
    m_playingEgoTrack1Path.clear();
    m_playingEgoTrack2Path.clear();
    m_playingEgoModel.clear();
    m_playingEgoIndex = QPersistentModelIndex {};
    m_playingSdModel.clear();
    m_playingSdFilePath.clear();
    emit playingStringChanged();
}

//----------------------Getters/setters-------------------
bool SoundCore::playbackActive() const
{
    return m_soundPlayer.state() != SoundPlayer::Idle;
}

bool SoundCore::playbackPaused() const
{
    return m_soundPlayer.isPaused();
}

bool SoundCore::egoPlaybackActive() const
{
    return m_soundPlayer.state() == SoundPlayer::PlayEgo;
}

bool SoundCore::sdPlaybackActive() const
{
    return m_soundPlayer.state() == SoundPlayer::PlaySd;
}

bool SoundCore::libraryPlaybackActive() const
{
    return m_soundPlayer.state() == SoundPlayer::PlayLibrary;
}

void SoundCore::applyTrackMixSettings(SoundPlayer::State mode)
{
    if (mode == SoundPlayer::PlayEgo)
        m_soundPlayer.setTrackMixSettings(mode, m_egoTrack1MixSettings, m_egoTrack2MixSettings);
    else if (mode == SoundPlayer::PlayLibrary)
        m_soundPlayer.setTrackMixSettings(mode, m_libraryTrack1MixSettings, m_libraryTrack2MixSettings);
}

bool SoundCore::track1DualMono() const
{
    return m_egoTrack1MixSettings.mode == TrackMixMode::DualMono;
}

void SoundCore::setTrack1DualMono(bool value)
{
    if (track1DualMono() == value)
        return;

    m_egoTrack1MixSettings.mode = value ? TrackMixMode::DualMono : TrackMixMode::Stereo;
    m_settings.setValue("track1DualMono", value);
    applyTrackMixSettings(SoundPlayer::PlayEgo);
    emit track1MixSettingsChanged();
}

float SoundCore::track1MonoLeftVolume() const
{
    return m_egoTrack1MixSettings.leftVolume;
}

void SoundCore::setTrack1MonoLeftVolume(float value)
{
    value = normalizedMonitorGain(value);
    if (track1MonoLeftVolume() == value)
        return;

    m_egoTrack1MixSettings.leftVolume = value;
    m_settings.setValue("track1MonoLeftVolume", value);
    applyTrackMixSettings(SoundPlayer::PlayEgo);
    emit track1MixSettingsChanged();
}

float SoundCore::track1MonoRightVolume() const
{
    return m_egoTrack1MixSettings.rightVolume;
}

void SoundCore::setTrack1MonoRightVolume(float value)
{
    value = normalizedMonitorGain(value);
    if (track1MonoRightVolume() == value)
        return;

    m_egoTrack1MixSettings.rightVolume = value;
    m_settings.setValue("track1MonoRightVolume", value);
    applyTrackMixSettings(SoundPlayer::PlayEgo);
    emit track1MixSettingsChanged();
}

bool SoundCore::track1MonoLeftMuted() const
{
    return m_egoTrack1MixSettings.leftMuted;
}

void SoundCore::setTrack1MonoLeftMuted(bool value)
{
    if (track1MonoLeftMuted() == value)
        return;

    m_egoTrack1MixSettings.leftMuted = value;
    m_settings.setValue("track1MonoLeftMuted", value);
    applyTrackMixSettings(SoundPlayer::PlayEgo);
    emit track1MixSettingsChanged();
}

bool SoundCore::track1MonoRightMuted() const
{
    return m_egoTrack1MixSettings.rightMuted;
}

void SoundCore::setTrack1MonoRightMuted(bool value)
{
    if (track1MonoRightMuted() == value)
        return;

    m_egoTrack1MixSettings.rightMuted = value;
    m_settings.setValue("track1MonoRightMuted", value);
    applyTrackMixSettings(SoundPlayer::PlayEgo);
    emit track1MixSettingsChanged();
}

bool SoundCore::track2DualMono() const
{
    return m_egoTrack2MixSettings.mode == TrackMixMode::DualMono;
}

void SoundCore::setTrack2DualMono(bool value)
{
    if (track2DualMono() == value)
        return;

    m_egoTrack2MixSettings.mode = value ? TrackMixMode::DualMono : TrackMixMode::Stereo;
    m_settings.setValue("track2DualMono", value);
    applyTrackMixSettings(SoundPlayer::PlayEgo);
    emit track2MixSettingsChanged();
}

float SoundCore::track2MonoLeftVolume() const
{
    return m_egoTrack2MixSettings.leftVolume;
}

void SoundCore::setTrack2MonoLeftVolume(float value)
{
    value = normalizedMonitorGain(value);
    if (track2MonoLeftVolume() == value)
        return;

    m_egoTrack2MixSettings.leftVolume = value;
    m_settings.setValue("track2MonoLeftVolume", value);
    applyTrackMixSettings(SoundPlayer::PlayEgo);
    emit track2MixSettingsChanged();
}

float SoundCore::track2MonoRightVolume() const
{
    return m_egoTrack2MixSettings.rightVolume;
}

void SoundCore::setTrack2MonoRightVolume(float value)
{
    value = normalizedMonitorGain(value);
    if (track2MonoRightVolume() == value)
        return;

    m_egoTrack2MixSettings.rightVolume = value;
    m_settings.setValue("track2MonoRightVolume", value);
    applyTrackMixSettings(SoundPlayer::PlayEgo);
    emit track2MixSettingsChanged();
}

bool SoundCore::track2MonoLeftMuted() const
{
    return m_egoTrack2MixSettings.leftMuted;
}

void SoundCore::setTrack2MonoLeftMuted(bool value)
{
    if (track2MonoLeftMuted() == value)
        return;

    m_egoTrack2MixSettings.leftMuted = value;
    m_settings.setValue("track2MonoLeftMuted", value);
    applyTrackMixSettings(SoundPlayer::PlayEgo);
    emit track2MixSettingsChanged();
}

bool SoundCore::track2MonoRightMuted() const
{
    return m_egoTrack2MixSettings.rightMuted;
}

void SoundCore::setTrack2MonoRightMuted(bool value)
{
    if (track2MonoRightMuted() == value)
        return;

    m_egoTrack2MixSettings.rightMuted = value;
    m_settings.setValue("track2MonoRightMuted", value);
    applyTrackMixSettings(SoundPlayer::PlayEgo);
    emit track2MixSettingsChanged();
}

bool SoundCore::libraryTrack1DualMono() const
{
    return m_libraryTrack1MixSettings.mode == TrackMixMode::DualMono;
}

void SoundCore::setLibraryTrack1DualMono(bool value)
{
    if (libraryTrack1DualMono() == value)
        return;

    m_libraryTrack1MixSettings.mode = value ? TrackMixMode::DualMono : TrackMixMode::Stereo;
    m_settings.setValue("libraryTrack1DualMono", value);
    applyTrackMixSettings(SoundPlayer::PlayLibrary);
    emit libraryTrack1MixSettingsChanged();
}

float SoundCore::libraryTrack1MonoLeftVolume() const
{
    return m_libraryTrack1MixSettings.leftVolume;
}

void SoundCore::setLibraryTrack1MonoLeftVolume(float value)
{
    value = normalizedMonitorGain(value);
    if (libraryTrack1MonoLeftVolume() == value)
        return;

    m_libraryTrack1MixSettings.leftVolume = value;
    m_settings.setValue("libraryTrack1MonoLeftVolume", value);
    applyTrackMixSettings(SoundPlayer::PlayLibrary);
    emit libraryTrack1MixSettingsChanged();
}

float SoundCore::libraryTrack1MonoRightVolume() const
{
    return m_libraryTrack1MixSettings.rightVolume;
}

void SoundCore::setLibraryTrack1MonoRightVolume(float value)
{
    value = normalizedMonitorGain(value);
    if (libraryTrack1MonoRightVolume() == value)
        return;

    m_libraryTrack1MixSettings.rightVolume = value;
    m_settings.setValue("libraryTrack1MonoRightVolume", value);
    applyTrackMixSettings(SoundPlayer::PlayLibrary);
    emit libraryTrack1MixSettingsChanged();
}

bool SoundCore::libraryTrack1MonoLeftMuted() const
{
    return m_libraryTrack1MixSettings.leftMuted;
}

void SoundCore::setLibraryTrack1MonoLeftMuted(bool value)
{
    if (libraryTrack1MonoLeftMuted() == value)
        return;

    m_libraryTrack1MixSettings.leftMuted = value;
    m_settings.setValue("libraryTrack1MonoLeftMuted", value);
    applyTrackMixSettings(SoundPlayer::PlayLibrary);
    emit libraryTrack1MixSettingsChanged();
}

bool SoundCore::libraryTrack1MonoRightMuted() const
{
    return m_libraryTrack1MixSettings.rightMuted;
}

void SoundCore::setLibraryTrack1MonoRightMuted(bool value)
{
    if (libraryTrack1MonoRightMuted() == value)
        return;

    m_libraryTrack1MixSettings.rightMuted = value;
    m_settings.setValue("libraryTrack1MonoRightMuted", value);
    applyTrackMixSettings(SoundPlayer::PlayLibrary);
    emit libraryTrack1MixSettingsChanged();
}

bool SoundCore::libraryTrack2DualMono() const
{
    return m_libraryTrack2MixSettings.mode == TrackMixMode::DualMono;
}

void SoundCore::setLibraryTrack2DualMono(bool value)
{
    if (libraryTrack2DualMono() == value)
        return;

    m_libraryTrack2MixSettings.mode = value ? TrackMixMode::DualMono : TrackMixMode::Stereo;
    m_settings.setValue("libraryTrack2DualMono", value);
    applyTrackMixSettings(SoundPlayer::PlayLibrary);
    emit libraryTrack2MixSettingsChanged();
}

float SoundCore::libraryTrack2MonoLeftVolume() const
{
    return m_libraryTrack2MixSettings.leftVolume;
}

void SoundCore::setLibraryTrack2MonoLeftVolume(float value)
{
    value = normalizedMonitorGain(value);
    if (libraryTrack2MonoLeftVolume() == value)
        return;

    m_libraryTrack2MixSettings.leftVolume = value;
    m_settings.setValue("libraryTrack2MonoLeftVolume", value);
    applyTrackMixSettings(SoundPlayer::PlayLibrary);
    emit libraryTrack2MixSettingsChanged();
}

float SoundCore::libraryTrack2MonoRightVolume() const
{
    return m_libraryTrack2MixSettings.rightVolume;
}

void SoundCore::setLibraryTrack2MonoRightVolume(float value)
{
    value = normalizedMonitorGain(value);
    if (libraryTrack2MonoRightVolume() == value)
        return;

    m_libraryTrack2MixSettings.rightVolume = value;
    m_settings.setValue("libraryTrack2MonoRightVolume", value);
    applyTrackMixSettings(SoundPlayer::PlayLibrary);
    emit libraryTrack2MixSettingsChanged();
}

bool SoundCore::libraryTrack2MonoLeftMuted() const
{
    return m_libraryTrack2MixSettings.leftMuted;
}

void SoundCore::setLibraryTrack2MonoLeftMuted(bool value)
{
    if (libraryTrack2MonoLeftMuted() == value)
        return;

    m_libraryTrack2MixSettings.leftMuted = value;
    m_settings.setValue("libraryTrack2MonoLeftMuted", value);
    applyTrackMixSettings(SoundPlayer::PlayLibrary);
    emit libraryTrack2MixSettingsChanged();
}

bool SoundCore::libraryTrack2MonoRightMuted() const
{
    return m_libraryTrack2MixSettings.rightMuted;
}

void SoundCore::setLibraryTrack2MonoRightMuted(bool value)
{
    if (libraryTrack2MonoRightMuted() == value)
        return;

    m_libraryTrack2MixSettings.rightMuted = value;
    m_settings.setValue("libraryTrack2MonoRightMuted", value);
    applyTrackMixSettings(SoundPlayer::PlayLibrary);
    emit libraryTrack2MixSettingsChanged();
}

float SoundCore::track1Volume() const
{
    return m_track1Volume;
}

void SoundCore::setTrack1Volume(float newTrack1Volume)
{
    if (m_track1Volume == newTrack1Volume)
        return;

    m_track1Volume = newTrack1Volume;
    emit track1VolumeChanged();

    m_settings.setValue("track1Volume", m_track1Volume);
    m_soundPlayer.setTracksVolume(SoundPlayer::PlayEgo, m_track1Volume, m_track2Volume);
}

float SoundCore::track2Volume() const
{
    return m_track2Volume;
}

void SoundCore::setTrack2Volume(float newTrack2Volume)
{
    if (m_track2Volume == newTrack2Volume)
        return;
    m_track2Volume = newTrack2Volume;
    emit track2VolumeChanged();

    m_settings.setValue("track2Volume", m_track2Volume);
    m_soundPlayer.setTracksVolume(SoundPlayer::PlayEgo, m_track1Volume, m_track2Volume);
}

float SoundCore::sdTrackVolume() const
{
    return m_sdTrackVolume;
}

void SoundCore::setSdTrackVolume(float newSdTrackVolume)
{
    if (m_sdTrackVolume == newSdTrackVolume)
        return;
    m_sdTrackVolume = newSdTrackVolume;
    emit sdTrackVolumeChanged();

    m_settings.setValue("sdTrackVolume", m_sdTrackVolume);
    m_soundPlayer.setTracksVolume(SoundPlayer::PlaySd, m_sdTrackVolume);
}

float SoundCore::libraryTrack1Volume() const
{
    return m_libraryTrack1Volume;
}

void SoundCore::setLibraryTrack1Volume(float value)
{
    if (m_libraryTrack1Volume == value)
        return;
    m_libraryTrack1Volume = value;
    emit libraryTrack1VolumeChanged();
    m_settings.setValue("libraryTrack1Volume", value);
    m_soundPlayer.setTracksVolume(SoundPlayer::PlayLibrary, m_libraryTrack1Volume, m_libraryTrack2Volume);
}

float SoundCore::libraryTrack2Volume() const
{
    return m_libraryTrack2Volume;
}

void SoundCore::setLibraryTrack2Volume(float value)
{
    if (m_libraryTrack2Volume == value)
        return;
    m_libraryTrack2Volume = value;
    emit libraryTrack2VolumeChanged();
    m_settings.setValue("libraryTrack2Volume", value);
    m_soundPlayer.setTracksVolume(SoundPlayer::PlayLibrary, m_libraryTrack1Volume, m_libraryTrack2Volume);
}

bool SoundCore::libraryTrack1Muted() const
{
    return m_libraryTrack1Muted;
}

void SoundCore::setLibraryTrack1Muted(bool value)
{
    if (m_libraryTrack1Muted == value)
        return;
    m_libraryTrack1Muted = value;
    emit libraryTracksMutedChanged();
    m_settings.setValue("libraryTrack1Muted", value);
    m_soundPlayer.setLibraryMuted(m_libraryTrack1Muted, m_libraryTrack2Muted);
}

bool SoundCore::libraryTrack2Muted() const
{
    return m_libraryTrack2Muted;
}

void SoundCore::setLibraryTrack2Muted(bool value)
{
    if (m_libraryTrack2Muted == value)
        return;
    m_libraryTrack2Muted = value;
    emit libraryTracksMutedChanged();
    m_settings.setValue("libraryTrack2Muted", value);
    m_soundPlayer.setLibraryMuted(m_libraryTrack1Muted, m_libraryTrack2Muted);
}

bool SoundCore::libraryTrack1LEnabled() const
{
    return m_libraryTrack1LEnabled;
}

void SoundCore::setLibraryTrack1LEnabled(bool value)
{
    if (m_libraryTrack1LEnabled == value)
        return;
    m_libraryTrack1LEnabled = value;
    emit libraryTracksEnabledChanged();
    m_settings.setValue("libraryTrack1LEnabled", value);
    m_soundPlayer.setTracksEn(SoundPlayer::PlayLibrary, m_libraryTrack1LEnabled, m_libraryTrack1REnabled,
                              m_libraryTrack2LEnabled, m_libraryTrack2REnabled);
}

bool SoundCore::libraryTrack1REnabled() const
{
    return m_libraryTrack1REnabled;
}

void SoundCore::setLibraryTrack1REnabled(bool value)
{
    if (m_libraryTrack1REnabled == value)
        return;
    m_libraryTrack1REnabled = value;
    emit libraryTracksEnabledChanged();
    m_settings.setValue("libraryTrack1REnabled", value);
    m_soundPlayer.setTracksEn(SoundPlayer::PlayLibrary, m_libraryTrack1LEnabled, m_libraryTrack1REnabled,
                              m_libraryTrack2LEnabled, m_libraryTrack2REnabled);
}

bool SoundCore::libraryTrack2LEnabled() const
{
    return m_libraryTrack2LEnabled;
}

void SoundCore::setLibraryTrack2LEnabled(bool value)
{
    if (m_libraryTrack2LEnabled == value)
        return;
    m_libraryTrack2LEnabled = value;
    emit libraryTracksEnabledChanged();
    m_settings.setValue("libraryTrack2LEnabled", value);
    m_soundPlayer.setTracksEn(SoundPlayer::PlayLibrary, m_libraryTrack1LEnabled, m_libraryTrack1REnabled,
                              m_libraryTrack2LEnabled, m_libraryTrack2REnabled);
}

bool SoundCore::libraryTrack2REnabled() const
{
    return m_libraryTrack2REnabled;
}

void SoundCore::setLibraryTrack2REnabled(bool value)
{
    if (m_libraryTrack2REnabled == value)
        return;
    m_libraryTrack2REnabled = value;
    emit libraryTracksEnabledChanged();
    m_settings.setValue("libraryTrack2REnabled", value);
    m_soundPlayer.setTracksEn(SoundPlayer::PlayLibrary, m_libraryTrack1LEnabled, m_libraryTrack1REnabled,
                              m_libraryTrack2LEnabled, m_libraryTrack2REnabled);
}

bool SoundCore::track1LEnabled() const
{
    return m_track1LEnabled;
}

void SoundCore::setTrack1LEnabled(bool newTrack1LEnabled)
{
    if (m_track1LEnabled == newTrack1LEnabled)
        return;
    m_track1LEnabled = newTrack1LEnabled;
    emit tracksEnabledChanged();

    m_settings.setValue("track1LEnabled", m_track1LEnabled);
    m_soundPlayer.setTracksEn(SoundPlayer::PlayEgo, m_track1LEnabled, m_track1REnabled, m_track2LEnabled,
                              m_track2REnabled);
}

bool SoundCore::track1REnabled() const
{
    return m_track1REnabled;
}

void SoundCore::setTrack1REnabled(bool newTrack1REnabled)
{
    if (m_track1REnabled == newTrack1REnabled)
        return;
    m_track1REnabled = newTrack1REnabled;
    emit tracksEnabledChanged();

    m_settings.setValue("track1REnabled", m_track1REnabled);
    m_soundPlayer.setTracksEn(SoundPlayer::PlayEgo, m_track1LEnabled, m_track1REnabled, m_track2LEnabled,
                              m_track2REnabled);
}

bool SoundCore::track2LEnabled() const
{
    return m_track2LEnabled;
}

void SoundCore::setTrack2LEnabled(bool newTrack2LEnabled)
{
    if (m_track2LEnabled == newTrack2LEnabled)
        return;
    m_track2LEnabled = newTrack2LEnabled;
    emit tracksEnabledChanged();

    m_settings.setValue("track2LEnabled", m_track2LEnabled);
    m_soundPlayer.setTracksEn(SoundPlayer::PlayEgo, m_track1LEnabled, m_track1REnabled, m_track2LEnabled,
                              m_track2REnabled);
}

bool SoundCore::track2REnabled() const
{
    return m_track2REnabled;
}

void SoundCore::setTrack2REnabled(bool newTrack2REnabled)
{
    if (m_track2REnabled == newTrack2REnabled)
        return;
    m_track2REnabled = newTrack2REnabled;
    emit tracksEnabledChanged();

    m_settings.setValue("track2REnabled", m_track2REnabled);
    m_soundPlayer.setTracksEn(SoundPlayer::PlayEgo, m_track1LEnabled, m_track1REnabled, m_track2LEnabled,
                              m_track2REnabled);
}

bool SoundCore::sdTrackLEnabled() const
{
    return m_sdTrackLEnabled;
}

void SoundCore::setSdTrackLEnabled(bool newSdTrackLEnabled)
{
    if (m_sdTrackLEnabled == newSdTrackLEnabled)
        return;
    m_sdTrackLEnabled = newSdTrackLEnabled;
    emit tracksEnabledChanged();

    m_settings.setValue("sdTrackLEnabled", m_sdTrackLEnabled);
    m_soundPlayer.setTracksEn(SoundPlayer::PlaySd, m_sdTrackLEnabled, m_sdTrackREnabled);
}

bool SoundCore::sdTrackREnabled() const
{
    return m_sdTrackREnabled;
}

void SoundCore::setSdTrackREnabled(bool newSdTrackREnabled)
{
    if (m_sdTrackREnabled == newSdTrackREnabled)
        return;
    m_sdTrackREnabled = newSdTrackREnabled;
    emit tracksEnabledChanged();

    m_settings.setValue("sdTrackREnabled", m_sdTrackREnabled);
    m_soundPlayer.setTracksEn(SoundPlayer::PlaySd, m_sdTrackLEnabled, m_sdTrackREnabled);
}

qint64 SoundCore::egoTrackDuration() const
{
    return m_egoTrackDuration;
}

qint64 SoundCore::sdTrackDuration() const
{
    return m_sdTrackDuration;
}

qint64 SoundCore::libraryTrackDuration() const
{
    return m_libraryTrackDuration;
}

qint64 SoundCore::egoTrackPosition() const
{
    return m_egoTrackPosition;
}

qint64 SoundCore::sdTrackPosition() const
{
    return m_sdTrackPosition;
}

qint64 SoundCore::libraryTrackPosition() const
{
    return m_libraryTrackPosition;
}

bool SoundCore::track1LMuted() const
{
    return m_track1Muted;
}

void SoundCore::setTrack1LMuted(bool newTrack1Muted)
{
    if (m_track1Muted == newTrack1Muted)
        return;
    m_track1Muted = newTrack1Muted;
    emit tracksMutedChanged();

    m_settings.setValue("track1Muted", m_track1Muted);
    m_soundPlayer.setMuted(m_track1Muted, m_track2Muted, m_sdTrackMuted);
}

bool SoundCore::track2LMuted() const
{
    return m_track2Muted;
}

void SoundCore::setTrack2LMuted(bool newTrack2Muted)
{
    if (m_track2Muted == newTrack2Muted)
        return;
    m_track2Muted = newTrack2Muted;
    emit tracksMutedChanged();

    m_settings.setValue("track2Muted", m_track2Muted);
    m_soundPlayer.setMuted(m_track1Muted, m_track2Muted, m_sdTrackMuted);
}

bool SoundCore::sdTrackLMuted() const
{
    return m_sdTrackMuted;
}

void SoundCore::setSdTrackLMuted(bool newSdTrackMuted)
{
    if (m_sdTrackMuted == newSdTrackMuted)
        return;
    m_sdTrackMuted = newSdTrackMuted;
    emit tracksMutedChanged();

    m_settings.setValue("sdTrackMuted", m_sdTrackMuted);
    m_soundPlayer.setMuted(m_track1Muted, m_track2Muted, m_sdTrackMuted);
}

QString SoundCore::egoSongPlaying() const
{
    return m_egoSongPlaying;
}

QString SoundCore::wavPlaying() const
{
    return m_wavPlaying;
}

QString SoundCore::librarySongPlaying() const
{
    return m_librarySongPlaying;
}
