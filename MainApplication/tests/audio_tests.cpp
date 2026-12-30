#include <QAudioFormat>
#include <QBuffer>
#include <QDataStream>
#include <QFileInfo>
#include <QPointer>
#include <QSignalSpy>
#include <QTemporaryFile>
#include <QtTest>
#include <cstring>
#include <initializer_list>
#include <limits>
#include <memory>
#include "audiooutput.h"
#include "audiomixer.h"
#include "decodestream.h"
#include "soundplayer.h"

#include <type_traits>
#include <utility>

class FakeAudioOutput final : public AudioOutput
{
public:
    void setStateChangedHandler(StateChangedHandler handler) override { m_handler = std::move(handler); }

    void setAvailabilityChangedHandler(AvailabilityChangedHandler handler) override
    {
        m_availabilityHandler = std::move(handler);
    }

    bool isAvailable() const override { return m_available; }

    QtAudio::State state() const override { return m_state; }

    QAudio::Error error() const override { return m_error; }

    void start(QIODevice *source) override
    {
        m_source = source;
        ++m_startCount;
        setState(QtAudio::ActiveState);
    }

    void stop() override
    {
        m_source = nullptr;
        setState(QtAudio::IdleState);
    }

    void suspend() override { setState(QtAudio::SuspendedState); }

    void resume() override { setState(QtAudio::ActiveState); }

    int startCount() const { return m_startCount; }

    QByteArray consumeAvailable() { return m_source ? m_source->readAll() : QByteArray {}; }

    void setError(QAudio::Error error) { m_error = error; }

    void simulateState(QtAudio::State state) { setState(state); }

    void simulateAvailability(bool available)
    {
        if (m_available == available)
            return;
        m_available = available;
        if (m_availabilityHandler)
            m_availabilityHandler(available);
    }

private:
    void setState(QtAudio::State state)
    {
        m_state = state;
        if (m_handler)
            m_handler(state);
    }

    StateChangedHandler m_handler;
    AvailabilityChangedHandler m_availabilityHandler;
    QIODevice *m_source { nullptr };
    QtAudio::State m_state { QtAudio::IdleState };
    QAudio::Error m_error { QAudio::NoError };
    bool m_available { true };
    int m_startCount { 0 };
};

class SeekFailingBuffer final : public QBuffer
{
public:
    using QBuffer::QBuffer;

    bool seek(qint64 position) override
    {
        if (position > 0)
            return false;
        return QBuffer::seek(position);
    }
};

class ShortReadBuffer final : public QBuffer
{
public:
    using QBuffer::QBuffer;

    void shortReadOnce() { m_shortReadOnce = true; }

protected:
    qint64 readData(char *data, qint64 maxSize) override
    {
        if (m_shortReadOnce)
        {
            m_shortReadOnce = false;
            return QBuffer::readData(data, maxSize / 2);
        }
        return QBuffer::readData(data, maxSize);
    }

private:
    bool m_shortReadOnce { false };
};

class AudioTests final : public QObject
{
    Q_OBJECT
private:
    static QByteArray pcm(std::initializer_list<qint16> samples)
    {
        QByteArray result(static_cast<qsizetype>(samples.size() * sizeof(qint16)), '\0');
        qsizetype offset = 0;
        for (qint16 sample : samples)
        {
            std::memcpy(result.data() + offset, &sample, sizeof(sample));
            offset += sizeof(sample);
        }
        return result;
    }

    static qint16 sampleAt(const QByteArray &data, qsizetype index)
    {
        qint16 sample = 0;
        std::memcpy(&sample, data.constData() + index * sizeof(qint16), sizeof(sample));
        return sample;
    }

    static std::unique_ptr<QTemporaryFile> makeWaveFile(int durationMs)
    {
        constexpr quint32 sampleRate = 44100;
        constexpr quint16 channels = 2;
        constexpr quint16 bitsPerSample = 16;
        constexpr quint32 bytesPerFrame = channels * bitsPerSample / 8;
        const quint32 dataSize = static_cast<quint32>(quint64(sampleRate) * bytesPerFrame * quint64(durationMs) / 1000);
        auto file = std::make_unique<QTemporaryFile>();
        if (!file->open())
            return {};
        QDataStream stream(file.get());
        stream.setByteOrder(QDataStream::LittleEndian);
        stream.writeRawData("RIFF", 4);
        stream << quint32(36 + dataSize);
        stream.writeRawData("WAVEfmt ", 8);
        stream << quint32(16) << quint16(1) << channels << sampleRate << quint32(sampleRate * bytesPerFrame)
               << quint16(bytesPerFrame) << bitsPerSample;
        stream.writeRawData("data", 4);
        stream << dataSize;
        if (stream.status() != QDataStream::Ok)
            return {};
        if (file->write(QByteArray(static_cast<qsizetype>(dataSize), '\0')) != static_cast<qint64>(dataSize)
            || !file->flush())
            return {};
        return file;
    }

    static QAudioFormat pcmFormat()
    {
        QAudioFormat format;
        format.setSampleRate(44100);
        format.setChannelCount(2);
        format.setSampleFormat(QAudioFormat::Int16);
        return format;
    }

private slots:

    void waitsUntilBothActiveTracksHaveData()
    {
        QBuffer track1, track2;
        track1.setData(pcm({ 100, 100, 100, 100 }));
        track2.setData({});
        QVERIFY(track1.open(QIODevice::ReadOnly));
        QVERIFY(track2.open(QIODevice::ReadOnly));
        AudioMixer mixer;
        mixer.setTracks(&track1, &track2);
        mixer.setTrackFinished(false, false);
        QCOMPARE(mixer.bytesAvailable(), qint64(0));
        char output[8] {};
        QCOMPARE(mixer.read(output, sizeof(output)), qint64(0));
        track2.close();
        track2.setData(pcm({ 200, 200, 200, 200 }));
        QVERIFY(track2.open(QIODevice::ReadOnly));
        QCOMPARE(mixer.read(output, sizeof(output)), qint64(sizeof(output)));
        const QByteArray mixed(output, sizeof(output));
        QCOMPARE(sampleAt(mixed, 0), qint16(300));
        QCOMPARE(sampleAt(mixed, 1), qint16(300));
        QCOMPARE(sampleAt(mixed, 2), qint16(300));
        QCOMPARE(sampleAt(mixed, 3), qint16(300));
    }

    void drainsFinishedTrackThenContinuesWithSilence()
    {
        QBuffer shorter, longer;
        shorter.setData(pcm({ 100, 100, 100, 100 }));
        longer.setData(pcm({ 200, 200, 200, 200, 200, 200, 200, 200 }));
        QVERIFY(shorter.open(QIODevice::ReadOnly));
        QVERIFY(longer.open(QIODevice::ReadOnly));
        AudioMixer mixer;
        mixer.setTracks(&shorter, &longer);
        mixer.setTrackFinished(true, false);
        char first[8] {};
        QCOMPARE(mixer.read(first, sizeof(first)), qint64(sizeof(first)));
        QCOMPARE(sampleAt(QByteArray(first, sizeof(first)), 0), qint16(300));
        char second[8] {};
        QCOMPARE(mixer.read(second, sizeof(second)), qint64(sizeof(second)));
        const QByteArray tail(second, sizeof(second));
        QCOMPARE(sampleAt(tail, 0), qint16(200));
        QCOMPARE(sampleAt(tail, 1), qint16(200));
        QCOMPARE(sampleAt(tail, 2), qint16(200));
        QCOMPARE(sampleAt(tail, 3), qint16(200));
    }

    void supportsTrackTwoOnly()
    {
        QBuffer track2;
        track2.setData(pcm({ -50, 50, -100, 100 }));
        QVERIFY(track2.open(QIODevice::ReadOnly));
        AudioMixer mixer;
        mixer.setTracks(nullptr, &track2);
        mixer.setTrackFinished(true, false);
        char output[8] {};
        QCOMPARE(mixer.read(output, sizeof(output)), qint64(sizeof(output)));
        const QByteArray result(output, sizeof(output));
        QCOMPARE(sampleAt(result, 0), qint16(-50));
        QCOMPARE(sampleAt(result, 1), qint16(50));
        QCOMPARE(sampleAt(result, 2), qint16(-100));
        QCOMPARE(sampleAt(result, 3), qint16(100));
    }

    void appliesVolumeMuteAndChannelRouting()
    {
        QBuffer first, second;
        first.setData(pcm({ 1000, 1000, 1000, 1000 }));
        second.setData(pcm({ 2000, 2000, 2000, 2000 }));
        QVERIFY(first.open(QIODevice::ReadOnly));
        QVERIFY(second.open(QIODevice::ReadOnly));
        AudioMixer mixer;
        mixer.setTracks(&first, &second);
        mixer.setTrackFinished(false, false);
        mixer.setTrack1Settings(0.5f, true, false, false);
        mixer.setTrack2Settings(1.0f, true, true, true);
        char output[8] {};
        QCOMPARE(mixer.read(output, sizeof(output)), qint64(sizeof(output)));
        const QByteArray result(output, sizeof(output));
        QCOMPARE(sampleAt(result, 0), qint16(500));
        QCOMPARE(sampleAt(result, 1), qint16(0));
        QCOMPARE(sampleAt(result, 2), qint16(500));
        QCOMPARE(sampleAt(result, 3), qint16(0));
    }

    void dualMonoRoutesIndependentChannelsAndPreservesStereoTrack()
    {
        QBuffer first, second;
        first.setData(pcm({ 100, -100, 100, -100, 100, -100, 100, -100 }));
        second.setData(pcm({ 2000, 4000, 2000, 4000, 2000, 4000, 2000, 4000 }));
        QVERIFY(first.open(QIODevice::ReadOnly));
        QVERIFY(second.open(QIODevice::ReadOnly));
        AudioMixer mixer;
        mixer.setTracks(&first, &second);

        TrackMixSettings settings;
        settings.mode = TrackMixMode::DualMono;
        settings.leftVolume = 0.5f;
        settings.rightVolume = 0.125f;
        mixer.setTrack2Settings(0.0f, false, false, true, settings);
        QCOMPARE(mixer.read(4), pcm({ 850, 650 }));

        settings.leftMuted = true;
        mixer.setTrack2Settings(0.0f, false, false, true, settings);
        QCOMPARE(mixer.read(4), pcm({ 350, 150 }));

        settings.leftMuted = false;
        settings.rightMuted = true;
        mixer.setTrack2Settings(0.0f, false, false, true, settings);
        QCOMPARE(mixer.read(4), pcm({ 600, 400 }));

        settings.mode = TrackMixMode::Stereo;
        mixer.setTrack2Settings(0.5f, true, false, false, settings);
        QCOMPARE(mixer.read(4), pcm({ 1100, -100 }));
        QCOMPARE(first.pos(), qint64(16));
        QCOMPARE(second.pos(), qint64(16));
    }

    void bothTracksCanSwitchMonitoringModesIndependently()
    {
        QBuffer first, second;
        first.setData(pcm({ 2000, -4000, 2000, -4000, 2000, -4000, 2000, -4000 }));
        second.setData(pcm({ 3000, 1000, 3000, 1000, 3000, 1000, 3000, 1000 }));
        QVERIFY(first.open(QIODevice::ReadOnly));
        QVERIFY(second.open(QIODevice::ReadOnly));
        AudioMixer mixer;
        mixer.setTracks(&first, &second);

        TrackMixSettings firstMode;
        firstMode.mode = TrackMixMode::DualMono;
        firstMode.leftVolume = 0.5f;
        firstMode.rightMuted = true;
        mixer.setTrack1Settings(0.0f, false, false, true, firstMode);
        QCOMPARE(mixer.read(4), pcm({ 3500, 1500 }));

        TrackMixSettings secondMode;
        secondMode.mode = TrackMixMode::DualMono;
        secondMode.leftMuted = true;
        mixer.setTrack2Settings(1.0f, true, true, false, secondMode);
        QCOMPARE(mixer.read(4), pcm({ 1000, 1000 }));

        firstMode.leftMuted = true;
        firstMode.rightMuted = false;
        firstMode.rightVolume = 0.25f;
        mixer.setTrack1Settings(1.0f, true, true, false, firstMode);
        QCOMPARE(mixer.read(4), pcm({ 0, 0 }));

        mixer.setTrack1Settings(0.5f, true, true, false);
        QCOMPARE(mixer.read(4), pcm({ 1500, -1500 }));
        QCOMPARE(first.pos(), qint64(16));
        QCOMPARE(second.pos(), qint64(16));
    }

    void dualMonoReservesHeadroomAndClipsOnlyFinalMix()
    {
        QBuffer first, second;
        first.setData(pcm({ 1000, 0, -1000, 0 }));
        second.setData(pcm({ 32767, 32767, -32768, -32768 }));
        QVERIFY(first.open(QIODevice::ReadOnly));
        QVERIFY(second.open(QIODevice::ReadOnly));
        AudioMixer mixer;
        mixer.setTracks(&first, &second);
        TrackMixSettings settings;
        settings.mode = TrackMixMode::DualMono;
        mixer.setTrack2Settings(1.0f, true, true, false, settings);
        QCOMPARE(mixer.read(8), pcm({ 32767, 32767, -32768, -32768 }));
    }

    void dualMonoHandlesInvalidGainsAndTrackTwoOnly()
    {
        QBuffer second;
        second.setData(pcm({ 2000, 4000, -2000, -4000 }));
        QVERIFY(second.open(QIODevice::ReadOnly));
        AudioMixer mixer;
        mixer.setTracks(nullptr, &second);
        TrackMixSettings settings;
        settings.mode = TrackMixMode::DualMono;
        settings.leftVolume = std::numeric_limits<float>::quiet_NaN();
        settings.rightVolume = 2.0f;
        mixer.setTrack2Settings(1.0f, true, true, false, settings);
        QCOMPARE(mixer.read(4), pcm({ 2000, 2000 }));
        settings.rightMuted = true;
        mixer.setTrack2Settings(1.0f, true, true, false, settings);
        QCOMPARE(mixer.read(4), pcm({ 0, 0 }));
    }

    void seekUpdatesBothStreamsAndPosition()
    {
        const QByteArray samples(50000, '\0');
        QBuffer first, second;
        first.setData(samples);
        second.setData(samples);
        QVERIFY(first.open(QIODevice::ReadOnly));
        QVERIFY(second.open(QIODevice::ReadOnly));
        AudioMixer mixer;
        mixer.setTracks(&first, &second);
        QSignalSpy positionSpy(&mixer, &AudioMixer::positionUpdated);
        QVERIFY(positionSpy.isValid());
        QVERIFY(mixer.seekToPosition(100));
        QCOMPARE(first.pos(), qint64(44100 * 4 / 10));
        QCOMPARE(second.pos(), qint64(44100 * 4 / 10));
        QCOMPARE(mixer.position(), qint64(100));
        QVERIFY(positionSpy.count() >= 1);
        QCOMPARE(positionSpy.last().at(0).toLongLong(), qint64(100));
    }

    void failedSecondTrackSeekRollsBackFirstTrack()
    {
        const QByteArray samples(50000, '\0');
        QBuffer first;
        SeekFailingBuffer second;
        first.setData(samples);
        second.setData(samples);
        QVERIFY(first.open(QIODevice::ReadOnly));
        QVERIFY(second.open(QIODevice::ReadOnly));

        AudioMixer mixer;
        mixer.setTracks(&first, &second);
        QSignalSpy positionSpy(&mixer, &AudioMixer::positionUpdated);
        QVERIFY(positionSpy.isValid());

        QVERIFY(!mixer.seekToPosition(100));
        QCOMPARE(first.pos(), qint64(0));
        QCOMPARE(second.pos(), qint64(0));
        QCOMPARE(mixer.position(), qint64(0));
        QCOMPARE(positionSpy.count(), 0);
    }

    void partialSecondTrackReadRollsBackBothCursors()
    {
        const QByteArray samples = pcm({ 100, 100, 100, 100 });
        QBuffer first;
        ShortReadBuffer second;
        first.setData(samples);
        second.setData(samples);
        QVERIFY(first.open(QIODevice::ReadOnly | QIODevice::Unbuffered));
        QVERIFY(second.open(QIODevice::ReadOnly | QIODevice::Unbuffered));

        AudioMixer mixer;
        mixer.setTracks(&first, &second);
        mixer.setTrackFinished(true, true);
        QSignalSpy positionSpy(&mixer, &AudioMixer::positionUpdated);
        QVERIFY(positionSpy.isValid());

        second.shortReadOnce();
        char output[8] {};
        QCOMPARE(mixer.read(output, sizeof(output)), qint64(0));
        QCOMPARE(first.pos(), qint64(0));
        QCOMPARE(second.pos(), qint64(0));
        QCOMPARE(mixer.position(), qint64(0));
        QCOMPARE(positionSpy.count(), 0);

        QCOMPARE(mixer.read(output, sizeof(output)), qint64(sizeof(output)));
        QCOMPARE(first.pos(), qint64(sizeof(output)));
        QCOMPARE(second.pos(), qint64(sizeof(output)));
        QCOMPARE(first.bytesAvailable(), qint64(samples.size() - sizeof(output)));
        QCOMPARE(second.bytesAvailable(), qint64(samples.size() - sizeof(output)));
        QCOMPARE(mixer.position(), qint64(0));
        QCOMPARE(positionSpy.count(), 1);
        QCOMPARE(sampleAt(QByteArray(output, sizeof(output)), 0), qint16(200));
    }

    void mixerClampsInvalidTrackVolumes()
    {
        const QList<QPair<float, qint16>> cases { { 2.0f, 1000 },
                                                  { -1.0f, 0 },
                                                  { std::numeric_limits<float>::quiet_NaN(), 0 },
                                                  { std::numeric_limits<float>::infinity(), 0 } };
        for (const auto &testCase : cases)
        {
            QBuffer track;
            track.setData(pcm({ 1000, 1000 }));
            QVERIFY(track.open(QIODevice::ReadOnly | QIODevice::Unbuffered));
            AudioMixer mixer;
            mixer.setTracks(&track, nullptr);
            mixer.setTrack1Settings(testCase.first, true, true, false);
            char output[4] {};
            QCOMPARE(mixer.read(output, sizeof(output)), qint64(sizeof(output)));
            QCOMPARE(sampleAt(QByteArray(output, sizeof(output)), 0), testCase.second);
            QCOMPARE(sampleAt(QByteArray(output, sizeof(output)), 1), testCase.second);
        }
    }

    void mixerRejectsInvalidSeekWithoutMovingSources()
    {
        const QByteArray samples(50000, '\0');
        QBuffer first, second;
        first.setData(samples);
        second.setData(samples);
        QVERIFY(first.open(QIODevice::ReadOnly));
        QVERIFY(second.open(QIODevice::ReadOnly));
        AudioMixer mixer;
        mixer.setTracks(&first, &second);
        QSignalSpy positionSpy(&mixer, &AudioMixer::positionUpdated);
        QVERIFY(positionSpy.isValid());

        QVERIFY(!mixer.seekToPosition(-1));
        QVERIFY(!mixer.seekToPosition(std::numeric_limits<qint64>::max()));
        QCOMPARE(first.pos(), qint64(0));
        QCOMPARE(second.pos(), qint64(0));
        QCOMPARE(mixer.position(), qint64(0));
        QCOMPARE(positionSpy.count(), 0);
    }

    void reportsConsumedPlaybackPosition()
    {
        const QByteArray samples(176400, '\0');
        QBuffer first, second;
        first.setData(samples);
        second.setData(samples);
        QVERIFY(first.open(QIODevice::ReadOnly));
        QVERIFY(second.open(QIODevice::ReadOnly));
        AudioMixer mixer;
        mixer.setTracks(&first, &second);
        QSignalSpy positionSpy(&mixer, &AudioMixer::positionUpdated);
        QVERIFY(positionSpy.isValid());
        QByteArray output(samples.size(), '\0');
        QCOMPARE(mixer.read(output.data(), output.size()), qint64(output.size()));
        QCOMPARE(mixer.position(), qint64(1000));
        QVERIFY(positionSpy.count() >= 1);
        QCOMPARE(positionSpy.last().at(0).toLongLong(), qint64(1000));
    }

    void clipsMixedSamplesToSigned16BitRange()
    {
        QBuffer first, second;
        first.setData(pcm({ 30000, -30000, 30000, -30000 }));
        second.setData(pcm({ 30000, -30000, 30000, -30000 }));
        QVERIFY(first.open(QIODevice::ReadOnly));
        QVERIFY(second.open(QIODevice::ReadOnly));

        AudioMixer mixer;
        mixer.setTracks(&first, &second);
        mixer.setTrackFinished(true, true);
        char output[8] {};
        QCOMPARE(mixer.read(output, sizeof(output)), qint64(sizeof(output)));
        const QByteArray mixed(output, sizeof(output));
        QCOMPARE(sampleAt(mixed, 0), std::numeric_limits<qint16>::max());
        QCOMPARE(sampleAt(mixed, 1), std::numeric_limits<qint16>::min());
        QCOMPARE(sampleAt(mixed, 2), std::numeric_limits<qint16>::max());
        QCOMPARE(sampleAt(mixed, 3), std::numeric_limits<qint16>::min());
    }

    void mixerNeverConsumesPartialStereoFrames()
    {
        QBuffer track;
        track.setData(pcm({ 1234, -1234, 5678, -5678 }));
        QVERIFY(track.open(QIODevice::ReadOnly));

        AudioMixer mixer;
        mixer.setTracks(&track, nullptr);
        mixer.setTrackFinished(false, true);
        char partialFrame[3] {};
        QCOMPARE(mixer.read(partialFrame, sizeof(partialFrame)), qint64(0));
        QCOMPARE(track.pos(), qint64(0));

        char frame[4] {};
        QCOMPARE(mixer.read(frame, sizeof(frame)), qint64(sizeof(frame)));
        QCOMPARE(track.pos(), qint64(sizeof(frame)));
    }

    void pcmSpoolIsLimitedToOneHourPerTrack() { QCOMPARE(DecodeStream::MaxPcmBytes, qint64(635040000)); }

    void decodeStreamEnforcesPcmSpoolLimit()
    {
        const qint64 limit = DecodeStream::MaxPcmBytes;
        QVERIFY(DecodeStream::canAppendPcmBytes(0, limit));
        QVERIFY(DecodeStream::canAppendPcmBytes(limit - 1, 1));
        QVERIFY(DecodeStream::canAppendPcmBytes(limit, 0));
        QVERIFY(!DecodeStream::canAppendPcmBytes(limit, 1));
        QVERIFY(!DecodeStream::canAppendPcmBytes(limit + 1, 0));
        QVERIFY(!DecodeStream::canAppendPcmBytes(-1, 1));
        QVERIFY(!DecodeStream::canAppendPcmBytes(0, -1));
        QVERIFY(!DecodeStream::canAppendPcmBytes(std::numeric_limits<qint64>::max(), 1));
    }

    void decodeStreamTracksDeferredDecoderAndSourceDestruction()
    {
        auto wave = makeWaveFile(250);
        QVERIFY(wave);

        DecodeStream decoder;
        decoder.setFormat(pcmFormat());
        QVERIFY(decoder.open(wave->fileName()));

        static_assert(std::is_same_v<decltype(decoder.m_decoder), QPointer<QAudioDecoder>>);
        static_assert(std::is_same_v<decltype(decoder.m_sourceFile), QPointer<QFile>>);
        QPointer<QAudioDecoder> decoderObject = decoder.m_decoder;
        QPointer<QFile> sourceObject = decoder.m_sourceFile;
        QVERIFY(decoderObject);
        QVERIFY(sourceObject);
        QCOMPARE(sourceObject->parent(), decoderObject.data());

        decoder.close();
        QVERIFY(decoderObject);
        QVERIFY(sourceObject);

        QTRY_VERIFY_WITH_TIMEOUT(decoderObject.isNull(), 5000);
        QVERIFY(sourceObject.isNull());
    }

    void decodeStreamRemovesTemporarySpoolOnClose()
    {
        auto wave = makeWaveFile(250);
        QVERIFY(wave);
        DecodeStream decoder;
        decoder.setFormat(pcmFormat());
        QVERIFY(decoder.open(wave->fileName()));
        QTRY_VERIFY_WITH_TIMEOUT(decoder.size() > 0, 5000);

        QVERIFY(decoder.m_pcmFile);
        const QString spoolPath = decoder.m_pcmFile->fileName();
        QVERIFY(QFileInfo::exists(spoolPath));

        decoder.close();
        QVERIFY(!QFileInfo::exists(spoolPath));
        QCOMPARE(decoder.size(), qint64(0));
        QCOMPARE(decoder.bytesAvailable(), qint64(0));
    }

    void missingSourceFailsWithoutOpeningStream()
    {
        DecodeStream decoder;
        decoder.setFormat(pcmFormat());
        QVERIFY(!decoder.open(QStringLiteral("/path/that/does/not/exist.wav")));
        QVERIFY(!decoder.isOpen());
        QVERIFY(decoder.isDecodingFinished());
    }

    void decodeStreamRejectsUnsupportedOpenModes()
    {
        auto wave = makeWaveFile(100);
        QVERIFY(wave);
        DecodeStream decoder;
        decoder.setFormat(pcmFormat());

        QVERIFY(!decoder.open(wave->fileName(), QIODevice::WriteOnly));
        QVERIFY(!decoder.isOpen());
        QVERIFY(decoder.isDecodingFinished());
        QVERIFY(!decoder.open(wave->fileName(), QIODevice::ReadWrite));
        QVERIFY(!decoder.isOpen());
        QVERIFY(decoder.isDecodingFinished());
    }

    void decodeStreamKeepsSpoolCursorAlignedWithConsumedBytes()
    {
        auto wave = makeWaveFile(250);
        QVERIFY(wave);

        DecodeStream decoder;
        decoder.setFormat(pcmFormat());
        QVERIFY(decoder.open(wave->fileName()));
        QTRY_VERIFY_WITH_TIMEOUT(decoder.isDecodingFinished(), 5000);

        const qint64 decodedSize = decoder.size();
        QVERIFY(decodedSize > 4);
        QCOMPARE(decoder.bytesAvailable(), decodedSize);

        char frame[4] {};
        QCOMPARE(decoder.read(frame, sizeof(frame)), qint64(sizeof(frame)));
        QCOMPARE(decoder.pos(), qint64(sizeof(frame)));
        QCOMPARE(decoder.bytesAvailable(), decodedSize - sizeof(frame));

        QVERIFY(decoder.seek(0));
        QCOMPARE(decoder.pos(), qint64(0));
        QCOMPARE(decoder.bytesAvailable(), decodedSize);
    }

    void decodeStreamCanSeekAheadOfDecodedData()
    {
        auto wave = makeWaveFile(30000);
        QVERIFY(wave);

        DecodeStream decoder;
        decoder.setFormat(pcmFormat());
        QVERIFY(decoder.open(wave->fileName()));
        QVERIFY(!decoder.isDecodingFinished());

        constexpr qint64 targetByte = 44100LL * 4 * 10;
        QVERIFY(decoder.seek(targetByte));
        QCOMPARE(decoder.pos(), targetByte);

        QTRY_VERIFY_WITH_TIMEOUT(decoder.size() >= targetByte + 4, 10000);
        QCOMPARE(decoder.bytesAvailable(), decoder.size() - targetByte);

        char frame[4] {};
        QCOMPARE(decoder.read(frame, sizeof(frame)), qint64(sizeof(frame)));
        QCOMPARE(decoder.pos(), targetByte + sizeof(frame));

        QTRY_VERIFY_WITH_TIMEOUT(decoder.isDecodingFinished(), 10000);
        QCOMPARE(decoder.bytesAvailable(), decoder.size() - targetByte - sizeof(frame));
    }

    void stopDuringDecodeAndRestartIgnoresOldSession()
    {
        auto longWave = makeWaveFile(30000);
        auto shortWave = makeWaveFile(250);
        QVERIFY(longWave);
        QVERIFY(shortWave);
        DecodeStream decoder;
        decoder.setFormat(pcmFormat());
        QSignalSpy finishedSpy(&decoder, &DecodeStream::decodingFinished);
        QSignalSpy errorSpy(&decoder, &DecodeStream::errorOccurred);
        QVERIFY(finishedSpy.isValid());
        QVERIFY(errorSpy.isValid());
        QVERIFY(decoder.open(longWave->fileName()));
        decoder.close();
        QTest::qWait(100);
        QCOMPARE(finishedSpy.count(), 0);
        QCOMPARE(errorSpy.count(), 0);
        QVERIFY(!decoder.isOpen());
        QVERIFY(decoder.open(shortWave->fileName()));
        QTRY_VERIFY_WITH_TIMEOUT(finishedSpy.count() == 1 || errorSpy.count() > 0, 5000);
        QCOMPARE(errorSpy.count(), 0);
        QCOMPARE(finishedSpy.count(), 1);
        QVERIFY(decoder.isDecodingFinished());
    }

    void decoderFailureIsNotReportedAsSuccessfulCompletion()
    {
        QTemporaryFile invalidSource;
        QVERIFY(invalidSource.open());
        QVERIFY(invalidSource.write("not an audio file") > 0);
        QVERIFY(invalidSource.flush());
        DecodeStream decoder;
        decoder.setFormat(pcmFormat());
        QSignalSpy finishedSpy(&decoder, &DecodeStream::decodingFinished);
        QSignalSpy errorSpy(&decoder, &DecodeStream::errorOccurred);
        QVERIFY(decoder.open(invalidSource.fileName()));
        QTRY_VERIFY_WITH_TIMEOUT(errorSpy.count() > 0, 5000);
        QCOMPARE(finishedSpy.count(), 0);
        QVERIFY(decoder.isDecodingFinished());
    }

    void soundPlayerRejectsInvalidPlaybackModes()
    {
        auto wave = makeWaveFile(250);
        QVERIFY(wave);
        auto output = std::make_unique<FakeAudioOutput>();
        auto *fake = output.get();
        SoundPlayer player(std::move(output));

        QVERIFY(!player.play(SoundPlayer::Idle, wave->fileName()));
        QVERIFY(!player.play(static_cast<SoundPlayer::State>(99), wave->fileName()));
        QCOMPARE(player.state(), SoundPlayer::Idle);
        QCOMPARE(fake->startCount(), 0);
    }

    void soundPlayerSupportsDistinctLibraryPlaybackState()
    {
        auto track1 = makeWaveFile(30000);
        auto track2 = makeWaveFile(30000);
        QVERIFY(track1);
        QVERIFY(track2);

        auto output = std::make_unique<FakeAudioOutput>();
        auto *fake = output.get();
        SoundPlayer player(std::move(output));

        player.setTracksVolume(SoundPlayer::PlayEgo, 0.2f, 0.3f);
        player.setTracksVolume(SoundPlayer::PlayLibrary, 0.8f, 0.9f);
        player.setTracksEn(SoundPlayer::PlayLibrary, true, false, false, true);
        player.setLibraryMuted(false, true);

        QVERIFY(player.play(SoundPlayer::PlayLibrary, track1->fileName(), track2->fileName()));
        QCOMPARE(player.state(), SoundPlayer::PlayLibrary);
        QTRY_VERIFY_WITH_TIMEOUT(fake->startCount() > 0, 5000);

        player.pauseResume();
        QVERIFY(player.isPaused());
        QCOMPARE(player.state(), SoundPlayer::PlayLibrary);

        player.pauseResume();
        QVERIFY(!player.isPaused());
        QCOMPARE(player.state(), SoundPlayer::PlayLibrary);

        player.stop();
        QCOMPARE(player.state(), SoundPlayer::Idle);
    }

    void soundPlayerCanSeekBothTracksBeforeDecoderProducesPcm()
    {
        auto track1 = makeWaveFile(30000);
        auto track2 = makeWaveFile(30000);
        QVERIFY(track1);
        QVERIFY(track2);

        auto output = std::make_unique<FakeAudioOutput>();
        auto *fake = output.get();
        SoundPlayer player(std::move(output));
        QSignalSpy positionSpy(&player, &SoundPlayer::positionUpdated);
        QVERIFY(positionSpy.isValid());

        QVERIFY(player.play(SoundPlayer::PlayEgo, track1->fileName(), track2->fileName()));
        player.setPlayPosition(10000);

        QVERIFY(positionSpy.count() > 0);
        QCOMPARE(positionSpy.last().at(0).toLongLong(), qint64(10000));
        QTRY_VERIFY_WITH_TIMEOUT(fake->startCount() > 0, 10000);
        player.stop();
    }

    void soundPlayerSupportsTrackTwoWithoutTrackOne()
    {
        auto wave = makeWaveFile(250);
        QVERIFY(wave);
        auto output = std::make_unique<FakeAudioOutput>();
        auto *fake = output.get();
        SoundPlayer player(std::move(output));
        QSignalSpy errors(&player, &SoundPlayer::errorOccurred);
        QVERIFY(errors.isValid());

        QVERIFY(player.play(SoundPlayer::PlayEgo, {}, wave->fileName()));
        QTRY_VERIFY_WITH_TIMEOUT(fake->startCount() > 0, 5000);
        QCOMPARE(player.state(), SoundPlayer::PlayEgo);
        QCOMPARE(errors.count(), 0);
        player.stop();
    }

    void soundPlayerRollsBackWhenSecondTrackCannotBeOpened()
    {
        auto first = makeWaveFile(30000);
        QVERIFY(first);
        const QString missingSecond = first->fileName() + QStringLiteral(".missing");
        auto output = std::make_unique<FakeAudioOutput>();
        auto *fake = output.get();
        SoundPlayer player(std::move(output));
        QSignalSpy errors(&player, &SoundPlayer::errorOccurred);
        QSignalSpy finished(&player, &SoundPlayer::playingFinished);
        QSignalSpy durations(&player, &SoundPlayer::playbackDurationChanged);
        QVERIFY(errors.isValid());
        QVERIFY(finished.isValid());
        QVERIFY(durations.isValid());

        QVERIFY(!player.play(SoundPlayer::PlayEgo, first->fileName(), missingSecond));
        QCOMPARE(player.state(), SoundPlayer::Idle);
        QVERIFY(!player.isPaused());
        QCOMPARE(fake->startCount(), 0);
        QCOMPARE(errors.count(), 0);
        QCOMPARE(finished.count(), 0);
        QCOMPARE(durations.last().at(0).toLongLong(), qint64(0));

        QVERIFY(player.play(SoundPlayer::PlaySd, first->fileName()));
        QTRY_VERIFY_WITH_TIMEOUT(fake->startCount() > 0, 5000);
        QCOMPARE(player.state(), SoundPlayer::PlaySd);
        player.stop();
    }

    void soundPlayerUnexpectedStoppedStateReportsGenericOutputError()
    {
        auto wave = makeWaveFile(30000);
        QVERIFY(wave);
        auto output = std::make_unique<FakeAudioOutput>();
        auto *fake = output.get();
        SoundPlayer player(std::move(output));
        QSignalSpy errors(&player, &SoundPlayer::errorOccurred);
        QVERIFY(errors.isValid());

        QVERIFY(player.play(SoundPlayer::PlaySd, wave->fileName()));
        QTRY_VERIFY_WITH_TIMEOUT(fake->startCount() > 0, 5000);
        fake->setError(QAudio::IOError);
        fake->simulateState(QtAudio::StoppedState);

        QCOMPARE(player.state(), SoundPlayer::Idle);
        QCOMPARE(errors.count(), 1);
        QCOMPARE(errors.first().first().toString(), QStringLiteral("Audio output failed."));
    }

    void soundPlayerStartsOutputAfterDecodedDataArrives()
    {
        auto wave = makeWaveFile(250);
        QVERIFY(wave);
        auto output = std::make_unique<FakeAudioOutput>();
        auto *fake = output.get();
        SoundPlayer player(std::move(output));
        QSignalSpy errors(&player, &SoundPlayer::errorOccurred);
        QVERIFY(errors.isValid());
        QVERIFY(player.play(SoundPlayer::PlaySd, wave->fileName()));
        QCOMPARE(player.state(), SoundPlayer::PlaySd);
        QTRY_VERIFY_WITH_TIMEOUT(fake->startCount() > 0, 5000);
        QCOMPARE(errors.count(), 0);
        player.stop();
    }

    void soundPlayerPauseBeforeDataPreventsOutputStart()
    {
        auto wave = makeWaveFile(30000);
        QVERIFY(wave);
        auto output = std::make_unique<FakeAudioOutput>();
        auto *fake = output.get();
        SoundPlayer player(std::move(output));
        QSignalSpy duration(&player, &SoundPlayer::track1DurationChanged);
        QVERIFY(duration.isValid());
        QVERIFY(player.play(SoundPlayer::PlaySd, wave->fileName()));
        player.pauseResume();
        QVERIFY(player.isPaused());
        QTRY_VERIFY_WITH_TIMEOUT(duration.count() > 0 && duration.last().at(0).toLongLong() > 0, 5000);
        QTest::qWait(100);
        QCOMPARE(fake->startCount(), 0);
        player.pauseResume();
        QVERIFY(!player.isPaused());
        QTRY_VERIFY_WITH_TIMEOUT(fake->startCount() > 0, 5000);
        player.stop();
    }

    void soundPlayerPauseAndResumeControlsOutput()
    {
        auto wave = makeWaveFile(30000);
        QVERIFY(wave);
        auto output = std::make_unique<FakeAudioOutput>();
        auto *fake = output.get();
        SoundPlayer player(std::move(output));
        QVERIFY(player.play(SoundPlayer::PlaySd, wave->fileName()));
        QTRY_VERIFY_WITH_TIMEOUT(fake->startCount() > 0, 5000);
        player.pauseResume();
        QVERIFY(player.isPaused());
        QCOMPARE(fake->state(), QtAudio::SuspendedState);
        player.pauseResume();
        QVERIFY(!player.isPaused());
        QCOMPARE(fake->state(), QtAudio::ActiveState);
        player.stop();
    }

    void soundPlayerCanStopAndRestartWithAnotherSource()
    {
        auto first = makeWaveFile(30000);
        auto second = makeWaveFile(250);
        QVERIFY(first);
        QVERIFY(second);
        auto output = std::make_unique<FakeAudioOutput>();
        auto *fake = output.get();
        SoundPlayer player(std::move(output));
        QSignalSpy errors(&player, &SoundPlayer::errorOccurred);
        QVERIFY(errors.isValid());
        QVERIFY(player.play(SoundPlayer::PlaySd, first->fileName()));
        QTRY_VERIFY_WITH_TIMEOUT(fake->startCount() > 0, 5000);
        player.stop();
        QCOMPARE(player.state(), SoundPlayer::Idle);
        QVERIFY(player.play(SoundPlayer::PlayEgo, second->fileName()));
        QTRY_VERIFY_WITH_TIMEOUT(fake->startCount() >= 2, 5000);
        QCOMPARE(player.state(), SoundPlayer::PlayEgo);
        QCOMPARE(errors.count(), 0);
        player.stop();
    }

    void soundPlayerOutputErrorStopsPlayback()
    {
        auto wave = makeWaveFile(30000);
        QVERIFY(wave);
        auto output = std::make_unique<FakeAudioOutput>();
        auto *fake = output.get();
        SoundPlayer player(std::move(output));
        QSignalSpy errors(&player, &SoundPlayer::errorOccurred);
        QVERIFY(errors.isValid());
        QVERIFY(player.play(SoundPlayer::PlaySd, wave->fileName()));
        QTRY_VERIFY_WITH_TIMEOUT(fake->startCount() > 0, 5000);
        fake->setError(QAudio::OpenError);
        fake->simulateState(QtAudio::StoppedState);
        QCOMPARE(player.state(), SoundPlayer::Idle);
        QCOMPARE(errors.count(), 1);
    }

    void soundPlayerDecoderErrorStopsPlayback()
    {
        QTemporaryFile invalidSource;
        QVERIFY(invalidSource.open());
        QVERIFY(invalidSource.write("not an audio file") > 0);
        QVERIFY(invalidSource.flush());

        auto output = std::make_unique<FakeAudioOutput>();
        SoundPlayer player(std::move(output));
        QSignalSpy errors(&player, &SoundPlayer::errorOccurred);
        QSignalSpy finished(&player, &SoundPlayer::playingFinished);
        QVERIFY(errors.isValid());
        QVERIFY(finished.isValid());

        QVERIFY(player.play(SoundPlayer::PlaySd, invalidSource.fileName()));
        QTRY_VERIFY_WITH_TIMEOUT(errors.count() > 0, 5000);
        QCOMPARE(player.state(), SoundPlayer::Idle);
        QCOMPARE(errors.count(), 1);
        QCOMPARE(finished.count(), 0);
        QVERIFY(errors.first().first().toString().startsWith(QStringLiteral("Audio decoding failed:")));
    }

    void soundPlayerResumesAfterPauseAndDrainsShortTrack()
    {
        auto wave = makeWaveFile(100);
        QVERIFY(wave);
        auto output = std::make_unique<FakeAudioOutput>();
        auto *fake = output.get();
        SoundPlayer player(std::move(output));
        QSignalSpy finished(&player, &SoundPlayer::playingFinished);
        QVERIFY(finished.isValid());

        QVERIFY(player.play(SoundPlayer::PlaySd, wave->fileName()));
        QTRY_VERIFY_WITH_TIMEOUT(fake->startCount() > 0, 5000);
        player.pauseResume();
        QVERIFY(player.isPaused());
        QTest::qWait(150);
        QCOMPARE(fake->state(), QtAudio::SuspendedState);
        QCOMPARE(finished.count(), 0);

        player.pauseResume();
        QVERIFY(!player.isPaused());
        qint64 consumed = 0;
        QTRY_VERIFY_WITH_TIMEOUT(
                [&]()
                {
                    consumed += fake->consumeAvailable().size();
                    return consumed >= 17640;
                }(),
                5000);
        fake->simulateState(QtAudio::IdleState);
        QTRY_COMPARE_WITH_TIMEOUT(player.state(), SoundPlayer::Idle, 5000);
        QCOMPARE(finished.count(), 1);
    }

    void soundPlayerFinishesAfterOutputBufferIsDrained()
    {
        auto wave = makeWaveFile(100);
        QVERIFY(wave);
        auto output = std::make_unique<FakeAudioOutput>();
        auto *fake = output.get();
        SoundPlayer player(std::move(output));
        QSignalSpy finished(&player, &SoundPlayer::playingFinished);
        QSignalSpy track1Durations(&player, &SoundPlayer::track1DurationChanged);
        QSignalSpy track2Durations(&player, &SoundPlayer::track2DurationChanged);
        QVERIFY(finished.isValid());
        QVERIFY(track1Durations.isValid());
        QVERIFY(track2Durations.isValid());
        QVERIFY(player.play(SoundPlayer::PlaySd, wave->fileName()));
        QTRY_VERIFY_WITH_TIMEOUT(fake->startCount() > 0, 5000);
        QTRY_VERIFY_WITH_TIMEOUT(track1Durations.count() > 1 && track1Durations.last().at(0).toLongLong() > 0, 5000);
        const int track1SignalsBeforeFinish = track1Durations.count();
        const int track2SignalsBeforeFinish = track2Durations.count();
        QByteArray consumed;
        QTRY_VERIFY_WITH_TIMEOUT(
                [&]()
                {
                    consumed += fake->consumeAvailable();
                    return consumed.size() >= 44100 * 4 / 10;
                }(),
                5000);
        QTest::qWait(100);
        fake->simulateState(QtAudio::IdleState);
        QTRY_COMPARE_WITH_TIMEOUT(player.state(), SoundPlayer::Idle, 5000);
        QCOMPARE(finished.count(), 1);
        QCOMPARE(track1Durations.count(), track1SignalsBeforeFinish + 1);
        QCOMPARE(track2Durations.count(), track2SignalsBeforeFinish + 1);
        QCOMPARE(track1Durations.last().at(0).toLongLong(), qint64(0));
        QCOMPARE(track2Durations.last().at(0).toLongLong(), qint64(0));
    }

    void soundPlayerWaitsForOutputAndResumesAfterDeviceAppears()
    {
        auto wave = makeWaveFile(30000);
        QVERIFY(wave);
        auto output = std::make_unique<FakeAudioOutput>();
        auto *fake = output.get();
        fake->simulateAvailability(false);
        SoundPlayer player(std::move(output));
        QSignalSpy positions(&player, &SoundPlayer::positionUpdated);
        QSignalSpy finished(&player, &SoundPlayer::playingFinished);
        QVERIFY(positions.isValid());
        QVERIFY(finished.isValid());
        QVERIFY(player.play(SoundPlayer::PlaySd, wave->fileName()));
        QCOMPARE(player.state(), SoundPlayer::PlaySd);
        QVERIFY(player.isPaused());
        QCOMPARE(fake->startCount(), 0);
        player.setPlayPosition(10000);
        QCOMPARE(positions.last().at(0).toLongLong(), qint64(10000));
        QTest::qWait(100);
        QCOMPARE(player.state(), SoundPlayer::PlaySd);
        QCOMPARE(finished.count(), 0);
        QCOMPARE(fake->startCount(), 0);
        fake->simulateAvailability(true);
        QTRY_VERIFY_WITH_TIMEOUT(fake->startCount() > 0, 5000);
        QVERIFY(!player.isPaused());
        QCOMPARE(player.state(), SoundPlayer::PlaySd);
        player.stop();
    }

    void soundPlayerPreservesPositionAcrossOutputDisconnectionAndReconnect()
    {
        auto wave = makeWaveFile(30000);
        QVERIFY(wave);
        auto output = std::make_unique<FakeAudioOutput>();
        auto *fake = output.get();
        SoundPlayer player(std::move(output));
        QSignalSpy positions(&player, &SoundPlayer::positionUpdated);
        QVERIFY(positions.isValid());
        QVERIFY(player.play(SoundPlayer::PlaySd, wave->fileName()));
        QTRY_VERIFY_WITH_TIMEOUT(fake->startCount() > 0, 5000);
        player.setPlayPosition(12000);
        QCOMPARE(positions.last().at(0).toLongLong(), qint64(12000));
        fake->simulateAvailability(false);
        QVERIFY(player.isPaused());
        QCOMPARE(player.state(), SoundPlayer::PlaySd);
        QCOMPARE(positions.last().at(0).toLongLong(), qint64(12000));
        player.setPlayPosition(18000);
        QCOMPARE(positions.last().at(0).toLongLong(), qint64(18000));
        const int startsBeforeReconnect = fake->startCount();
        fake->simulateAvailability(true);
        QTRY_VERIFY_WITH_TIMEOUT(fake->startCount() > startsBeforeReconnect, 5000);
        QVERIFY(!player.isPaused());
        QCOMPARE(player.state(), SoundPlayer::PlaySd);
        QCOMPARE(positions.last().at(0).toLongLong(), qint64(18000));
        player.stop();
    }

    void soundPlayerKeepsExplicitPauseWhenOutputReturns()
    {
        auto wave = makeWaveFile(30000);
        QVERIFY(wave);
        auto output = std::make_unique<FakeAudioOutput>();
        auto *fake = output.get();
        fake->simulateAvailability(false);
        SoundPlayer player(std::move(output));
        QVERIFY(player.play(SoundPlayer::PlaySd, wave->fileName()));
        player.pauseResume();
        QVERIFY(player.isPaused());

        fake->simulateAvailability(true);
        QTest::qWait(100);
        QVERIFY(player.isPaused());
        QCOMPARE(fake->startCount(), 0);

        player.pauseResume();
        QTRY_VERIFY_WITH_TIMEOUT(fake->startCount() > 0, 5000);
        QVERIFY(!player.isPaused());
        player.stop();
    }

    void soundPlayerCompletesDrainedTrackWhenOutputReturns()
    {
        auto wave = makeWaveFile(100);
        QVERIFY(wave);
        auto output = std::make_unique<FakeAudioOutput>();
        auto *fake = output.get();
        fake->simulateAvailability(false);
        SoundPlayer player(std::move(output));
        QSignalSpy finished(&player, &SoundPlayer::playingFinished);
        QVERIFY(finished.isValid());

        QVERIFY(player.play(SoundPlayer::PlaySd, wave->fileName()));
        player.setPlayPosition(10000);
        QTest::qWait(300);
        QCOMPARE(player.state(), SoundPlayer::PlaySd);
        QCOMPARE(finished.count(), 0);
        QCOMPARE(fake->startCount(), 0);

        fake->simulateAvailability(true);
        QTRY_COMPARE_WITH_TIMEOUT(player.state(), SoundPlayer::Idle, 5000);
        QCOMPARE(finished.count(), 1);
    }
};
QTEST_GUILESS_MAIN(AudioTests)
#include "audio_tests.moc"
