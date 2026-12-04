#include "mediaimportservice.h"

#include <QCommandLineParser>
#include <QAudioBuffer>
#include <QAudioDecoder>
#include <QAudioFormat>
#include <QEventLoop>
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QIODevice>
#include <QSaveFile>
#include <QStorageInfo>
#include <QSysInfo>
#include <QTextStream>
#include <QTimer>
#include <QUrl>
#include <QUuid>
#include <QVariant>

#ifdef EGOGIG_HAS_SOX
#include "resampler.h"
#endif

#include <algorithm>
#include <cstdio>
#include <memory>
#include <limits>

namespace
{
constexpr qint64 MiB = 1024 * 1024;
constexpr qint64 WavHeaderSize = 44;
constexpr qint64 PatternSize = MiB;

enum class WriterMode
{
    ReopenPerChunk,
    QFileSingleOpen,
    ProductionQSaveFile
};

struct Scenario
{
    QString name;
    WriterMode mode;
    qint64 chunkSize;
};

struct Measurement
{
    QJsonObject json;
    QString error;
};

double elapsedMilliseconds(const QElapsedTimer &timer)
{
    return static_cast<double>(timer.nsecsElapsed()) / 1000000.0;
}

QByteArray makePattern()
{
    QByteArray pattern(static_cast<qsizetype>(PatternSize), Qt::Uninitialized);
    for (qsizetype i = 0; i < pattern.size(); ++i)
        pattern[i] = static_cast<char>((i * 37 + (i >> 8) * 13 + 0x5a) & 0xff);
    return pattern;
}

void appendLe16(QByteArray &bytes, quint16 value)
{
    bytes.append(static_cast<char>(value & 0xff));
    bytes.append(static_cast<char>((value >> 8) & 0xff));
}

void appendLe32(QByteArray &bytes, quint32 value)
{
    bytes.append(static_cast<char>(value & 0xff));
    bytes.append(static_cast<char>((value >> 8) & 0xff));
    bytes.append(static_cast<char>((value >> 16) & 0xff));
    bytes.append(static_cast<char>((value >> 24) & 0xff));
}

QByteArray makeWavHeader(qint64 pcmBytes)
{
    QByteArray header;
    header.reserve(WavHeaderSize);
    header.append("RIFF", 4);
    appendLe32(header, static_cast<quint32>(pcmBytes + 36));
    header.append("WAVEfmt ", 8);
    appendLe32(header, 16);
    appendLe16(header, 1);
    appendLe16(header, 2);
    appendLe32(header, 44100);
    appendLe32(header, 44100 * 4);
    appendLe16(header, 4);
    appendLe16(header, 16);
    header.append("data", 4);
    appendLe32(header, static_cast<quint32>(pcmBytes));
    return header;
}

bool writeAll(QIODevice &device, const char *data, qint64 size, QString *error)
{
    qint64 offset = 0;
    while (offset < size)
    {
        const qint64 written = device.write(data + offset, size - offset);
        if (written <= 0)
        {
            if (error)
                *error = device.errorString().isEmpty()
                    ? QStringLiteral("Write returned no progress")
                    : device.errorString();
            return false;
        }
        offset += written;
    }
    return true;
}

QByteArray expectedPayloadHash(const QByteArray &pattern, qint64 payloadBytes)
{
    QCryptographicHash hash(QCryptographicHash::Sha256);
    qint64 remaining = payloadBytes;
    while (remaining > 0)
    {
        const qint64 count = qMin<qint64>(pattern.size(), remaining);
        hash.addData(pattern.constData(), static_cast<qsizetype>(count));
        remaining -= count;
    }
    return hash.result().toHex();
}

bool writePayload(QIODevice &device, const QByteArray &pattern,
                  qint64 payloadBytes, qint64 chunkSize, QString *error)
{
    qint64 offset = 0;
    while (offset < payloadBytes)
    {
        const qint64 count = qMin(chunkSize, payloadBytes - offset);
        const qint64 patternOffset = offset % pattern.size();
        if (patternOffset + count <= pattern.size())
        {
            if (!writeAll(device, pattern.constData() + patternOffset, count, error))
                return false;
        }
        else
        {
            // The configured chunks divide the 1 MiB pattern, but retain a safe
            // wraparound path for custom sizes supplied on the command line.
            qint64 remaining = count;
            qint64 sourceOffset = patternOffset;
            while (remaining > 0)
            {
                const qint64 part = qMin<qint64>(remaining, pattern.size() - sourceOffset);
                if (!writeAll(device, pattern.constData() + sourceOffset, part, error))
                    return false;
                remaining -= part;
                sourceOffset = 0;
            }
        }
        offset += count;
    }
    return true;
}

bool verifyWav(const QString &path, qint64 payloadBytes,
               const QByteArray &expectedHeader, const QByteArray &expectedHash,
               double *readSecondsMs, QString *error)
{
    QElapsedTimer timer;
    timer.start();

    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
    {
        if (error)
            *error = file.errorString();
        return false;
    }

    if (file.size() != payloadBytes + WavHeaderSize)
    {
        if (error)
            *error = QStringLiteral("Output size mismatch: %1")
                         .arg(file.size());
        return false;
    }

    const QByteArray header = file.read(WavHeaderSize);
    if (header != expectedHeader)
    {
        if (error)
            *error = QStringLiteral("WAV header verification failed");
        return false;
    }

    QCryptographicHash hash(QCryptographicHash::Sha256);
    QByteArray buffer(static_cast<qsizetype>(MiB), Qt::Uninitialized);
    qint64 remaining = payloadBytes;
    while (remaining > 0)
    {
        const qint64 requested = qMin<qint64>(buffer.size(), remaining);
        const qint64 received = file.read(buffer.data(), requested);
        if (received <= 0)
        {
            if (error)
                *error = file.errorString().isEmpty()
                    ? QStringLiteral("Unexpected end of file during verification")
                    : file.errorString();
            return false;
        }
        hash.addData(buffer.constData(), static_cast<qsizetype>(received));
        remaining -= received;
    }

    if (hash.result().toHex() != expectedHash)
    {
        if (error)
            *error = QStringLiteral("SHA-256 mismatch");
        return false;
    }

    if (readSecondsMs)
        *readSecondsMs = elapsedMilliseconds(timer);
    return true;
}


QJsonObject runQtDecoderImport(const QString &inputPath, const QString &runDirectory,
                               WriterMode mode, int repeat, QString *error)
{
    const QFileInfo inputInfo(inputPath);
    if (!inputInfo.isFile())
    {
        *error = QStringLiteral("Qt decoder input file does not exist: ") + inputPath;
        return {};
    }

    const QString modeName = mode == WriterMode::ReopenPerChunk
        ? QStringLiteral("qtaudio_qfile_reopen_per_buffer")
        : mode == WriterMode::QFileSingleOpen
            ? QStringLiteral("qtaudio_qfile_single_open")
            : QStringLiteral("qtaudio_production_qsavefile");
    const QString outputPath = QDir(runDirectory).filePath(
        QStringLiteral("%1_%2.wav").arg(modeName).arg(repeat));

    MediaImportService service;
    QFile qfile(outputPath);
    std::unique_ptr<WavOutputFile> productionFile;
    const QByteArray placeholder(WavHeaderSize, '\0');
    QString writerError;

    if (mode == WriterMode::ProductionQSaveFile)
    {
        productionFile = service.createWavOutputFile(outputPath);
        if (!productionFile || !productionFile->open())
        {
            *error = productionFile ? productionFile->errorString()
                                    : QStringLiteral("Production WAV output factory returned null");
            return {};
        }
        qint64 offset = 0;
        while (offset < placeholder.size())
        {
            const qint64 written = productionFile->write(
                placeholder.constData() + offset, placeholder.size() - offset);
            if (written <= 0)
            {
                *error = productionFile->errorString();
                productionFile->cancelWriting();
                return {};
            }
            offset += written;
        }
    }
    else if (mode == WriterMode::QFileSingleOpen)
    {
        if (!qfile.open(QIODevice::WriteOnly | QIODevice::NewOnly)
            || !writeAll(qfile, placeholder.constData(), placeholder.size(), &writerError))
        {
            *error = writerError.isEmpty() ? qfile.errorString() : writerError;
            qfile.close();
            return {};
        }
    }
    else
    {
        QFile initialFile(outputPath);
        if (!initialFile.open(QIODevice::WriteOnly | QIODevice::NewOnly)
            || !writeAll(initialFile, placeholder.constData(), placeholder.size(), &writerError))
        {
            *error = writerError.isEmpty() ? initialFile.errorString() : writerError;
            return {};
        }
        initialFile.close();
    }

    QAudioDecoder decoder;
    QAudioFormat outputFormat;
    outputFormat.setChannelConfig(QAudioFormat::ChannelConfigStereo);
    outputFormat.setChannelCount(2);
    outputFormat.setSampleFormat(QAudioFormat::Int16);
    outputFormat.setSampleRate(44100);
    decoder.setAudioFormat(outputFormat);

    QEventLoop loop;
    QTimer timeout;
    timeout.setSingleShot(true);
    bool timedOut = false;
    qint64 decodedBytes = 0;
    qint64 bufferCount = 0;
    double writerCallbackMs = 0.0;
    QCryptographicHash payloadHash(QCryptographicHash::Sha256);
    QElapsedTimer totalTimer;
    totalTimer.start();

    QObject::connect(&decoder, &QAudioDecoder::bufferReady, &loop, [&]() {
        const QAudioBuffer audioBuffer = decoder.read();
        if (!audioBuffer.isValid() || audioBuffer.byteCount() <= 0)
        {
            *error = QStringLiteral("Qt audio decoder produced an invalid/empty buffer");
            decoder.stop();
            loop.quit();
            return;
        }

        const qint64 bytes = audioBuffer.byteCount();
        payloadHash.addData(audioBuffer.constData<char>(), audioBuffer.byteCount());

        QElapsedTimer writeTimer;
        writeTimer.start();
        bool written = false;
        if (mode == WriterMode::ReopenPerChunk)
        {
            QFile chunkFile(outputPath);
            if (!chunkFile.open(QIODevice::WriteOnly | QIODevice::Append))
            {
                writerError = chunkFile.errorString();
            }
            else
            {
                written = writeAll(chunkFile, audioBuffer.constData<char>(), bytes, &writerError);
                chunkFile.close();
                if (written && chunkFile.error() != QFileDevice::NoError)
                {
                    writerError = chunkFile.errorString();
                    written = false;
                }
            }
        }
        else if (mode == WriterMode::QFileSingleOpen)
        {
            written = writeAll(qfile, audioBuffer.constData<char>(), bytes, &writerError);
        }
        else
        {
            qint64 offset = 0;
            written = true;
            while (offset < bytes)
            {
                const qint64 count = productionFile->write(
                    audioBuffer.constData<char>() + offset, bytes - offset);
                if (count <= 0)
                {
                    writerError = productionFile->errorString();
                    written = false;
                    break;
                }
                offset += count;
            }
        }
        writerCallbackMs += elapsedMilliseconds(writeTimer);

        if (!written)
        {
            *error = writerError.isEmpty()
                ? QStringLiteral("Failed to write a decoded audio buffer")
                : writerError;
            decoder.stop();
            loop.quit();
            return;
        }

        decodedBytes += bytes;
        ++bufferCount;
    });

    QObject::connect(&decoder, &QAudioDecoder::isDecodingChanged, &loop,
                     [&](bool decoding) {
        if (!decoding)
        {
            if (decoder.error() != QAudioDecoder::NoError && error->isEmpty())
            {
                *error = decoder.errorString();
                if (error->isEmpty())
                    *error = QStringLiteral("Qt audio decoder reported an error");
            }
            loop.quit();
        }
    });
    QObject::connect(&decoder, qOverload<QAudioDecoder::Error>(&QAudioDecoder::error),
                     &loop, [&](QAudioDecoder::Error) {
        if (error->isEmpty())
        {
            *error = decoder.errorString();
            if (error->isEmpty())
                *error = QStringLiteral("Qt audio decoder reported an error");
        }
        decoder.stop();
        loop.quit();
    });
    QObject::connect(&timeout, &QTimer::timeout, &loop, [&]() {
        timedOut = true;
        *error = QStringLiteral("Qt audio decoding timed out after 10 minutes");
        decoder.stop();
        loop.quit();
    });

    decoder.setSource(QUrl::fromLocalFile(inputInfo.absoluteFilePath()));
    timeout.start(10 * 60 * 1000);
    decoder.start();
    loop.exec();
    timeout.stop();

    if (decoder.isDecoding())
        decoder.stop();
    if (timedOut && error->isEmpty())
        *error = QStringLiteral("Qt audio decoding timed out");

    double headerFinalizeMs = 0.0;
    double flushMs = 0.0;
    double closeOrCommitMs = 0.0;
    bool success = error->isEmpty();
    if (success && (decodedBytes <= 0 || decodedBytes % 4 != 0
                    || decodedBytes > static_cast<qint64>(std::numeric_limits<quint32>::max()) - 36))
    {
        *error = QStringLiteral("Decoded PCM size is empty, misaligned, or exceeds WAV RIFF limits");
        success = false;
    }

    const QByteArray header = success
        ? service.makePcmWavHeader(static_cast<quint32>(decodedBytes))
        : QByteArray{};

    QElapsedTimer phaseTimer;
    if (success)
    {
        phaseTimer.start();
        if (mode == WriterMode::ProductionQSaveFile)
        {
            success = productionFile->seek(0);
            qint64 offset = 0;
            while (success && offset < header.size())
            {
                const qint64 written = productionFile->write(
                    header.constData() + offset, header.size() - offset);
                if (written <= 0)
                {
                    *error = productionFile->errorString();
                    success = false;
                    break;
                }
                offset += written;
            }
        }
        else if (mode == WriterMode::QFileSingleOpen)
        {
            success = qfile.seek(0)
                && writeAll(qfile, header.constData(), header.size(), error);
        }
        else
        {
            QFile finalizeFile(outputPath);
            success = finalizeFile.open(QIODevice::ReadWrite)
                && finalizeFile.seek(0)
                && writeAll(finalizeFile, header.constData(), header.size(), error);
            if (success)
            {
                headerFinalizeMs = elapsedMilliseconds(phaseTimer);
                phaseTimer.start();
                success = finalizeFile.flush();
                flushMs = elapsedMilliseconds(phaseTimer);
                if (!success)
                    *error = finalizeFile.errorString();
                phaseTimer.start();
                finalizeFile.close();
                closeOrCommitMs = elapsedMilliseconds(phaseTimer);
            }
            else if (error->isEmpty())
            {
                *error = finalizeFile.errorString();
            }
        }
        if (mode != WriterMode::ReopenPerChunk)
            headerFinalizeMs = elapsedMilliseconds(phaseTimer);
        if (!success && error->isEmpty())
            *error = mode == WriterMode::ProductionQSaveFile
                ? productionFile->errorString() : qfile.errorString();
    }

    if (success && mode != WriterMode::ReopenPerChunk)
    {
        phaseTimer.start();
        if (mode == WriterMode::ProductionQSaveFile)
            success = productionFile->flush();
        else
            success = qfile.flush();
        flushMs = elapsedMilliseconds(phaseTimer);
        if (!success)
            *error = mode == WriterMode::ProductionQSaveFile
                ? productionFile->errorString() : qfile.errorString();
    }

    if (success && mode == WriterMode::ProductionQSaveFile)
    {
        phaseTimer.start();
        success = productionFile->commit();
        closeOrCommitMs = elapsedMilliseconds(phaseTimer);
        if (!success)
            *error = productionFile->errorString();
    }
    else if (mode == WriterMode::QFileSingleOpen)
    {
        phaseTimer.start();
        qfile.close();
        closeOrCommitMs = elapsedMilliseconds(phaseTimer);
        if (success && qfile.error() != QFileDevice::NoError)
        {
            success = false;
            *error = qfile.errorString();
        }
    }

    if (!success && productionFile)
        productionFile->cancelWriting();
    if (!success && error->isEmpty())
        *error = QStringLiteral("Qt decoder benchmark failed without a detailed error");

    const double totalMs = elapsedMilliseconds(totalTimer);
    const QByteArray expectedHash = payloadHash.result().toHex();
    double readbackMs = 0.0;
    if (success)
        success = verifyWav(outputPath, decodedBytes, header, expectedHash,
                            &readbackMs, error);

    QJsonObject result{
        {QStringLiteral("scenario"), modeName},
        {QStringLiteral("writer"), mode == WriterMode::ReopenPerChunk
             ? QStringLiteral("QFile open-append-close for every QAudioDecoder buffer")
             : mode == WriterMode::QFileSingleOpen
                 ? QStringLiteral("QFile single open, real QAudioDecoder buffers")
                 : QStringLiteral("MediaImportService production QSaveFile, real QAudioDecoder buffers")},
        {QStringLiteral("source_file"), inputInfo.fileName()},
        {QStringLiteral("source_bytes"), inputInfo.size()},
        {QStringLiteral("repeat"), repeat},
        {QStringLiteral("decoded_pcm_bytes"), decodedBytes},
        {QStringLiteral("audio_buffer_count"), bufferCount},
        {QStringLiteral("average_audio_buffer_bytes"),
             bufferCount > 0 ? decodedBytes / bufferCount : 0},
        {QStringLiteral("decode_plus_output_total_ms"), totalMs},
        {QStringLiteral("writer_callback_total_ms"), writerCallbackMs},
        {QStringLiteral("header_finalize_ms"), headerFinalizeMs},
        {QStringLiteral("flush_ms"), flushMs},
        {QStringLiteral("close_or_commit_ms"), closeOrCommitMs},
        {QStringLiteral("readback_verification_ms"), readbackMs},
        {QStringLiteral("output_mib_per_second"),
             totalMs > 0 ? (static_cast<double>(decodedBytes) / MiB)
                               / (static_cast<double>(totalMs) / 1000.0) : 0.0},
        {QStringLiteral("integrity_ok"), success},
        {QStringLiteral("error"), *error}
    };

    if (success)
    {
        if (!QFile::remove(outputPath))
            result.insert(QStringLiteral("cleanup_warning"),
                          QStringLiteral("Could not remove test file: ") + outputPath);
    }
    else
    {
        result.insert(QStringLiteral("failed_file_kept"), outputPath);
    }
    return result;
}

Measurement runScenario(const Scenario &scenario, int repeat,
                        const QString &runDirectory, qint64 payloadBytes,
                        const QByteArray &pattern, const QByteArray &expectedHash)
{
    Measurement measurement;
    const QString filePath = QDir(runDirectory).filePath(
        QStringLiteral("%1_%2.wav").arg(scenario.name).arg(repeat));
    const QByteArray placeholder(WavHeaderSize, '\0');
    const QByteArray finalHeader = makeWavHeader(payloadBytes);

    QElapsedTimer totalTimer;
    totalTimer.start();
    QElapsedTimer phaseTimer;

    double payloadWriteMs = 0.0;
    double finalizeMs = 0.0;
    double flushMs = 0.0;
    double closeOrCommitMs = 0.0;
    QString error;
    bool success = false;

    if (scenario.mode == WriterMode::ReopenPerChunk)
    {
        QFile initialFile(filePath);
        if (!initialFile.open(QIODevice::WriteOnly | QIODevice::NewOnly)
            || !writeAll(initialFile, placeholder.constData(), placeholder.size(), &error))
        {
            if (error.isEmpty())
                error = initialFile.errorString();
        }
        else
        {
            initialFile.close();
            phaseTimer.start();
            qint64 offset = 0;
            while (offset < payloadBytes)
            {
                const qint64 count = qMin(scenario.chunkSize, payloadBytes - offset);
                QFile chunkFile(filePath);
                if (!chunkFile.open(QIODevice::WriteOnly | QIODevice::Append))
                {
                    error = chunkFile.errorString();
                    break;
                }

                const qint64 patternOffset = offset % pattern.size();
                if (patternOffset + count <= pattern.size())
                {
                    if (!writeAll(chunkFile, pattern.constData() + patternOffset, count, &error))
                    {
                        chunkFile.close();
                        break;
                    }
                }
                else
                {
                    qint64 remaining = count;
                    qint64 sourceOffset = patternOffset;
                    while (remaining > 0)
                    {
                        const qint64 part = qMin<qint64>(remaining, pattern.size() - sourceOffset);
                        if (!writeAll(chunkFile, pattern.constData() + sourceOffset, part, &error))
                        {
                            remaining = -1;
                            break;
                        }
                        remaining -= part;
                        sourceOffset = 0;
                    }
                    if (remaining < 0)
                    {
                        chunkFile.close();
                        break;
                    }
                }
                chunkFile.close();
                if (chunkFile.error() != QFileDevice::NoError)
                {
                    error = chunkFile.errorString();
                    break;
                }
                offset += count;
            }
            payloadWriteMs = elapsedMilliseconds(phaseTimer);

            if (error.isEmpty())
            {
                QFile finalizeFile(filePath);
                phaseTimer.start();
                if (!finalizeFile.open(QIODevice::ReadWrite)
                    || !finalizeFile.seek(0)
                    || !writeAll(finalizeFile, finalHeader.constData(), finalHeader.size(), &error))
                {
                    if (error.isEmpty())
                        error = finalizeFile.errorString();
                }
                else
                {
                    finalizeMs = elapsedMilliseconds(phaseTimer);
                    phaseTimer.start();
                    if (!finalizeFile.flush())
                        error = finalizeFile.errorString();
                    flushMs = elapsedMilliseconds(phaseTimer);
                    phaseTimer.start();
                    finalizeFile.close();
                    closeOrCommitMs = elapsedMilliseconds(phaseTimer);
                    success = error.isEmpty();
                }
            }
        }
    }
    else if (scenario.mode == WriterMode::QFileSingleOpen)
    {
        QFile file(filePath);
        if (!file.open(QIODevice::WriteOnly | QIODevice::NewOnly))
        {
            error = file.errorString();
        }
        else if (!writeAll(file, placeholder.constData(), placeholder.size(), &error))
        {
            file.close();
        }
        else
        {
            phaseTimer.start();
            success = writePayload(file, pattern, payloadBytes, scenario.chunkSize, &error);
            payloadWriteMs = elapsedMilliseconds(phaseTimer);

            if (success)
            {
                phaseTimer.start();
                success = file.seek(0)
                    && writeAll(file, finalHeader.constData(), finalHeader.size(), &error);
                finalizeMs = elapsedMilliseconds(phaseTimer);
            }

            if (success)
            {
                phaseTimer.start();
                success = file.flush();
                flushMs = elapsedMilliseconds(phaseTimer);
                if (!success)
                    error = file.errorString();
            }

            phaseTimer.start();
            file.close();
            closeOrCommitMs = elapsedMilliseconds(phaseTimer);
            if (success && file.error() != QFileDevice::NoError)
            {
                success = false;
                error = file.errorString();
            }
        }
    }
    else
    {
        MediaImportService service;
        std::unique_ptr<WavOutputFile> file = service.createWavOutputFile(filePath);
        if (!file || !file->open())
        {
            error = file ? file->errorString()
                         : QStringLiteral("Production WAV output factory returned null");
        }
        else
        {
            // The production abstraction is deliberately driven through its
            // public methods, matching SdContentModel's write/finalize sequence.
            qint64 headerOffset = 0;
            while (headerOffset < placeholder.size())
            {
                const qint64 written = file->write(
                    placeholder.constData() + headerOffset,
                    placeholder.size() - headerOffset);
                if (written <= 0)
                {
                    error = file->errorString();
                    break;
                }
                headerOffset += written;
            }

            if (error.isEmpty())
            {
                phaseTimer.start();
                qint64 offset = 0;
                while (offset < payloadBytes)
                {
                    const qint64 count = qMin(scenario.chunkSize, payloadBytes - offset);
                    const qint64 patternOffset = offset % pattern.size();
                    qint64 remaining = count;
                    qint64 sourceOffset = patternOffset;
                    while (remaining > 0)
                    {
                        const qint64 part = qMin<qint64>(remaining, pattern.size() - sourceOffset);
                        const qint64 written = file->write(
                            pattern.constData() + sourceOffset, part);
                        if (written <= 0)
                        {
                            error = file->errorString();
                            remaining = -1;
                            break;
                        }
                        remaining -= written;
                        sourceOffset += written;
                        if (sourceOffset >= pattern.size())
                            sourceOffset = 0;
                    }
                    if (remaining < 0)
                        break;
                    offset += count;
                }
                payloadWriteMs = elapsedMilliseconds(phaseTimer);
                success = error.isEmpty();
            }

            if (success)
            {
                phaseTimer.start();
                success = file->seek(0);
                if (success)
                {
                    qint64 offset = 0;
                    while (offset < finalHeader.size())
                    {
                        const qint64 written = file->write(
                            finalHeader.constData() + offset, finalHeader.size() - offset);
                        if (written <= 0)
                        {
                            error = file->errorString();
                            success = false;
                            break;
                        }
                        offset += written;
                    }
                }
                if (!success && error.isEmpty())
                    error = file->errorString();
                finalizeMs = elapsedMilliseconds(phaseTimer);
            }

            if (success)
            {
                phaseTimer.start();
                success = file->flush();
                flushMs = elapsedMilliseconds(phaseTimer);
                if (!success)
                    error = file->errorString();
            }

            if (success)
            {
                phaseTimer.start();
                success = file->commit();
                closeOrCommitMs = elapsedMilliseconds(phaseTimer);
                if (!success)
                    error = file->errorString();
            }
            if (!success)
                file->cancelWriting();
        }
    }

    const double totalMs = elapsedMilliseconds(totalTimer);
    double readbackMs = 0.0;
    if (success)
        success = verifyWav(filePath, payloadBytes, finalHeader, expectedHash,
                            &readbackMs, &error);

    measurement.json = {
        {QStringLiteral("scenario"), scenario.name},
        {QStringLiteral("writer"), scenario.mode == WriterMode::ReopenPerChunk
             ? QStringLiteral("QFile open-append-close per chunk")
             : scenario.mode == WriterMode::QFileSingleOpen
                 ? QStringLiteral("QFile single open")
                 : QStringLiteral("MediaImportService production QSaveFile")},
        {QStringLiteral("chunk_size_bytes"), scenario.chunkSize},
        {QStringLiteral("repeat"), repeat},
        {QStringLiteral("payload_bytes"), payloadBytes},
        {QStringLiteral("payload_write_ms"), payloadWriteMs},
        {QStringLiteral("header_finalize_ms"), finalizeMs},
        {QStringLiteral("flush_ms"), flushMs},
        {QStringLiteral("close_or_commit_ms"), closeOrCommitMs},
        {QStringLiteral("total_write_ms"), totalMs},
        {QStringLiteral("payload_mib_per_second"),
             totalMs > 0 ? (static_cast<double>(payloadBytes) / MiB)
                               / (static_cast<double>(totalMs) / 1000.0) : 0.0},
        {QStringLiteral("readback_verification_ms"), readbackMs},
        {QStringLiteral("integrity_ok"), success},
        {QStringLiteral("error"), error}
    };

    if (success)
    {
        if (!QFile::remove(filePath))
            measurement.json.insert(QStringLiteral("cleanup_warning"),
                                    QStringLiteral("Could not remove test file: ") + filePath);
    }
    else
    {
        measurement.json.insert(QStringLiteral("failed_file_kept"), filePath);
    }

    if (!success)
        measurement.error = error.isEmpty() ? QStringLiteral("Scenario failed") : error;
    return measurement;
}

bool saveReport(const QString &path, const QJsonObject &report, QString *error)
{
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly))
    {
        if (error)
            *error = file.errorString();
        return false;
    }
    const QByteArray bytes = QJsonDocument(report).toJson(QJsonDocument::Indented);
    if (file.write(bytes) != bytes.size())
    {
        if (error)
            *error = file.errorString();
        file.cancelWriting();
        return false;
    }
    if (!file.commit())
    {
        if (error)
            *error = file.errorString();
        return false;
    }
    return true;
}

#ifdef EGOGIG_HAS_SOX
QJsonObject runSoxConversion(const QString &inputPath, const QString &runDirectory,
                             QString *error)
{
    const QFileInfo inputInfo(inputPath);
    if (!inputInfo.isFile())
    {
        *error = QStringLiteral("SoX input file does not exist: ") + inputPath;
        return {};
    }

    // Resampler builds its temporary WAV name from the input basename in the
    // global temp directory. Stage the source under a unique basename so this
    // benchmark cannot collide with another process's legacy converter temp file.
    QString stagedName = QStringLiteral("EgoAppSoxBench_%1")
        .arg(QUuid::createUuid().toString(QUuid::WithoutBraces));
    if (!inputInfo.suffix().isEmpty())
        stagedName += QLatin1Char('.') + inputInfo.suffix();
    const QString stagedInputPath = QDir(QDir::tempPath()).filePath(stagedName);
    QElapsedTimer stagingTimer;
    stagingTimer.start();
    if (!QFile::copy(inputPath, stagedInputPath))
    {
        *error = QStringLiteral("Could not stage source file for isolated SoX benchmark");
        return {};
    }
    const qint64 stagingCopyMs = stagingTimer.elapsed();

    const QString outputPath = QDir(runDirectory).filePath(QStringLiteral("legacy_sox_output.wav"));
    Resampler resampler;
    const WavFormat format{2, 44100, 16, 0};
    resampler.setOutputFormat(format);

    QElapsedTimer timer;
    timer.start();
    const bool converted = resampler.convertFile(stagedInputPath, outputPath);
    const qint64 elapsedMs = timer.elapsed();
    QFile::remove(stagedInputPath);

    QFile output(outputPath);
    if (!converted || !output.open(QIODevice::ReadOnly) || output.size() <= WavHeaderSize)
    {
        *error = QStringLiteral("Legacy SoX conversion did not produce a readable WAV");
        return {};
    }

    const QByteArray wavSignature = output.read(12);
    if (wavSignature.size() != 12
        || wavSignature.left(4) != QByteArrayLiteral("RIFF")
        || wavSignature.mid(8, 4) != QByteArrayLiteral("WAVE"))
    {
        *error = QStringLiteral("Legacy SoX output does not have a RIFF/WAVE signature");
        return {};
    }
    if (!output.seek(0))
    {
        *error = output.errorString();
        return {};
    }

    QCryptographicHash hash(QCryptographicHash::Sha256);
    QByteArray buffer(static_cast<qsizetype>(MiB), Qt::Uninitialized);
    while (true)
    {
        const qint64 count = output.read(buffer.data(), buffer.size());
        if (count < 0)
        {
            *error = output.errorString();
            return {};
        }
        if (count == 0)
            break;
        hash.addData(buffer.constData(), static_cast<qsizetype>(count));
    }

    const qint64 outputBytes = output.size();
    output.close();
    QFile::remove(outputPath);

    return {
        {QStringLiteral("path"), QStringLiteral("Legacy Resampler: SoX temp WAV then destination write")},
        {QStringLiteral("input_file"), inputInfo.fileName()},
        {QStringLiteral("input_bytes"), inputInfo.size()},
        {QStringLiteral("staging_copy_ms_not_included_in_conversion_timing"), stagingCopyMs},
        {QStringLiteral("output_bytes"), outputBytes},
        {QStringLiteral("elapsed_ms_including_conversion_and_destination_write"), elapsedMs},
        {QStringLiteral("output_sha256"), QString::fromLatin1(hash.result().toHex())},
        {QStringLiteral("output_readable"), true}
    };
}
#endif

int run(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    QCoreApplication::setApplicationName(QStringLiteral("EgoApp SD Write Benchmark"));
    QCoreApplication::setApplicationVersion(QStringLiteral("1.0"));

    QCommandLineParser parser;
    parser.setApplicationDescription(
        QStringLiteral("Measures Qt file-writing patterns on a selected mounted volume."));
    parser.addHelpOption();
    parser.addVersionOption();

    QCommandLineOption targetOption({QStringLiteral("t"), QStringLiteral("target-dir")},
        QStringLiteral("Existing mounted volume or directory. A new unique test folder is created inside it."),
        QStringLiteral("path"));
    QCommandLineOption sizeOption(QStringLiteral("size-mib"),
        QStringLiteral("Payload size per scenario in MiB (default: 256)."),
        QStringLiteral("mib"), QStringLiteral("256"));
    QCommandLineOption repeatsOption(QStringLiteral("repeats"),
        QStringLiteral("Number of repetitions per scenario (default: 2)."),
        QStringLiteral("count"), QStringLiteral("2"));
    QCommandLineOption chunksOption(QStringLiteral("chunk-sizes"),
        QStringLiteral("Comma-separated chunk sizes in KiB (default: 16,64,256,1024)."),
        QStringLiteral("list"), QStringLiteral("16,64,256,1024"));
    QCommandLineOption audioInputOption(QStringLiteral("audio-input"),
        QStringLiteral("Optional source audio file for benchmarking the real Qt QAudioDecoder import path."),
        QStringLiteral("file"));
    QCommandLineOption soxInputOption(QStringLiteral("sox-input"),
        QStringLiteral("Optional source audio file for the legacy SoX converter measurement."),
        QStringLiteral("file"));
    parser.addOption(targetOption);
    parser.addOption(sizeOption);
    parser.addOption(repeatsOption);
    parser.addOption(chunksOption);
    parser.addOption(audioInputOption);
    parser.addOption(soxInputOption);
    parser.process(app);

    const QString targetRoot = parser.value(targetOption);
    if (targetRoot.isEmpty())
    {
        QTextStream(stderr) << "ERROR: specify --target-dir, for example /Volumes/SD_EGO\n";
        return 2;
    }

    if (parser.isSet(audioInputOption)
        && !QFileInfo(parser.value(audioInputOption)).isFile())
    {
        QTextStream(stderr) << "ERROR: audio input file does not exist: "
                            << parser.value(audioInputOption) << "\n";
        return 2;
    }
    if (parser.isSet(soxInputOption)
        && !QFileInfo(parser.value(soxInputOption)).isFile())
    {
        QTextStream(stderr) << "ERROR: SoX input file does not exist: "
                            << parser.value(soxInputOption) << "\n";
        return 2;
    }
#ifndef EGOGIG_HAS_SOX
    if (parser.isSet(soxInputOption))
    {
        QTextStream(stderr) << "ERROR: this build does not include converter-lib / SoX support\n";
        return 2;
    }
#endif

    bool sizeOk = false;
    bool repeatsOk = false;
    const qint64 sizeMiB = parser.value(sizeOption).toLongLong(&sizeOk);
    const int repeats = parser.value(repeatsOption).toInt(&repeatsOk);
    if (!sizeOk || !repeatsOk || sizeMiB < 4 || repeats < 1
        || sizeMiB > (static_cast<qint64>(std::numeric_limits<quint32>::max()) - 36) / MiB)
    {
        QTextStream(stderr) << "ERROR: invalid --size-mib or --repeats value\n";
        return 2;
    }

    QList<qint64> chunkSizes;
    const QStringList chunkTokens = parser.value(chunksOption).split(QLatin1Char(','));
    for (const QString &token : chunkTokens)
    {
        bool ok = false;
        const qint64 kib = token.trimmed().toLongLong(&ok);
        if (!ok || kib < 4 || kib > 1024 || (kib & (kib - 1)) != 0)
        {
            QTextStream(stderr) << "ERROR: chunk sizes must be powers of two from 4 to 1024 KiB\n";
            return 2;
        }
        chunkSizes.append(kib * 1024);
    }
    if (chunkSizes.isEmpty())
    {
        QTextStream(stderr) << "ERROR: no chunk sizes supplied\n";
        return 2;
    }

    const QFileInfo rootInfo(targetRoot);
    if (!rootInfo.exists() || !rootInfo.isDir())
    {
        QTextStream(stderr) << "ERROR: target directory does not exist: " << targetRoot << "\n";
        return 2;
    }

    const QStorageInfo storage(rootInfo.absoluteFilePath());
    if (!storage.isValid() || !storage.isReady())
    {
        QTextStream(stderr) << "ERROR: target volume is not ready\n";
        return 2;
    }

    const qint64 payloadBytes = sizeMiB * MiB;
    if (payloadBytes % 4 != 0)
    {
        QTextStream(stderr) << "ERROR: payload size must be divisible by 4 bytes\n";
        return 2;
    }
    if (storage.bytesAvailable() < payloadBytes + 256 * MiB)
    {
        QTextStream(stderr) << "ERROR: not enough free space for the test plus a 256 MiB reserve\n";
        return 2;
    }

    const QString runName = QStringLiteral("EgoAppQtBenchmark_%1")
        .arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd_HHmmss_zzz")));
    const QString runDirectory = QDir(rootInfo.absoluteFilePath()).filePath(runName);
    if (!QDir().mkdir(runDirectory))
    {
        QTextStream(stderr) << "ERROR: cannot create unique benchmark directory: " << runDirectory << "\n";
        return 2;
    }

    const QString reportPath = QDir(runDirectory).filePath(
        QStringLiteral("EgoApp_Qt_Benchmark_Report.json"));
    const QByteArray pattern = makePattern();
    const QByteArray expectedHash = expectedPayloadHash(pattern, payloadBytes);

    QJsonObject report{
        {QStringLiteral("title"), QStringLiteral("EgoApp Qt SD write benchmark")},
        {QStringLiteral("started_at_local"), QDateTime::currentDateTime().toString(Qt::ISODateWithMs)},
        {QStringLiteral("qt_version"), QString::fromLatin1(QT_VERSION_STR)},
        {QStringLiteral("os"), QSysInfo::prettyProductName()},
        {QStringLiteral("kernel"), QSysInfo::kernelType() + QLatin1Char(' ') + QSysInfo::kernelVersion()},
        {QStringLiteral("cpu_architecture"), QSysInfo::currentCpuArchitecture()},
        {QStringLiteral("build_abi"), QSysInfo::buildAbi()},
        {QStringLiteral("target_root"), rootInfo.absoluteFilePath()},
        {QStringLiteral("volume_name"), storage.name()},
        {QStringLiteral("filesystem_type"), QString::fromUtf8(storage.fileSystemType())},
        {QStringLiteral("volume_bytes_total"), storage.bytesTotal()},
        {QStringLiteral("volume_bytes_available_before"), storage.bytesAvailable()},
        {QStringLiteral("run_directory"), runDirectory},
        {QStringLiteral("report_path"), reportPath},
        {QStringLiteral("payload_bytes_per_scenario"), payloadBytes},
        {QStringLiteral("repeats"), repeats},
        {QStringLiteral("chunk_sizes_bytes"), QJsonArray::fromVariantList([&]() {
             QVariantList values;
             for (qint64 size : chunkSizes)
                 values.append(size);
             return values;
         }())},
        {QStringLiteral("notes"), QJsonArray{
             QStringLiteral("Only a new unique EgoAppQtBenchmark_* directory is created inside --target-dir."),
             QStringLiteral("Successful generated WAV files are removed after verification; failed files are retained for diagnosis."),
             QStringLiteral("No raw device access, formatting, partition changes, or existing user files are used."),
             QStringLiteral("QSaveFile is created by MediaImportService::createWavOutputFile(), the production writer factory."),
             QStringLiteral("The production WAV sequence is placeholder header, streamed PCM writes, seek/header rewrite, flush, commit."),
             QStringLiteral("QFile uses Qt's default buffering; the legacy case opens/appends/closes once per chunk."),
             QStringLiteral("Readback is for integrity verification only; macOS cache makes its speed unsuitable as an SD read benchmark."),
             QStringLiteral("Qt flush/commit timings are reported separately; this does not add an fsync that production code does not perform."),
             QStringLiteral("Synthetic PCM payload isolates output-file behavior from audio decoding."),
             QStringLiteral("Optional --audio-input runs the production QAudioDecoder output format (stereo Int16 44100 Hz) through QFile-per-buffer, QFile-single-open, and the production QSaveFile writer.")
         }},
        {QStringLiteral("results"), QJsonArray{}},
        {QStringLiteral("completed"), false}
    };

    QString reportError;
    if (!saveReport(reportPath, report, &reportError))
    {
        QTextStream(stderr) << "ERROR: cannot create report: " << reportError << "\n";
        return 2;
    }

    QTextStream out(stdout);
    out << "EgoApp Qt SD write benchmark\n"
        << "Qt: " << QT_VERSION_STR << " | " << QSysInfo::prettyProductName() << "\n"
        << "Volume: " << storage.name() << " (" << storage.fileSystemType() << ")\n"
        << "Test folder: " << runDirectory << "\n"
        << "Payload: " << sizeMiB << " MiB per scenario; repeats: " << repeats << "\n"
        << "Report: " << reportPath << "\n\n";
    out.flush();

    QList<Scenario> scenarios;
    for (int i = 0; i < qMin(2, static_cast<int>(chunkSizes.size())); ++i)
    {
        const qint64 chunk = chunkSizes.at(i);
        scenarios.append({QStringLiteral("qfile_reopen_%1k").arg(chunk / 1024),
                          WriterMode::ReopenPerChunk, chunk});
    }
    for (qint64 chunk : chunkSizes)
        scenarios.append({QStringLiteral("qfile_single_%1k").arg(chunk / 1024),
                          WriterMode::QFileSingleOpen, chunk});
    for (qint64 chunk : chunkSizes)
        scenarios.append({QStringLiteral("production_qsavefile_%1k").arg(chunk / 1024),
                          WriterMode::ProductionQSaveFile, chunk});

    QJsonArray results;
    int scenarioIndex = 0;
    for (const Scenario &scenario : scenarios)
    {
        ++scenarioIndex;
        out << "[" << scenarioIndex << "/" << scenarios.size() << "] "
            << scenario.name << "\n";
        out.flush();

        for (int repeat = 1; repeat <= repeats; ++repeat)
        {
            Measurement measurement = runScenario(
                scenario, repeat, runDirectory, payloadBytes, pattern, expectedHash);
            results.append(measurement.json);
            report.insert(QStringLiteral("results"), results);
            if (!saveReport(reportPath, report, &reportError))
            {
                QTextStream(stderr) << "ERROR: cannot update report: " << reportError << "\n";
                return 2;
            }

            if (!measurement.error.isEmpty())
            {
                report.insert(QStringLiteral("failure"), measurement.error);
                report.insert(QStringLiteral("completed"), false);
                saveReport(reportPath, report, nullptr);
                QTextStream(stderr) << "FAILED: " << scenario.name << ": "
                                    << measurement.error << "\n";
                return 1;
            }

            const double speed = measurement.json.value(
                QStringLiteral("payload_mib_per_second")).toDouble();
            out << "  run " << repeat << "/" << repeats << ": "
                << QString::number(speed, 'f', 2) << " MiB/s; integrity OK\n";
            out.flush();
        }
    }


    if (parser.isSet(audioInputOption))
    {
        const QList<WriterMode> decoderModes{
            WriterMode::ReopenPerChunk,
            WriterMode::QFileSingleOpen,
            WriterMode::ProductionQSaveFile
        };
        QJsonArray decoderResults;
        int decoderScenario = 0;
        for (WriterMode mode : decoderModes)
        {
            ++decoderScenario;
            for (int repeat = 1; repeat <= repeats; ++repeat)
            {
                QString decoderError;
                const QJsonObject result = runQtDecoderImport(
                    parser.value(audioInputOption), runDirectory, mode, repeat,
                    &decoderError);
                decoderResults.append(result);
                report.insert(QStringLiteral("qt_decoder_results"), decoderResults);
                if (!saveReport(reportPath, report, &reportError))
                {
                    QTextStream(stderr) << "ERROR: cannot update report: " << reportError << "\n";
                    return 2;
                }
                if (!decoderError.isEmpty())
                {
                    report.insert(QStringLiteral("qt_decoder_failure"), decoderError);
                    saveReport(reportPath, report, nullptr);
                    QTextStream(stderr) << "Qt decoder benchmark failed: " << decoderError << "\n";
                    return 1;
                }

                out << "[Qt decoder " << decoderScenario << "/3] "
                    << result.value(QStringLiteral("writer")).toString()
                    << " — " << QString::number(
                        result.value(QStringLiteral("output_mib_per_second")).toDouble(), 'f', 2)
                    << " MiB/s; " << result.value(QStringLiteral("audio_buffer_count")).toInt()
                    << " buffers; integrity OK\n";
                out.flush();
            }
        }
    }

#ifdef EGOGIG_HAS_SOX
    if (parser.isSet(soxInputOption))
    {
        QString soxError;
        const QJsonObject soxResult = runSoxConversion(
            parser.value(soxInputOption), runDirectory, &soxError);
        if (!soxError.isEmpty())
        {
            report.insert(QStringLiteral("sox_error"), soxError);
            saveReport(reportPath, report, nullptr);
            QTextStream(stderr) << "SoX measurement failed: " << soxError << "\n";
            return 1;
        }
        report.insert(QStringLiteral("legacy_sox_conversion"), soxResult);
    }
#else
    if (parser.isSet(soxInputOption))
    {
        QTextStream(stderr) << "This build does not include converter-lib / SoX support\n";
        return 2;
    }
#endif

    report.insert(QStringLiteral("volume_bytes_available_after"), QStorageInfo(
        rootInfo.absoluteFilePath()).bytesAvailable());
    report.insert(QStringLiteral("completed_at_local"),
                  QDateTime::currentDateTime().toString(Qt::ISODateWithMs));
    report.insert(QStringLiteral("completed"), true);
    if (!saveReport(reportPath, report, &reportError))
    {
        QTextStream(stderr) << "ERROR: cannot finalize report: " << reportError << "\n";
        return 2;
    }

    out << "\nBENCHMARK COMPLETE\nUpload this file in the chat:\n" << reportPath << "\n";
    return 0;
}
} // namespace

int main(int argc, char **argv)
{
    return run(argc, argv);
}
