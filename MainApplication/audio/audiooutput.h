#ifndef AUDIOOUTPUT_H
#define AUDIOOUTPUT_H

#include <QAudio>
#include <QAudioFormat>
#include <QAudioDevice>
#include <QAudioSink>
#include <QMediaDevices>
#include <QIODevice>

#include <functional>
#include <memory>

class AudioOutput
{
public:
    using StateChangedHandler = std::function<void(QtAudio::State)>;
    using AvailabilityChangedHandler = std::function<void(bool)>;

    virtual ~AudioOutput() = default;

    // Output lifecycle and device state.
    virtual void setStateChangedHandler(StateChangedHandler handler) = 0;
    virtual void setAvailabilityChangedHandler(AvailabilityChangedHandler handler) { Q_UNUSED(handler); }
    virtual bool isAvailable() const { return true; }
    virtual QtAudio::State state() const = 0;
    virtual QAudio::Error error() const = 0;

    // Stream control.
    virtual void start(QIODevice *source) = 0;
    virtual void stop() = 0;
    virtual void suspend() = 0;
    virtual void resume() = 0;
};

class QAudioSinkOutput final : public AudioOutput
{
public:
    explicit QAudioSinkOutput(const QAudioFormat &format);

    void setStateChangedHandler(StateChangedHandler handler) override;
    void setAvailabilityChangedHandler(AvailabilityChangedHandler handler) override;
    bool isAvailable() const override;
    QtAudio::State state() const override;
    QAudio::Error error() const override;

    void start(QIODevice *source) override;
    void stop() override;
    void suspend() override;
    void resume() override;

private:
    void refreshDevice();

    // Current device and sink.
    QMediaDevices m_mediaDevices;
    QAudioFormat m_format;
    QAudioDevice m_device;
    std::unique_ptr<QAudioSink> m_sink;

    // Availability and observers.
    bool m_available { false };
    StateChangedHandler m_stateChangedHandler;
    AvailabilityChangedHandler m_availabilityChangedHandler;
};

#endif // AUDIOOUTPUT_H
