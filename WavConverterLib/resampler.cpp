#include "resampler.h"

#include "wavheader.h"
#include "sox.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLoggingCategory>
#include <QSaveFile>
#include <QTemporaryFile>
#include <QtMath>

#include <algorithm>
#include <cstdlib>
#include <iterator>
#include <limits>
#include <memory>
#include <mutex>

Q_LOGGING_CATEGORY(lcWavResampler, "egogig.wavconverter.resampler")

namespace
{
std::mutex &soxMutex()
{
    static std::mutex mutex;
    return mutex;
}

int cancelSoXFlow(sox_bool, void *clientData)
{
    const auto *cancelRequested = static_cast<const std::atomic_bool *>(clientData);
    return cancelRequested && cancelRequested->load(std::memory_order_relaxed) ? SOX_EOF : SOX_SUCCESS;
}

class SoxRuntime final
{
public:
    SoxRuntime()
    {
        std::lock_guard<std::mutex> lock(soxMutex());
        m_initialized = sox_init() == SOX_SUCCESS;
    }

    ~SoxRuntime()
    {
        if (m_initialized)
        {
            std::lock_guard<std::mutex> lock(soxMutex());
            if (sox_quit() != SOX_SUCCESS)
                qCWarning(lcWavResampler) << "SoX shutdown reported an error";
        }
    }

    bool initialized() const { return m_initialized; }

private:
    bool m_initialized = false;
};

SoxRuntime &soxRuntime()
{
    static SoxRuntime runtime;
    return runtime;
}

struct SoxFormatDeleter
{
    void operator()(sox_format_t *format) const
    {
        if (format && sox_close(format) != SOX_SUCCESS)
            qCWarning(lcWavResampler) << "SoX format close reported an error";
    }
};

struct SoxChainDeleter
{
    void operator()(sox_effects_chain_t *chain) const
    {
        if (chain)
            sox_delete_effects_chain(chain);
    }
};

struct SoxEffectDeleter
{
    void operator()(sox_effect_t *effect) const
    {
        if (effect)
            sox_delete_effect(effect);
    }
};

using SoxFormatPtr = std::unique_ptr<sox_format_t, SoxFormatDeleter>;
using SoxChainPtr = std::unique_ptr<sox_effects_chain_t, SoxChainDeleter>;
using SoxEffectPtr = std::unique_ptr<sox_effect_t, SoxEffectDeleter>;

QString translated(const char *sourceText)
{
    return QCoreApplication::translate("Resampler", sourceText);
}

bool isLocal8BitRepresentable(const QString &path)
{
    const QByteArray encoded = path.toLocal8Bit();
    return QString::fromLocal8Bit(encoded) == path;
}

QString canonicalOrAbsolutePath(const QString &path)
{
    const QFileInfo info(path);
    const QString canonical = info.canonicalFilePath();
    if (!canonical.isEmpty())
        return QDir::cleanPath(canonical);

    const QString canonicalParent = QFileInfo(info.absolutePath()).canonicalFilePath();
    const QString parent = canonicalParent.isEmpty() ? info.absolutePath() : canonicalParent;
    return QDir::cleanPath(QDir(parent).filePath(info.fileName()));
}

bool samePath(const QString &left, const QString &right)
{
#ifdef Q_OS_WIN
    return canonicalOrAbsolutePath(left).compare(canonicalOrAbsolutePath(right), Qt::CaseInsensitive) == 0;
#else
    return canonicalOrAbsolutePath(left) == canonicalOrAbsolutePath(right);
#endif
}

ResampleResult failure(const QString &message)
{
    return { false, message, false };
}

ResampleResult cancelled()
{
    return { false, translated("Conversion was cancelled"), true };
}

bool writeAll(QIODevice &device, const char *data, qint64 size)
{
    qint64 written = 0;
    while (written < size)
    {
        const qint64 count = device.write(data + written, size - written);
        if (count <= 0)
            return false;
        written += count;
    }
    return true;
}

quint32 readLittleEndian32(const char *data)
{
    return static_cast<quint32>(static_cast<quint8>(data[0]))
            | (static_cast<quint32>(static_cast<quint8>(data[1])) << 8)
            | (static_cast<quint32>(static_cast<quint8>(data[2])) << 16)
            | (static_cast<quint32>(static_cast<quint8>(data[3])) << 24);
}

struct DataChunk
{
    qint64 offset = 0;
    quint32 size = 0;
};

bool findWaveDataChunk(QFile &file, DataChunk *dataChunk, QString *error)
{
    const qint64 fileSize = file.size();
    if (static_cast<quint64>(fileSize) > static_cast<quint64>(std::numeric_limits<quint32>::max()) + 8U)
    {
        *error = translated("WAV file exceeds the RIFF size limit");
        return false;
    }

    if (!file.seek(0))
    {
        *error = translated("Cannot seek in the temporary WAV file");
        return false;
    }

    char riffHeader[12];
    if (file.read(riffHeader, sizeof(riffHeader)) != sizeof(riffHeader)
        || QByteArray(riffHeader, 4) != QByteArrayLiteral("RIFF")
        || QByteArray(riffHeader + 8, 4) != QByteArrayLiteral("WAVE"))
    {
        *error = translated("SoX produced an invalid WAV file");
        return false;
    }

    const quint64 riffEnd = static_cast<quint64>(readLittleEndian32(riffHeader + 4)) + 8U;
    if (riffEnd < sizeof(riffHeader))
    {
        *error = translated("SoX produced an invalid WAV file");
        return false;
    }
    if (riffEnd > static_cast<quint64>(fileSize))
    {
        *error = translated("The WAV file contains a truncated RIFF chunk");
        return false;
    }

    while (static_cast<quint64>(file.pos()) < riffEnd)
    {
        char chunkHeader[8];
        if (file.read(chunkHeader, sizeof(chunkHeader)) != sizeof(chunkHeader))
        {
            *error = translated("The WAV file contains an incomplete chunk header");
            return false;
        }

        const quint32 chunkSize = readLittleEndian32(chunkHeader + 4);
        const quint64 chunkOffset = static_cast<quint64>(file.pos());
        if (chunkOffset > riffEnd || chunkSize > riffEnd - chunkOffset)
        {
            *error = translated("The WAV file contains a truncated chunk");
            return false;
        }

        const quint64 nextChunk = chunkOffset + chunkSize + (chunkSize & 1U);
        if (nextChunk > riffEnd)
        {
            *error = translated("The WAV file contains an invalid chunk size");
            return false;
        }

        if (QByteArray(chunkHeader, 4) == QByteArrayLiteral("data"))
        {
            dataChunk->offset = static_cast<qint64>(chunkOffset);
            dataChunk->size = chunkSize;
            return true;
        }

        if (!file.seek(static_cast<qint64>(nextChunk)))
        {
            *error = translated("The WAV file contains an invalid chunk size");
            return false;
        }
    }

    *error = translated("The WAV file does not contain an audio data chunk");
    return false;
}

char *soxFormatArgument(sox_format_t *format)
{
    // SoX exposes its built-in input/output handles through argv[0] as char*.
    return static_cast<char *>(static_cast<void *>(format));
}

bool addEffect(sox_effects_chain_t *chain, const char *name, int argc, char *const argv[], sox_signalinfo_t *signal,
               const sox_signalinfo_t *outputSignal, QString *error)
{
    const sox_effect_handler_t *handler = sox_find_effect(name);
    if (!handler)
    {
        *error = translated("SoX does not provide the required '%1' effect").arg(QString::fromLatin1(name));
        return false;
    }

    SoxEffectPtr effect(sox_create_effect(handler));
    if (!effect)
    {
        *error = translated("SoX could not create the '%1' effect").arg(QString::fromLatin1(name));
        return false;
    }

    const int optionsResult = sox_effect_options(effect.get(), argc, argv);
    if (optionsResult != SOX_SUCCESS)
    {
        *error = translated("SoX rejected options for the '%1' effect").arg(QString::fromLatin1(name));
        return false;
    }

    if (sox_add_effect(chain, effect.get(), signal, outputSignal) != SOX_SUCCESS)
    {
        *error = translated("SoX could not add the '%1' effect").arg(QString::fromLatin1(name));
        return false;
    }

    // SoX copies the effect into the chain; the chain owns its private state.
    std::free(effect.release());
    return true;
}
}

Resampler::Resampler() = default;

void Resampler::setOutputFormat(const WavFormat &wavFormat)
{
    m_wavOutputFormat = wavFormat;
}

const WavFormat &Resampler::wavOutputFormat() const
{
    return m_wavOutputFormat;
}

QString Resampler::validateFormat(const WavFormat &format)
{
    static const int supportedRates[] = { 44100, 48000 };
    if (std::find(std::begin(supportedRates), std::end(supportedRates), format.sampleRate) == std::end(supportedRates))
        return translated("Unsupported sample rate");
    if (format.bitsPerSample != 16 && format.bitsPerSample != 24)
        return translated("Bit depth must be 16 or 24 bits");
    if (format.channels != 1 && format.channels != 2)
        return translated("Channel count must be mono or stereo");
    if (format.maxFileSize != 0 && format.maxFileSize <= 44)
        return translated("Maximum file size must be 0 (unlimited) or greater than 44 bytes");
    return {};
}

ResampleResult Resampler::convertFile(const QString &inputFilePath, const QString &outputFilePath, bool overwrite,
                                      const std::atomic_bool *cancelRequested) const
{
    const QString validationError = validateFormat(m_wavOutputFormat);
    if (!validationError.isEmpty())
        return failure(validationError);

    const QFileInfo inputInfo(inputFilePath);
    if (!inputInfo.exists() || !inputInfo.isFile())
        return failure(translated("The source audio file does not exist or is not a regular file"));

    QString destinationPath = outputFilePath;
    if (destinationPath.isEmpty())
    {
        const QString destinationDirectory = QDir(inputInfo.absolutePath()).filePath(QStringLiteral("converted"));
        if (!QDir().mkpath(destinationDirectory))
            return failure(translated("Cannot create the output directory"));
        destinationPath = QDir(destinationDirectory).filePath(inputInfo.completeBaseName() + QStringLiteral(".wav"));
    }

    if (samePath(inputFilePath, destinationPath))
        return failure(translated("The output file cannot be the source file"));

    const QFileInfo destinationInfo(destinationPath);
    if ((destinationInfo.exists() || destinationInfo.isSymLink()) && !overwrite)
        return failure(translated("File already exists"));

    if (!QDir().mkpath(destinationInfo.absolutePath()))
        return failure(translated("Cannot create the output directory"));

    const QString temporaryDirectory = isLocal8BitRepresentable(destinationInfo.absolutePath())
            ? destinationInfo.absolutePath()
            : QDir::tempPath();
    if (!isLocal8BitRepresentable(temporaryDirectory))
        return failure(translated("The temporary directory path is not supported by the SoX local encoding"));

    QTemporaryFile soxOutput(QDir(temporaryDirectory).filePath(QStringLiteral(".wavconverter-XXXXXX.wav")));
    soxOutput.setAutoRemove(true);
    if (!soxOutput.open())
        return failure(translated("Cannot create a temporary WAV file"));
    const QString soxOutputPath = soxOutput.fileName();
    // Keep the exclusively-created temporary path reserved while SoX opens it.
    // SoX truncates the existing file; unlinking it here would create a race
    // in which another process could replace the path before SoX opens it.
    soxOutput.close();

    QString soxInputPath = inputFilePath;
    QTemporaryFile stagedInput;
    if (!isLocal8BitRepresentable(inputFilePath))
    {
        QString stagedInputTemplate = QStringLiteral(".wavconverter-input-XXXXXX");
        if (!inputInfo.suffix().isEmpty())
            stagedInputTemplate += QStringLiteral(".") + inputInfo.suffix();
        stagedInput.setFileTemplate(QDir(temporaryDirectory).filePath(stagedInputTemplate));
        stagedInput.setAutoRemove(true);
        if (!stagedInput.open())
            return failure(translated("Cannot create a temporary copy of the source file"));
        QFile source(inputFilePath);
        if (!source.open(QIODevice::ReadOnly))
            return failure(translated("Cannot read the source audio file"));
        QByteArray buffer(64 * 1024, '\0');
        while (true)
        {
            if (cancelRequested && cancelRequested->load())
                return cancelled();
            const qint64 count = source.read(buffer.data(), buffer.size());
            if (count < 0)
                return failure(source.errorString());
            if (count == 0)
                break;
            if (!writeAll(stagedInput, buffer.constData(), count))
                return failure(stagedInput.errorString());
        }
        if (!stagedInput.flush())
            return failure(stagedInput.errorString());
        soxInputPath = stagedInput.fileName();
        stagedInput.close();
    }

    if (!isLocal8BitRepresentable(soxInputPath) || !isLocal8BitRepresentable(soxOutputPath))
        return failure(translated("The audio file path cannot be represented in the system encoding"));

    QString soxError;
    {
        SoxRuntime &runtime = soxRuntime();
        std::lock_guard<std::mutex> lock(soxMutex());
        if (!runtime.initialized())
            return failure(translated("SoX could not be initialized"));

        SoxFormatPtr input(sox_open_read(soxInputPath.toLocal8Bit().constData(), nullptr, nullptr, nullptr));
        if (!input)
            return failure(translated("SoX cannot open the source audio file. The format may be unsupported"));

        sox_signalinfo_t outputSignal = input->signal;
        outputSignal.rate = static_cast<sox_rate_t>(m_wavOutputFormat.sampleRate);
        outputSignal.channels = static_cast<unsigned>(m_wavOutputFormat.channels);
        outputSignal.precision = static_cast<unsigned>(m_wavOutputFormat.bitsPerSample);
        outputSignal.length = SOX_UNSPEC;

        sox_encodinginfo_t outputEncoding = input->encoding;
        outputEncoding.encoding = SOX_ENCODING_SIGN2;
        outputEncoding.bits_per_sample = static_cast<unsigned>(m_wavOutputFormat.bitsPerSample);
        outputEncoding.compression = 0;
        outputEncoding.reverse_bytes = sox_option_default;
        outputEncoding.reverse_nibbles = sox_option_default;
        outputEncoding.reverse_bits = sox_option_default;
        outputEncoding.opposite_endian = sox_false;

        SoxFormatPtr output(sox_open_write(soxOutputPath.toLocal8Bit().constData(), &outputSignal, &outputEncoding,
                                           "wav", nullptr, nullptr));
        if (!output)
            return failure(translated("SoX cannot create the temporary WAV output"));

        SoxChainPtr chain(sox_create_effects_chain(&input->encoding, &output->encoding));
        if (!chain)
            return failure(translated("SoX could not create an effects chain"));

        sox_signalinfo_t flowSignal = input->signal;
        char *inputArguments[] = { soxFormatArgument(input.get()) };
        if (!addEffect(chain.get(), "input", 1, inputArguments, &flowSignal, &outputSignal, &soxError))
            return failure(soxError);

        if (qFabs(input->signal.rate - outputSignal.rate) > 1.0)
        {
            if (!addEffect(chain.get(), "rate", 0, nullptr, &flowSignal, &outputSignal, &soxError))
                return failure(soxError);
        }

        if (input->signal.channels != outputSignal.channels)
        {
            if (!addEffect(chain.get(), "channels", 0, nullptr, &flowSignal, &outputSignal, &soxError))
                return failure(soxError);
        }

        char *outputArguments[] = { soxFormatArgument(output.get()) };
        if (!addEffect(chain.get(), "output", 1, outputArguments, &flowSignal, &outputSignal, &soxError))
            return failure(soxError);

        const int flowResult = sox_flow_effects(chain.get(), cancelRequested ? &cancelSoXFlow : nullptr,
                                                const_cast<std::atomic_bool *>(cancelRequested));
        if (flowResult != SOX_SUCCESS)
        {
            if (cancelRequested && cancelRequested->load(std::memory_order_relaxed))
                return cancelled();
            return failure(translated("SoX failed while converting the audio stream"));
        }

        chain.reset();
        const int outputCloseResult = sox_close(output.get());
        output.release();
        if (outputCloseResult != SOX_SUCCESS)
            return failure(translated("SoX could not finish writing the temporary WAV file"));

        const int inputCloseResult = sox_close(input.get());
        input.release();
        if (inputCloseResult != SOX_SUCCESS)
            return failure(translated("SoX could not close the source audio file"));
    }

    if (cancelRequested && cancelRequested->load())
        return cancelled();

    QFile intermediate(soxOutputPath);
    if (!intermediate.open(QIODevice::ReadOnly))
        return failure(translated("Cannot read the converted temporary WAV file"));

    DataChunk dataChunk;
    QString parseError;
    if (!findWaveDataChunk(intermediate, &dataChunk, &parseError))
        return failure(parseError);
    if (dataChunk.size == 0)
        return failure(translated("The source audio file contains no samples"));

    const qint64 blockAlign = static_cast<qint64>(m_wavOutputFormat.channels) * (m_wavOutputFormat.bitsPerSample / 8);
    quint64 outputDataSize = dataChunk.size;
    if (m_wavOutputFormat.maxFileSize > 0)
    {
        const quint64 maxDataSize = static_cast<quint64>(m_wavOutputFormat.maxFileSize - 44);
        quint64 alignedLimit = maxDataSize - (maxDataSize % static_cast<quint64>(blockAlign));
        // The RIFF pad byte is part of the final file size. Reserve room for
        // it as well, without splitting an audio frame.
        if (alignedLimit & 1U)
            alignedLimit -= static_cast<quint64>(blockAlign);
        outputDataSize = std::min(outputDataSize, alignedLimit);
    }
    if (outputDataSize == 0)
        return failure(translated("The maximum file size is too small for one audio frame"));

    QString headerError;
    const QByteArray header = WavHeader::makePcmHeader(
            static_cast<quint16>(m_wavOutputFormat.channels), static_cast<quint32>(m_wavOutputFormat.sampleRate),
            static_cast<quint16>(m_wavOutputFormat.bitsPerSample), outputDataSize, &headerError);
    if (header.isEmpty())
    {
        if (headerError.contains(QStringLiteral("RIFF size limit")))
            return failure(translated("The converted WAV file exceeds the RIFF size limit"));
        return failure(translated("Cannot construct a valid WAV header"));
    }

    const auto writeFinalData = [&](QIODevice &destination) -> QString
    {
        if (!writeAll(destination, header.constData(), header.size()))
            return destination.errorString();

        if (!intermediate.seek(dataChunk.offset))
            return translated("Cannot seek to the WAV audio data");

        QByteArray buffer(64 * 1024, '\0');
        quint64 remaining = outputDataSize;
        while (remaining > 0)
        {
            if (cancelRequested && cancelRequested->load())
                return translated("Conversion was cancelled");

            const qint64 requested = static_cast<qint64>(std::min<quint64>(remaining, buffer.size()));
            const qint64 count = intermediate.read(buffer.data(), requested);
            if (count <= 0)
                return translated("The converted WAV data is truncated");
            if (!writeAll(destination, buffer.constData(), count))
                return destination.errorString();
            remaining -= static_cast<quint64>(count);
        }

        if (outputDataSize & 1U)
        {
            const char padding = 0;
            if (!writeAll(destination, &padding, 1))
                return destination.errorString();
        }

        if (cancelRequested && cancelRequested->load())
            return translated("Conversion was cancelled");
        return {};
    };

    if (overwrite)
    {
        QSaveFile destination(destinationPath);
        destination.setDirectWriteFallback(false);
        if (!destination.open(QIODevice::WriteOnly))
            return failure(destination.errorString());

        const QString writeError = writeFinalData(destination);
        if (!writeError.isEmpty())
        {
            destination.cancelWriting();
            if (cancelRequested && cancelRequested->load())
                return cancelled();
            return failure(writeError);
        }
        if (cancelRequested && cancelRequested->load())
        {
            destination.cancelWriting();
            return cancelled();
        }

        if (!destination.commit())
            return failure(destination.errorString());
    }
    else
    {
        QTemporaryFile destination(
                QDir(destinationInfo.absolutePath()).filePath(QStringLiteral(".wavconverter-final-XXXXXX.wav")));
        destination.setAutoRemove(true);
        if (!destination.open())
            return failure(translated("Cannot create the final temporary WAV file"));

        const QString writeError = writeFinalData(destination);
        if (!writeError.isEmpty())
        {
            if (cancelRequested && cancelRequested->load())
                return cancelled();
            return failure(writeError);
        }
        if (cancelRequested && cancelRequested->load())
            return cancelled();

        if (!destination.flush())
            return failure(destination.errorString());
        destination.close();
        if (cancelRequested && cancelRequested->load())
            return cancelled();
        const QFileInfo currentDestinationInfo(destinationPath);
        if (currentDestinationInfo.exists() || currentDestinationInfo.isSymLink())
            return failure(translated("File already exists"));
        if (!destination.rename(destinationPath))
        {
            const QFileInfo finalDestinationInfo(destinationPath);
            if (finalDestinationInfo.exists() || finalDestinationInfo.isSymLink())
                return failure(translated("File already exists"));
            return failure(destination.errorString());
        }
        destination.setAutoRemove(false);
    }

    qCInfo(lcWavResampler) << "Converted" << inputFilePath << "to" << destinationPath;
    return { true, {}, false };
}
