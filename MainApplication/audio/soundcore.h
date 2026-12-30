#ifndef SOUNDCORE_H
#define SOUNDCORE_H

#include <QModelIndex>
#include <QObject>
#include <QQmlEngine>
#include <QPersistentModelIndex>
#include <QPointer>
#include <QSettings>

#include <memory>

#include <soundplayer.h>

class PlaylistModel;
class SdContentModel;

class SoundCore : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    Q_PROPERTY(QString egoSongPlaying READ egoSongPlaying NOTIFY playingStringChanged FINAL)
    Q_PROPERTY(QString wavPlaying READ wavPlaying NOTIFY playingStringChanged FINAL)
    Q_PROPERTY(QString librarySongPlaying READ librarySongPlaying NOTIFY playingStringChanged FINAL)

    Q_PROPERTY(qint64 egoTrackDuration READ egoTrackDuration NOTIFY qmlTrackDurationChanged FINAL)
    Q_PROPERTY(qint64 sdTrackDuration READ sdTrackDuration NOTIFY qmlTrackDurationChanged FINAL)
    Q_PROPERTY(qint64 libraryTrackDuration READ libraryTrackDuration NOTIFY qmlTrackDurationChanged FINAL)

    Q_PROPERTY(qint64 egoTrackPosition READ egoTrackPosition NOTIFY qmlTrackPositionChanged FINAL)
    Q_PROPERTY(qint64 sdTrackPosition READ sdTrackPosition NOTIFY qmlTrackPositionChanged FINAL)
    Q_PROPERTY(qint64 libraryTrackPosition READ libraryTrackPosition NOTIFY qmlTrackPositionChanged FINAL)
    Q_PROPERTY(bool playbackActive READ playbackActive NOTIFY playbackStateChanged FINAL)
    Q_PROPERTY(bool playbackPaused READ playbackPaused NOTIFY playbackStateChanged FINAL)
    Q_PROPERTY(bool egoPlaybackActive READ egoPlaybackActive NOTIFY playbackStateChanged FINAL)
    Q_PROPERTY(bool sdPlaybackActive READ sdPlaybackActive NOTIFY playbackStateChanged FINAL)
    Q_PROPERTY(bool libraryPlaybackActive READ libraryPlaybackActive NOTIFY playbackStateChanged FINAL)

    Q_PROPERTY(bool track1DualMono READ track1DualMono WRITE setTrack1DualMono NOTIFY
                       track1MixSettingsChanged FINAL)
    Q_PROPERTY(float track1MonoLeftVolume READ track1MonoLeftVolume WRITE setTrack1MonoLeftVolume NOTIFY
                       track1MixSettingsChanged FINAL)
    Q_PROPERTY(float track1MonoRightVolume READ track1MonoRightVolume WRITE setTrack1MonoRightVolume NOTIFY
                       track1MixSettingsChanged FINAL)
    Q_PROPERTY(bool track1MonoLeftMuted READ track1MonoLeftMuted WRITE setTrack1MonoLeftMuted NOTIFY
                       track1MixSettingsChanged FINAL)
    Q_PROPERTY(bool track1MonoRightMuted READ track1MonoRightMuted WRITE setTrack1MonoRightMuted NOTIFY
                       track1MixSettingsChanged FINAL)

    Q_PROPERTY(bool track2DualMono READ track2DualMono WRITE setTrack2DualMono NOTIFY
                       track2MixSettingsChanged FINAL)
    Q_PROPERTY(float track2MonoLeftVolume READ track2MonoLeftVolume WRITE setTrack2MonoLeftVolume NOTIFY
                       track2MixSettingsChanged FINAL)
    Q_PROPERTY(float track2MonoRightVolume READ track2MonoRightVolume WRITE setTrack2MonoRightVolume NOTIFY
                       track2MixSettingsChanged FINAL)
    Q_PROPERTY(bool track2MonoLeftMuted READ track2MonoLeftMuted WRITE setTrack2MonoLeftMuted NOTIFY
                       track2MixSettingsChanged FINAL)
    Q_PROPERTY(bool track2MonoRightMuted READ track2MonoRightMuted WRITE setTrack2MonoRightMuted NOTIFY
                       track2MixSettingsChanged FINAL)

    Q_PROPERTY(bool libraryTrack1DualMono READ libraryTrack1DualMono WRITE setLibraryTrack1DualMono NOTIFY
                       libraryTrack1MixSettingsChanged FINAL)
    Q_PROPERTY(float libraryTrack1MonoLeftVolume READ libraryTrack1MonoLeftVolume WRITE setLibraryTrack1MonoLeftVolume NOTIFY
                       libraryTrack1MixSettingsChanged FINAL)
    Q_PROPERTY(float libraryTrack1MonoRightVolume READ libraryTrack1MonoRightVolume WRITE setLibraryTrack1MonoRightVolume NOTIFY
                       libraryTrack1MixSettingsChanged FINAL)
    Q_PROPERTY(bool libraryTrack1MonoLeftMuted READ libraryTrack1MonoLeftMuted WRITE setLibraryTrack1MonoLeftMuted NOTIFY
                       libraryTrack1MixSettingsChanged FINAL)
    Q_PROPERTY(bool libraryTrack1MonoRightMuted READ libraryTrack1MonoRightMuted WRITE setLibraryTrack1MonoRightMuted NOTIFY
                       libraryTrack1MixSettingsChanged FINAL)

    Q_PROPERTY(bool libraryTrack2DualMono READ libraryTrack2DualMono WRITE setLibraryTrack2DualMono NOTIFY
                       libraryTrack2MixSettingsChanged FINAL)
    Q_PROPERTY(float libraryTrack2MonoLeftVolume READ libraryTrack2MonoLeftVolume WRITE setLibraryTrack2MonoLeftVolume NOTIFY
                       libraryTrack2MixSettingsChanged FINAL)
    Q_PROPERTY(float libraryTrack2MonoRightVolume READ libraryTrack2MonoRightVolume WRITE setLibraryTrack2MonoRightVolume NOTIFY
                       libraryTrack2MixSettingsChanged FINAL)
    Q_PROPERTY(bool libraryTrack2MonoLeftMuted READ libraryTrack2MonoLeftMuted WRITE setLibraryTrack2MonoLeftMuted NOTIFY
                       libraryTrack2MixSettingsChanged FINAL)
    Q_PROPERTY(bool libraryTrack2MonoRightMuted READ libraryTrack2MonoRightMuted WRITE setLibraryTrack2MonoRightMuted NOTIFY
                       libraryTrack2MixSettingsChanged FINAL)

    Q_PROPERTY(float track1Volume READ track1Volume WRITE setTrack1Volume NOTIFY track1VolumeChanged FINAL)
    Q_PROPERTY(float track2Volume READ track2Volume WRITE setTrack2Volume NOTIFY track2VolumeChanged FINAL)
    Q_PROPERTY(float sdTrackVolume READ sdTrackVolume WRITE setSdTrackVolume NOTIFY sdTrackVolumeChanged FINAL)
    Q_PROPERTY(float libraryTrack1Volume READ libraryTrack1Volume WRITE setLibraryTrack1Volume NOTIFY
                       libraryTrack1VolumeChanged FINAL)
    Q_PROPERTY(float libraryTrack2Volume READ libraryTrack2Volume WRITE setLibraryTrack2Volume NOTIFY
                       libraryTrack2VolumeChanged FINAL)
    Q_PROPERTY(bool libraryTrack1Muted READ libraryTrack1Muted WRITE setLibraryTrack1Muted NOTIFY
                       libraryTracksMutedChanged FINAL)
    Q_PROPERTY(bool libraryTrack2Muted READ libraryTrack2Muted WRITE setLibraryTrack2Muted NOTIFY
                       libraryTracksMutedChanged FINAL)
    Q_PROPERTY(bool libraryTrack1LEnabled READ libraryTrack1LEnabled WRITE setLibraryTrack1LEnabled NOTIFY
                       libraryTracksEnabledChanged FINAL)
    Q_PROPERTY(bool libraryTrack1REnabled READ libraryTrack1REnabled WRITE setLibraryTrack1REnabled NOTIFY
                       libraryTracksEnabledChanged FINAL)
    Q_PROPERTY(bool libraryTrack2LEnabled READ libraryTrack2LEnabled WRITE setLibraryTrack2LEnabled NOTIFY
                       libraryTracksEnabledChanged FINAL)
    Q_PROPERTY(bool libraryTrack2REnabled READ libraryTrack2REnabled WRITE setLibraryTrack2REnabled NOTIFY
                       libraryTracksEnabledChanged FINAL)

    Q_PROPERTY(bool track1Muted READ track1LMuted WRITE setTrack1LMuted NOTIFY tracksMutedChanged FINAL)
    Q_PROPERTY(bool track2Muted READ track2LMuted WRITE setTrack2LMuted NOTIFY tracksMutedChanged FINAL)
    Q_PROPERTY(bool sdTrackMuted READ sdTrackLMuted WRITE setSdTrackLMuted NOTIFY tracksMutedChanged FINAL)

    Q_PROPERTY(bool track1LEnabled READ track1LEnabled WRITE setTrack1LEnabled NOTIFY tracksEnabledChanged FINAL)
    Q_PROPERTY(bool track1REnabled READ track1REnabled WRITE setTrack1REnabled NOTIFY tracksEnabledChanged FINAL)
    Q_PROPERTY(bool track2LEnabled READ track2LEnabled WRITE setTrack2LEnabled NOTIFY tracksEnabledChanged FINAL)
    Q_PROPERTY(bool track2REnabled READ track2REnabled WRITE setTrack2REnabled NOTIFY tracksEnabledChanged FINAL)
    Q_PROPERTY(bool sdTrackLEnabled READ sdTrackLEnabled WRITE setSdTrackLEnabled NOTIFY tracksEnabledChanged FINAL)
    Q_PROPERTY(bool sdTrackREnabled READ sdTrackREnabled WRITE setSdTrackREnabled NOTIFY tracksEnabledChanged FINAL)
public:
    explicit SoundCore(QObject *parent = nullptr);
    explicit SoundCore(std::unique_ptr<AudioOutput> audioOutput, QObject *parent = nullptr);

    // Playback commands and seeking.
    Q_INVOKABLE void playContent(const QModelIndex &contentIndex);
    Q_INVOKABLE void playEgo(const QModelIndex &contentIndex);
    Q_INVOKABLE void playLibrary(const QString &track1Path, const QString &track2Path, const QString &songName,
                                 const QString &libraryIdentity);
    Q_INVOKABLE void playPauseLibrary(const QString &track1Path, const QString &track2Path, const QString &songName,
                                      const QString &libraryIdentity);
    Q_INVOKABLE void stop();
    Q_INVOKABLE void PlayPause(SoundPlayer::State mode, const QModelIndex &contentIndex);

    Q_INVOKABLE void setPosition(SoundPlayer::State mode, qint64 msPosition);

    // Independent monitoring modes and mono channel controls.
    bool track1DualMono() const;
    void setTrack1DualMono(bool value);
    float track1MonoLeftVolume() const;
    void setTrack1MonoLeftVolume(float value);
    float track1MonoRightVolume() const;
    void setTrack1MonoRightVolume(float value);
    bool track1MonoLeftMuted() const;
    void setTrack1MonoLeftMuted(bool value);
    bool track1MonoRightMuted() const;
    void setTrack1MonoRightMuted(bool value);

    bool track2DualMono() const;
    void setTrack2DualMono(bool value);
    float track2MonoLeftVolume() const;
    void setTrack2MonoLeftVolume(float value);
    float track2MonoRightVolume() const;
    void setTrack2MonoRightVolume(float value);
    bool track2MonoLeftMuted() const;
    void setTrack2MonoLeftMuted(bool value);
    bool track2MonoRightMuted() const;
    void setTrack2MonoRightMuted(bool value);

    bool libraryTrack1DualMono() const;
    void setLibraryTrack1DualMono(bool value);
    float libraryTrack1MonoLeftVolume() const;
    void setLibraryTrack1MonoLeftVolume(float value);
    float libraryTrack1MonoRightVolume() const;
    void setLibraryTrack1MonoRightVolume(float value);
    bool libraryTrack1MonoLeftMuted() const;
    void setLibraryTrack1MonoLeftMuted(bool value);
    bool libraryTrack1MonoRightMuted() const;
    void setLibraryTrack1MonoRightMuted(bool value);

    bool libraryTrack2DualMono() const;
    void setLibraryTrack2DualMono(bool value);
    float libraryTrack2MonoLeftVolume() const;
    void setLibraryTrack2MonoLeftVolume(float value);
    float libraryTrack2MonoRightVolume() const;
    void setLibraryTrack2MonoRightVolume(float value);
    bool libraryTrack2MonoLeftMuted() const;
    void setLibraryTrack2MonoLeftMuted(bool value);
    bool libraryTrack2MonoRightMuted() const;
    void setLibraryTrack2MonoRightMuted(bool value);

    // Track volume and channel configuration.
    float track1Volume() const;
    void setTrack1Volume(float newTrack1Volume);

    float track2Volume() const;
    void setTrack2Volume(float newTrack2Volume);

    float sdTrackVolume() const;
    void setSdTrackVolume(float newSdTrackVolume);

    float libraryTrack1Volume() const;
    void setLibraryTrack1Volume(float value);
    float libraryTrack2Volume() const;
    void setLibraryTrack2Volume(float value);

    bool libraryTrack1Muted() const;
    void setLibraryTrack1Muted(bool value);
    bool libraryTrack2Muted() const;
    void setLibraryTrack2Muted(bool value);

    bool libraryTrack1LEnabled() const;
    void setLibraryTrack1LEnabled(bool value);
    bool libraryTrack1REnabled() const;
    void setLibraryTrack1REnabled(bool value);
    bool libraryTrack2LEnabled() const;
    void setLibraryTrack2LEnabled(bool value);
    bool libraryTrack2REnabled() const;
    void setLibraryTrack2REnabled(bool value);

    bool track1LEnabled() const;
    void setTrack1LEnabled(bool newTrack1LEnabled);

    bool track1REnabled() const;
    void setTrack1REnabled(bool newTrack1REnabled);

    bool track2LEnabled() const;
    void setTrack2LEnabled(bool newTrack2LEnabled);

    bool track2REnabled() const;
    void setTrack2REnabled(bool newTrack2REnabled);

    bool sdTrackLEnabled() const;
    void setSdTrackLEnabled(bool newSdTrackLEnabled);

    bool sdTrackREnabled() const;
    void setSdTrackREnabled(bool newSdTrackREnabled);

    // Playback progress and state.
    qint64 egoTrackDuration() const;
    qint64 sdTrackDuration() const;
    qint64 libraryTrackDuration() const;

    qint64 egoTrackPosition() const;

    qint64 sdTrackPosition() const;
    qint64 libraryTrackPosition() const;
    bool playbackActive() const;
    bool playbackPaused() const;
    bool egoPlaybackActive() const;
    bool sdPlaybackActive() const;
    bool libraryPlaybackActive() const;

    // Legacy track mute properties.
    bool track1LMuted() const;
    void setTrack1LMuted(bool newTrack1Muted);

    bool track2LMuted() const;
    void setTrack2LMuted(bool newTrack2Muted);

    bool sdTrackLMuted() const;
    void setSdTrackLMuted(bool newSdTrackMuted);

    // Current playback labels.
    QString egoSongPlaying() const;

    QString wavPlaying() const;
    QString librarySongPlaying() const;

public slots:
    void trackDurationChanged(qint64 duration);
    void trackPositionChanged(qint64 position);
    void playingFinished();

signals:
    void track1MixSettingsChanged();
    void track2MixSettingsChanged();
    void libraryTrack1MixSettingsChanged();
    void libraryTrack2MixSettingsChanged();
    void track1VolumeChanged();
    void track2VolumeChanged();
    void sdTrackVolumeChanged();
    void libraryTrack1VolumeChanged();
    void libraryTrack2VolumeChanged();
    void libraryTracksMutedChanged();
    void libraryTracksEnabledChanged();

    void tracksEnabledChanged();

    void qmlTrackDurationChanged();
    void qmlTrackPositionChanged();
    void playbackStateChanged();

    void tracksMutedChanged();

    void playingStringChanged();

    void errorOccurred(QString errorString);

private:
    // Playback engine and persisted settings.
    QSettings m_settings;
    SoundPlayer m_soundPlayer;

    // Playback duration and position.
    qint64 m_egoTrackDuration { 0 };
    qint64 m_sdTrackDuration { 0 };
    qint64 m_libraryTrackDuration { 0 };

    // Independent monitoring settings.
    TrackMixSettings m_egoTrack1MixSettings;
    TrackMixSettings m_egoTrack2MixSettings;
    TrackMixSettings m_libraryTrack1MixSettings;
    TrackMixSettings m_libraryTrack2MixSettings;

    // Per-source volume levels.
    float m_track1Volume { 1.0 };
    float m_track2Volume { 1.0 };
    float m_sdTrackVolume { 1.0 };
    float m_libraryTrack1Volume { 1.0 };
    float m_libraryTrack2Volume { 1.0 };

    // Channel enablement and mute state.
    bool m_track1LEnabled;
    bool m_track1REnabled;
    bool m_track2LEnabled;
    bool m_track2REnabled;
    bool m_sdTrackLEnabled;
    bool m_sdTrackREnabled;
    qint64 m_egoTrackPosition { 0 };
    qint64 m_sdTrackPosition { 0 };
    qint64 m_libraryTrackPosition { 0 };
    bool m_track1Muted { false };
    bool m_track2Muted { false };
    bool m_sdTrackMuted { false };
    bool m_libraryTrack1Muted { false };
    bool m_libraryTrack2Muted { false };
    bool m_libraryTrack1LEnabled { true };
    bool m_libraryTrack1REnabled { true };
    bool m_libraryTrack2LEnabled { true };
    bool m_libraryTrack2REnabled { true };
    // Display labels and source identity for the active playback.
    QString m_egoSongPlaying;
    QString m_wavPlaying;
    QString m_librarySongPlaying;
    QString m_playingLibraryIdentity;
    QString m_playingLibraryTrack1Path;
    QString m_playingLibraryTrack2Path;
    QString m_playingEgoTrack1Path;
    QString m_playingEgoTrack2Path;
    QPointer<PlaylistModel> m_playingEgoModel;
    QPersistentModelIndex m_playingEgoIndex;
    QPointer<SdContentModel> m_playingSdModel;
    QString m_playingSdFilePath;

    void applyTrackMixSettings(SoundPlayer::State mode);
    void clearPlaybackSelection();
};

#endif // SOUNDCORE_H
