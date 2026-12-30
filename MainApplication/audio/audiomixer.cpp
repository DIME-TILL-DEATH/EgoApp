#include "audiomixer.h"

#include <QMutexLocker>

#include <array>
#include <cmath>
#include <cstring>
#include <limits>

// Disable QIODevice's read buffer: it may prefetch a whole frame and then
// return only the caller's requested byte count, splitting a stereo frame.
AudioMixer::AudioMixer(QObject *parent)
    : QIODevice(parent)
{
    QIODevice::open(QIODevice::ReadOnly | QIODevice::Unbuffered);
}

void AudioMixer::setTracks(QIODevice *track1, QIODevice *track2)
{
    QMutexLocker locker(&m_mutex);

    m_track1 = track1;
    m_track2 = track2;
    m_track1Finished = track1 == nullptr;
    m_track2Finished = track2 == nullptr;
    m_positionFrames = 0;
}

void AudioMixer::setTrackFinished(bool track1Finished, bool track2Finished)
{
    QMutexLocker locker(&m_mutex);

    m_track1Finished = track1Finished;
    m_track2Finished = track2Finished;
}

AudioMixer::TrackSettings AudioMixer::normalizedSettings(float volume, bool leftEnabled, bool rightEnabled,
                                                         bool muted, TrackMixSettings mixSettings)
{
    const auto clampGain = [](float gain)
    {
        return std::isfinite(gain) ? qBound(0.0f, gain, 1.0f) : 0.0f;
    };
    mixSettings.leftVolume = clampGain(mixSettings.leftVolume);
    mixSettings.rightVolume = clampGain(mixSettings.rightVolume);
    return { clampGain(volume), leftEnabled, rightEnabled, muted, mixSettings };
}

void AudioMixer::setTrack1Settings(float volume, bool leftEnabled, bool rightEnabled, bool muted,
                                   TrackMixSettings mixSettings)
{
    QMutexLocker locker(&m_mutex);
    m_track1Settings = normalizedSettings(volume, leftEnabled, rightEnabled, muted, mixSettings);
}

void AudioMixer::setTrack2Settings(float volume, bool leftEnabled, bool rightEnabled, bool muted,
                                   TrackMixSettings mixSettings)
{
    QMutexLocker locker(&m_mutex);
    m_track2Settings = normalizedSettings(volume, leftEnabled, rightEnabled, muted, mixSettings);
}

bool AudioMixer::seekToPosition(qint64 milliseconds)
{
    QMutexLocker locker(&m_mutex);
    if (milliseconds < 0 || milliseconds > std::numeric_limits<qint64>::max() / SampleRate)
        return false;

    const qint64 targetFrame = milliseconds * SampleRate / 1000;
    if (targetFrame > std::numeric_limits<qint64>::max() / BytesPerFrame)
        return false;

    const qint64 targetByte = targetFrame * BytesPerFrame;
    const qint64 previousTrack1Position = m_track1 ? m_track1->pos() : 0;
    const qint64 previousTrack2Position = m_track2 ? m_track2->pos() : 0;

    const bool track1Seeked = !m_track1 || m_track1->seek(targetByte);
    const bool track2Seeked = track1Seeked && (!m_track2 || m_track2->seek(targetByte));
    if (!track1Seeked || !track2Seeked)
    {
        if (m_track1)
            m_track1->seek(previousTrack1Position);
        if (m_track2)
            m_track2->seek(previousTrack2Position);
        return false;
    }

    m_positionFrames = targetFrame;
    const qint64 updatedPosition = m_positionFrames * 1000 / SampleRate;
    locker.unlock();
    emit positionUpdated(updatedPosition);
    return true;
}

qint64 AudioMixer::position() const
{
    QMutexLocker locker(&m_mutex);
    return m_positionFrames * 1000 / SampleRate;
}

qint64 AudioMixer::bytesAvailable() const
{
    QMutexLocker locker(&m_mutex);

    const qint64 a = m_track1 ? qMax<qint64>(0, m_track1->bytesAvailable()) : 0;
    const qint64 b = m_track2 ? qMax<qint64>(0, m_track2->bytesAvailable()) : 0;

    if (m_track1 && !m_track1Finished && a == 0)
        return 0;
    if (m_track2 && !m_track2Finished && b == 0)
        return 0;

    qint64 available = 0;
    if (m_track1 && a > 0)
        available = a;
    if (m_track2 && b > 0)
        available = available == 0 ? b : qMin(available, b);

    return available;
}

qint64 AudioMixer::readData(char *data, qint64 maxSize)
{
    QMutexLocker locker(&m_mutex);
    if (maxSize < BytesPerFrame)
        return 0;

    const qint64 a = m_track1 ? qMax<qint64>(0, m_track1->bytesAvailable()) : 0;
    const qint64 b = m_track2 ? qMax<qint64>(0, m_track2->bytesAvailable()) : 0;

    if (m_track1 && !m_track1Finished && a == 0)
        return 0;
    if (m_track2 && !m_track2Finished && b == 0)
        return 0;

    qint64 available = 0;
    if (m_track1 && a > 0)
        available = a;
    if (m_track2 && b > 0)
        available = available == 0 ? b : qMin(available, b);
    if (available == 0)
        return 0;

    const qint64 count = qMin(maxSize, available) / BytesPerFrame * BytesPerFrame;
    if (count == 0)
        return 0;

    QByteArray first(static_cast<qsizetype>(count), '\0');
    QByteArray second(static_cast<qsizetype>(count), '\0');
    const qint64 track1Position = m_track1 ? m_track1->pos() : 0;
    const qint64 track2Position = m_track2 ? m_track2->pos() : 0;

    const auto rollbackReads = [this, track1Position, track2Position]()
    {
        if (m_track1)
            m_track1->seek(track1Position);
        if (m_track2)
            m_track2->seek(track2Position);
    };

    if (m_track1 && a > 0 && m_track1->read(first.data(), count) != count)
    {
        rollbackReads();
        return 0;
    }

    if (m_track2 && b > 0 && m_track2->read(second.data(), count) != count)
    {
        rollbackReads();
        return 0;
    }

    const auto mixFrame = [](const qint16 (&samples)[2], const TrackSettings &settings) -> std::array<qint32, 2>
    {
        if (settings.mix.mode == TrackMixMode::DualMono)
        {
            // Fixed -6 dB per mono source leaves headroom for their coherent sum.
            const float left = settings.mix.leftMuted ? 0.0f : samples[0] * settings.mix.leftVolume;
            const float right = settings.mix.rightMuted ? 0.0f : samples[1] * settings.mix.rightVolume;
            const qint32 mono = qint32((left + right) * 0.5f);
            return { mono, mono };
        }

        return { !settings.muted && settings.leftEnabled ? qint32(samples[0] * settings.volume) : 0,
                 !settings.muted && settings.rightEnabled ? qint32(samples[1] * settings.volume) : 0 };
    };

    for (qint64 frame = 0; frame < count; frame += BytesPerFrame)
    {
        qint16 s1[2] {};
        qint16 s2[2] {};
        std::memcpy(s1, first.constData() + frame, BytesPerFrame);
        std::memcpy(s2, second.constData() + frame, BytesPerFrame);

        const auto mixed1 = mixFrame(s1, m_track1Settings);
        const auto mixed2 = mixFrame(s2, m_track2Settings);
        for (int channel = 0; channel < 2; ++channel)
        {
            const qint32 sum = mixed1[channel] + mixed2[channel];
            const qint16 out =
                    static_cast<qint16>(qBound<qint32>(static_cast<qint32>(std::numeric_limits<qint16>::min()), sum,
                                                       static_cast<qint32>(std::numeric_limits<qint16>::max())));
            std::memcpy(data + frame + channel * sizeof(qint16), &out, sizeof(out));
        }
    }

    m_positionFrames += count / BytesPerFrame;
    const qint64 updatedPosition = m_positionFrames * 1000 / SampleRate;
    locker.unlock();
    emit positionUpdated(updatedPosition);
    return count;
}

qint64 AudioMixer::writeData(const char *, qint64)
{
    return -1;
}
