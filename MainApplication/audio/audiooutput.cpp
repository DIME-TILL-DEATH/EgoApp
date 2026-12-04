#include "audiooutput.h"

#include <utility>

QAudioSinkOutput::QAudioSinkOutput(const QAudioFormat &format)
    : m_format(format)
{
    QObject::connect(&m_mediaDevices, &QMediaDevices::audioOutputsChanged, &m_mediaDevices,
                     [this]() { refreshDevice(); });
    refreshDevice();
}

void QAudioSinkOutput::setStateChangedHandler(StateChangedHandler handler)
{
    m_stateChangedHandler = std::move(handler);
}

void QAudioSinkOutput::setAvailabilityChangedHandler(AvailabilityChangedHandler handler)
{
    m_availabilityChangedHandler = std::move(handler);
}

bool QAudioSinkOutput::isAvailable() const
{
    return m_available && bool(m_sink);
}

QtAudio::State QAudioSinkOutput::state() const
{
    return m_sink ? m_sink->state() : QtAudio::StoppedState;
}

QAudio::Error QAudioSinkOutput::error() const
{
    return m_sink ? m_sink->error() : QAudio::NoError;
}

void QAudioSinkOutput::start(QIODevice *source)
{
    if (m_sink)
        m_sink->start(source);
}

void QAudioSinkOutput::stop()
{
    if (m_sink)
        m_sink->stop();
}

void QAudioSinkOutput::suspend()
{
    if (m_sink)
        m_sink->suspend();
}

void QAudioSinkOutput::resume()
{
    if (m_sink)
        m_sink->resume();
}

void QAudioSinkOutput::refreshDevice()
{
    const QAudioDevice nextDevice = QMediaDevices::defaultAudioOutput();
    if (m_sink && nextDevice == m_device)
        return;

    const bool wasAvailable = isAvailable();
    if (wasAvailable && m_availabilityChangedHandler)
        m_availabilityChangedHandler(false);

    if (m_sink)
        m_sink->stop();
    m_sink.reset();
    m_device = nextDevice;
    m_available = false;

    if (m_device.isNull())
        return;

    m_sink = std::make_unique<QAudioSink>(m_device, m_format);
    QObject::connect(m_sink.get(), &QAudioSink::stateChanged, &m_mediaDevices,
                     [this](QtAudio::State state)
                     {
                         if (m_stateChangedHandler)
                             m_stateChangedHandler(state);
                     });
    m_available = true;
    if (m_availabilityChangedHandler)
        m_availabilityChangedHandler(true);
}
