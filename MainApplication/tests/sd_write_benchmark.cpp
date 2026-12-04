#include "mediaimportservice.h"

#include <QCommandLineParser>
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

#ifdef EGOGIG_HAS_SOX
#include "resampler.h"
#endif

#include <algorithm>
#include <memory>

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
               qint64 *readSecondsMs, QString *error)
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
        *readSecondsMs = timer.elapsed();
    return true;
}

Measurement runScenario(const Scenario &scenario, int repeat,
                        const QString &runDirectory, qint64 payloadBytes,
                        const QByteArray &pattern, const QByteArray &expectedHash,
                        bool keepFiles)
{
    Measurement measurement;
    const QString filePath = QDir(runDirectory).filePath(
        QStringLiteral("%1_%2.wav").arg(scenario.name).arg(repeat));
    const QByteArray placeholder(WavHeaderSize, '\0');
    const QByteArray finalHeader = makeWavHeader(payloadBytes);

    QElapsedTimer totalTimer;
    totalTimer.start();
    QElapsedTimer phaseTimer;

    qint64 payloadWriteMs = 0;
    qint64 finalizeMs = 0;
    qint64 flushMs = 0;
    qint64 closeOrCommitMs = 0;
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
            payloadWriteMs = phaseTimer.elapsed();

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
                    finalizeMs = phaseTimer.elapsed();
                    phaseTimer.start();
                    if (!finalizeFile.flush())
                        error = finalizeFile.errorString();
                    flushMs = phaseTimer.elapsed();
                    phaseTimer.start();
                    finalizeFile.close();
                    closeOrCommitMs = phaseTimer.elapsed();
                    success = error.isEmpty();
                }
            }
        }
    }
    else if (scenario.mode == WriterMode::QFileSingleOpen)
    {
        QFile file(filePath);
        if (!file.open(QIODevice::ReadWrite | QIODevice::NewOnly))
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
            payloadWriteMs = phaseTimer.elapsed();

            if (success)
            {
                phaseTimer.start();
                success = file.seek(0)
                    && writeAll(file, finalHeader.constData(), finalHeader.size(), &error);
                finalizeMs = phaseTimer.elapsed();
            }

            if (success)
            {
                phaseTimer.start();
                success = file.flush();
                flushMs = phaseTimer.elapsed();
                if (!success)
                    error = file.errorString();
            }

            phaseTimer.start();
            file.close();
            closeOrCommitMs = phaseTimer.elapsed();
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
        else if (!writeAll(*reinterpret_cast<QIODevice *>(nullptr), nullptr, 0, nullptr))
        {
            // Unreachable placeholder avoided below: WavOutputFile intentionally
            // exposes only the production writer contract, not QIODevice.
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
                payloadWriteMs = phaseTimer.elapsed();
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
                finalizeMs = phaseTimer.elapsed();
            }

            if (success)
            {
                phaseTimer.start();
                success = file->flush();
                flushMs = phaseTimer.elapsed();
                if (!success)
                    error = file->errorString();
            }

            if (success)
            {
                phaseTimer.start();
                success = file->commit();
                closeOrCommitMs = phaseTimer.elapsed();
                if (!success)
                    error = file->errorString();
            }
            else
            {
                file->cancelWriting();
            }
        }
    }

    const qint64 totalMs = totalTimer.elapsed();
    qint64 readbackMs = 0;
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

    if (success && !keepFiles)
    {
        if (!QFile::remove(filePath))
            measurement.json.insert(QStringLiteral("cleanup_warning"),
                                    QStringLiteral("Could not remove test file: ") + filePath);
    }
    else if (!success)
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

    const QString outputPath = QDir(runDirectory).filePath(QStringLiteral("legacy_sox_output.wav"));
    Resampler resampler;
    const WavFormat format{2, 44100, 16, 0};
    resampler.setOutputFormat(format);

    QElapsedTimer timer;
    timer.start();
    const bool converted = resampler.convertFile(inputPath, outputPath);
    const qint64 elapsedMs = timer.elapsed();

    QFile output(outputPath);
    if (!converted || !output.open(QIODevice::ReadOnly) || output.size() <= WavHeaderSize)
    {
        *error = QStringLiteral("Legacy SoX conversion did not produce a readable WAV");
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
    QCommandLineOption keepOption(QStringLiteral("keep-files"),
        QStringLiteral("Keep generated WAV files for manual inspection."));
    QCommandLineOption soxInputOption(QStringLiteral("sox-input"),
        QStringLiteral("Optional source audio file for the legacy SoX converter measurement."),
        QStringLiteral("file"));
    parser.addOption(targetOption);
    parser.addOption(sizeOption);
    parser.addOption(repeatsOption);
    parser.addOption(chunksOption);
    parser.addOption(keepOption);
    parser.addOption(soxInputOption);
    parser.process(app);

    const QString targetRoot = parser.value(targetOption);
    if (targetRoot.isEmpty())
    {
        QTextStream(stderr) << "ERROR: specify --target-dir, for example /Volumes/SD_EGO\n";
        return 2;
    }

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
        {QStringLiteral("qt_version"), QStringLiteral(QT_VERSION_STR)},
        {QStringLiteral("os"), QSysInfo::prettyProductName()},
        {QStringLiteral("kernel"), QSysInfo::kernelType() + QLatin1Char(' ') + QSysInfo::kernelVersion()},
        {QStringLiteral("cpu_architecture"), QSysInfo::currentCpuArchitecture()},
        {QStringLiteral("build_abi"), QSysInfo::buildAbi()},
        {QStringLiteral("target_root"), rootInfo.absoluteFilePath()},
        {QStringLiteral("volume_name"), QString::fromUtf8(storage.name())},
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
        {QStringLiteral("keep_files"), parser.isSet(keepOption)},
        {QStringLiteral("notes"), QJsonArray{
             QStringLiteral("Only a new unique EgoAppQtBenchmark_* directory is created inside --target-dir."),
             QStringLiteral("Generated WAV files are removed after successful verification unless --keep-files is set."),
             QStringLiteral("No raw device access, formatting, partition changes, or existing user files are used."),
             QStringLiteral("QSaveFile is created by MediaImportService::createWavOutputFile(), the production writer factory."),
             QStringLiteral("The production WAV sequence is placeholder header, streamed PCM writes, seek/header rewrite, flush, commit."),
             QStringLiteral("QFile uses Qt's default buffering; the legacy case opens/appends/closes once per chunk."),
             QStringLiteral("Readback is for integrity verification only; macOS cache makes its speed unsuitable as an SD read benchmark."),
             QStringLiteral("Qt flush/commit timings are reported separately; this does not add an fsync that production code does not perform."),
             QStringLiteral("Synthetic PCM payload isolates output-file behavior from audio decoding.")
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
    for (int i = 0; i < qMin(2, chunkSizes.size()); ++i)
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
                scenario, repeat, runDirectory, payloadBytes, pattern, expectedHash,
                parser.isSet(keepOption));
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
