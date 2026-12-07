#include "wavimportqueue.h"

#include <QAudioBuffer>
#include <QFileInfo>
#include <QMetaObject>
#include <limits>

namespace
{
QString translated(const char *sourceText)
{
    return QCoreApplication::translate("SdContentModel", sourceText);
}
}

WavImportQueue::WavImportQueue(MediaImportService &mediaImportService, QObject *parent)
    : QObject(parent)
    , m_mediaImportService(mediaImportService)
{
    QAudioFormat format;
    format.setChannelConfig(QAudioFormat::ChannelConfigStereo);
    format.setChannelCount(2);
    format.setSampleFormat(QAudioFormat::Int16);
    format.setSampleRate(44100);
    m_decoder.setAudioFormat(format);

    connect(&m_decoder, &QAudioDecoder::isDecodingChanged, this, &WavImportQueue::handleDecodingChanged);
    connect(&m_decoder, &QAudioDecoder::bufferReady, this, &WavImportQueue::handleBufferReady);
    connect(&m_decoder, qOverload<QAudioDecoder::Error>(&QAudioDecoder::error), this,
            &WavImportQueue::handleDecodingError);
}

bool WavImportQueue::isBusy() const
{
    return m_batchActive || m_ignoreNextStoppedSignal;
}

void WavImportQueue::start(QList<WavImportItem> items)
{
    if (isBusy() || items.isEmpty())
        return;

    ++m_generation;
    m_pendingItems = std::move(items);
    m_results.clear();
    m_batchActive = true;
    processNext(m_generation);
}

void WavImportQueue::processNext(quint64 generation)
{
    if (generation != m_generation || !m_batchActive || m_ignoreNextStoppedSignal)
        return;

    if (m_pendingItems.isEmpty())
    {
        finishBatch();
        return;
    }

    m_currentItem = m_pendingItems.takeFirst();
    m_currentItemActive = true;
    emit decodingStarted(static_cast<quint16>(m_pendingItems.size() + 1));

    const QFileInfo sourceInfo(m_currentItem.sourceUrl.toLocalFile());
    const QFileInfo destinationInfo(m_currentItem.destinationPath);
    if (destinationInfo.exists() || destinationInfo.isSymLink())
    {
        completeCurrent(WavImportResult::Status::Skipped,
                        translated("File already exists: ") + destinationInfo.fileName());
        scheduleNext(generation);
        return;
    }

    m_wavOutputFile = m_mediaImportService.createWavOutputFile(m_currentItem.destinationPath);
    if (!m_wavOutputFile || !m_wavOutputFile->open())
    {
        const QString writerError =
                m_wavOutputFile ? m_wavOutputFile->errorString() : translated("WAV output factory returned no writer");
        completeCurrent(WavImportResult::Status::Failed,
                        translated("Can't create temporary WAV file: ") + writerError);
        scheduleNext(generation);
        return;
    }

    const QByteArray placeholderHeader(MediaImportService::wavHeaderSize, '\0');
    if (m_wavOutputFile->write(placeholderHeader.constData(), placeholderHeader.size()) != placeholderHeader.size())
    {
        const QString error =
                translated("Can't initialize temporary WAV file: ") + m_wavOutputFile->errorString();
        m_wavOutputFile->cancelWriting();
        completeCurrent(WavImportResult::Status::Failed, error);
        scheduleNext(generation);
        return;
    }

    Q_UNUSED(sourceInfo);
    m_decodeActive = true;
    m_decoder.setSource(m_currentItem.sourceUrl);
    m_decoder.start();
}

void WavImportQueue::scheduleNext(quint64 generation)
{
    QMetaObject::invokeMethod(this, [this, generation]() { processNext(generation); }, Qt::QueuedConnection);
}

void WavImportQueue::completeCurrent(WavImportResult::Status status, const QString &message)
{
    if (!m_currentItemActive)
        return;

    WavImportResult result;
    result.status = status;
    result.sourcePath = m_currentItem.sourceUrl.toLocalFile();
    result.destinationPath = m_currentItem.destinationPath;
    result.message = message;
    m_results.append(result);

    m_currentItemActive = false;
    m_decodeActive = false;
    m_wavOutputFile.reset();
}

bool WavImportQueue::finalizeCurrent(QString *errorMessage)
{
    const auto fail = [errorMessage](const QString &message)
    {
        if (errorMessage)
            *errorMessage = message;
        return false;
    };

    if (!m_wavOutputFile || !m_wavOutputFile->isOpen())
        return fail(translated("WAV output file is not available"));

    const qint64 fileSize = m_wavOutputFile->size();
    if (fileSize <= MediaImportService::wavHeaderSize)
        return fail(translated("Decoded WAV contains no audio data"));

    const quint64 pcmDataSize = static_cast<quint64>(fileSize - MediaImportService::wavHeaderSize);
    if (pcmDataSize % MediaImportService::wavBlockAlign != 0)
        return fail(translated("Decoded WAV data has an invalid PCM block size"));

    const quint64 maxPcmDataSize =
            static_cast<quint64>(std::numeric_limits<quint32>::max()) - MediaImportService::wavHeaderOverhead;
    if (pcmDataSize > maxPcmDataSize)
        return fail(translated("Decoded WAV exceeds the RIFF file size limit"));

    const QByteArray header = m_mediaImportService.makePcmWavHeader(static_cast<quint32>(pcmDataSize));
    if (header.size() != MediaImportService::wavHeaderSize || !m_wavOutputFile->seek(0)
        || m_wavOutputFile->write(header.constData(), header.size()) != header.size() || !m_wavOutputFile->flush())
    {
        return fail(translated("Can't finalize WAV header: ") + m_wavOutputFile->errorString());
    }

    const QFileInfo destinationInfo(m_currentItem.destinationPath);
    if (destinationInfo.exists() || destinationInfo.isSymLink())
        return fail(translated("File already exists: ") + destinationInfo.fileName());

    if (!m_wavOutputFile->commit())
        return fail(translated("Can't commit WAV file: ") + m_wavOutputFile->errorString());

    return true;
}

void WavImportQueue::failCurrent(const QString &message)
{
    if (!m_decodeActive)
        return;

    const bool stopDecoder = m_decoder.isDecoding();
    completeCurrent(WavImportResult::Status::Failed, message);
    if (m_wavOutputFile)
        m_wavOutputFile->cancelWriting();

    if (stopDecoder)
    {
        m_ignoreNextStoppedSignal = true;
        m_decoder.stop();
    }
    else
    {
        scheduleNext(m_generation);
    }
}

void WavImportQueue::handleBufferReady()
{
    if (!m_decodeActive || !m_wavOutputFile || !m_wavOutputFile->isOpen())
        return;

    const QAudioBuffer buffer = m_decoder.read();
    if (!buffer.isValid() || buffer.byteCount() <= 0)
    {
        failCurrent(translated("Decoder produced an invalid audio buffer"));
        return;
    }

    if (m_wavOutputFile->write(buffer.constData<char>(), buffer.byteCount()) != buffer.byteCount())
    {
        failCurrent(translated("Can't write decoded audio data: ") + m_wavOutputFile->errorString());
        return;
    }

    const qint64 processedDuration = qMax<qint64>(0, buffer.duration() / 1000);
    const qint64 totalDuration = m_decoder.duration();
    emit decodingUpdated(static_cast<quint64>(processedDuration),
                         totalDuration > 0 ? static_cast<quint64>(totalDuration) : 0);
}

void WavImportQueue::handleDecodingChanged(bool isDecoding)
{
    if (isDecoding)
        return;

    if (m_ignoreNextStoppedSignal)
    {
        m_ignoreNextStoppedSignal = false;
        if (m_batchActive)
            scheduleNext(m_generation);
        return;
    }

    if (!m_decodeActive)
        return;

    if (m_decoder.error() != QAudioDecoder::NoError)
    {
        QString error = m_decoder.errorString();
        if (error.isEmpty())
            error = translated("WAV decoding failed");
        failCurrent(error);
        return;
    }

    QString error;
    if (finalizeCurrent(&error))
        completeCurrent(WavImportResult::Status::Imported);
    else
    {
        if (m_wavOutputFile)
            m_wavOutputFile->cancelWriting();
        completeCurrent(WavImportResult::Status::Failed, error);
    }

    scheduleNext(m_generation);
}

void WavImportQueue::handleDecodingError(QAudioDecoder::Error error)
{
    Q_UNUSED(error);
    if (!m_decodeActive)
        return;

    QString message = m_decoder.errorString();
    if (message.isEmpty())
        message = translated("WAV decoding failed");
    failCurrent(message);
}

void WavImportQueue::cancel(const QString &reason)
{
    if (!m_batchActive && !m_currentItemActive && m_pendingItems.isEmpty())
        return;

    ++m_generation;
    if (m_currentItemActive)
        completeCurrent(WavImportResult::Status::Cancelled, reason);

    while (!m_pendingItems.isEmpty())
    {
        const WavImportItem item = m_pendingItems.takeFirst();
        WavImportResult result;
        result.status = WavImportResult::Status::Cancelled;
        result.sourcePath = item.sourceUrl.toLocalFile();
        result.destinationPath = item.destinationPath;
        result.message = reason;
        m_results.append(result);
    }

    const bool stopDecoder = m_decoder.isDecoding();
    if (m_wavOutputFile)
    {
        m_wavOutputFile->cancelWriting();
        m_wavOutputFile.reset();
    }
    m_decodeActive = false;
    m_batchActive = false;

    if (stopDecoder)
    {
        m_ignoreNextStoppedSignal = true;
        m_decoder.stop();
    }

    finishBatch();
}

void WavImportQueue::finishBatch()
{
    m_batchActive = false;
    m_currentItemActive = false;
    emit batchFinished(m_results);
    emit decodingFinished();
}
