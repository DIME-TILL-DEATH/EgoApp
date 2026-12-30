#ifndef AUDIOMIXER_H
#define AUDIOMIXER_H

#include <QIODevice>
#include <QMutex>
#include <QPointer>

enum class Track2MixMode
{
    Stereo,
    DualMono
};

struct Track2MixSettings
{
    Track2MixMode mode { Track2MixMode::Stereo };
    float leftVolume { 1.0f };
    float rightVolume { 1.0f };
    bool leftMuted { false };
    bool rightMuted { false };
};

class AudioMixer final : public QIODevice
{
    Q_OBJECT

public:
    explicit AudioMixer(QObject *parent = nullptr);

    // Track connections and playback state.
    void setTracks(QIODevice *track1, QIODevice *track2);
    void setTrackFinished(bool track1Finished, bool track2Finished);

    // Per-track mixing configuration.
    void setTrack1Settings(float volume, bool leftEnabled, bool rightEnabled, bool muted);
    void setTrack2Settings(float volume, bool leftEnabled, bool rightEnabled, bool muted,
                           Track2MixSettings mixSettings = {});

    // Stream position and availability.
    bool seekToPosition(qint64 milliseconds);
    qint64 position() const;
    qint64 bytesAvailable() const override;

signals:
    void positionUpdated(qint64 milliseconds);

protected:
    qint64 readData(char *data, qint64 maxSize) override;
    qint64 writeData(const char *data, qint64 maxSize) override;

private:
    struct TrackSettings
    {
        float volume { 1.0f };
        bool leftEnabled { true };
        bool rightEnabled { true };
        bool muted { false };
    };

    static constexpr qint64 BytesPerFrame = 2 * sizeof(qint16);
    static constexpr qint64 SampleRate = 44100;

    // Active streams and their mixing settings.
    QPointer<QIODevice> m_track1;
    QPointer<QIODevice> m_track2;
    TrackSettings m_track1Settings;
    TrackSettings m_track2Settings;
    Track2MixSettings m_track2MixSettings;
    bool m_track1Finished { true };
    bool m_track2Finished { true };

    // Position is protected because reads may be requested across threads.
    qint64 m_positionFrames { 0 };
    mutable QMutex m_mutex;
};

#endif // AUDIOMIXER_H
