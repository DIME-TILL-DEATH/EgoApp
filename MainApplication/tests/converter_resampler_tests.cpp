#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>
#include <QtTest>

#include <atomic>
#include <chrono>
#include <thread>

#include "resampler.h"
#include "wavheader.h"

namespace
{
bool writeInputWav(const QString &path, quint32 sampleRate = 22050, quint16 channels = 1, quint16 bits = 16,
                   int dataSize = 4096)
{
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly))
        return false;
    const QByteArray header = WavHeader::makePcmHeader(channels, sampleRate, bits, dataSize);
    if (header.size() != 44 || file.write(header) != header.size())
        return false;
    const QByteArray samples(dataSize, '\0');
    return file.write(samples) == samples.size();
}

quint16 littleEndian16(const QByteArray &data, int offset)
{
    return static_cast<quint16>(static_cast<quint8>(data.at(offset)))
            | (static_cast<quint16>(static_cast<quint8>(data.at(offset + 1))) << 8);
}

quint32 littleEndian32(const QByteArray &data, int offset)
{
    return static_cast<quint32>(static_cast<quint8>(data.at(offset)))
            | (static_cast<quint32>(static_cast<quint8>(data.at(offset + 1))) << 8)
            | (static_cast<quint32>(static_cast<quint8>(data.at(offset + 2))) << 16)
            | (static_cast<quint32>(static_cast<quint8>(data.at(offset + 3))) << 24);
}
}

class ConverterResamplerTests final : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase()
    {
        if (!Resampler::isAvailable())
            QSKIP("The SoX runtime library is not available in this environment");
    }

    void convertsMono22050ToStereo44100()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString input = directory.filePath(QStringLiteral("mono.wav"));
        const QString output = directory.filePath(QStringLiteral("stereo.wav"));
        QVERIFY(writeInputWav(input));

        Resampler resampler;
        const ResampleResult result = resampler.convertFile(input, output);
        QVERIFY2(result.ok, qPrintable(result.error));

        QFile file(output);
        QVERIFY(file.open(QIODevice::ReadOnly));
        const QByteArray header = file.read(44);
        QCOMPARE(header.mid(0, 4), QByteArrayLiteral("RIFF"));
        QCOMPARE(header.mid(8, 4), QByteArrayLiteral("WAVE"));
        QCOMPARE(littleEndian32(header, 24), quint32(44100));
        QCOMPARE(littleEndian16(header, 22), quint16(2));
        QCOMPARE(littleEndian16(header, 34), quint16(16));
        QVERIFY(littleEndian32(header, 40) > 0);
        QCOMPARE(littleEndian32(header, 40) % 4, quint32(0));
    }

    void truncatesAtAlignedMaximumSize()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString input = directory.filePath(QStringLiteral("long.wav"));
        const QString output = directory.filePath(QStringLiteral("limited.wav"));
        QVERIFY(writeInputWav(input, 44100, 2, 16, 8192));

        WavFormat format;
        format.maxFileSize = 2048;
        Resampler resampler;
        resampler.setOutputFormat(format);
        const ResampleResult result = resampler.convertFile(input, output);
        QVERIFY2(result.ok, qPrintable(result.error));

        const QFileInfo outputInfo(output);
        QCOMPARE(outputInfo.size(), qint64(2048));
        QFile file(output);
        QVERIFY(file.open(QIODevice::ReadOnly));
        const QByteArray header = file.read(44);
        QCOMPARE(littleEndian32(header, 40), quint32(2004));
        QCOMPARE(littleEndian32(header, 40) % 4, quint32(0));
    }

    void maximumFileSizeIncludesOddDataPadding()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString input = directory.filePath(QStringLiteral("odd-limited.wav"));
        const QString output = directory.filePath(QStringLiteral("odd-limited-output.wav"));
        QVERIFY(writeInputWav(input, 44100, 1, 16, 8192));

        WavFormat format;
        format.channels = 1;
        format.bitsPerSample = 24;
        format.maxFileSize = 101;
        Resampler resampler;
        resampler.setOutputFormat(format);
        const ResampleResult result = resampler.convertFile(input, output);
        QVERIFY2(result.ok, qPrintable(result.error));

        QFile file(output);
        QVERIFY(file.open(QIODevice::ReadOnly));
        const QByteArray header = file.read(44);
        const quint32 dataSize = littleEndian32(header, 40);
        QCOMPARE(dataSize % 3, quint32(0));
        QCOMPARE(dataSize % 2, quint32(0));
        QVERIFY(file.size() <= format.maxFileSize);
    }

    void preservesOddDataPaddingInTheFinalWav()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString input = directory.filePath(QStringLiteral("odd.wav"));
        const QString output = directory.filePath(QStringLiteral("odd-output.wav"));
        QVERIFY(writeInputWav(input, 44100, 1, 16, 6));

        WavFormat format;
        format.channels = 1;
        format.bitsPerSample = 24;
        Resampler resampler;
        resampler.setOutputFormat(format);
        const ResampleResult result = resampler.convertFile(input, output);
        QVERIFY2(result.ok, qPrintable(result.error));

        QFile file(output);
        QVERIFY(file.open(QIODevice::ReadOnly));
        const QByteArray header = file.read(44);
        const quint32 dataSize = littleEndian32(header, 40);
        QCOMPARE(dataSize, quint32(9));
        QCOMPARE(littleEndian32(header, 4), quint32(46));
        QCOMPARE(file.size(), qint64(54));
        QVERIFY(file.seek(53));
        QCOMPARE(file.read(1), QByteArray(1, '\0'));
    }

    void unlimitedOutputIsNotTruncatedAtLegacyUiDefault()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString input = directory.filePath(QStringLiteral("large.wav"));
        const QString output = directory.filePath(QStringLiteral("unlimited.wav"));
        QVERIFY(writeInputWav(input, 44100, 2, 16, 65536));

        WavFormat format;
        format.maxFileSize = 0;
        Resampler resampler;
        resampler.setOutputFormat(format);
        const ResampleResult result = resampler.convertFile(input, output);
        QVERIFY2(result.ok, qPrintable(result.error));
        QVERIFY2(QFileInfo(output).size() > 30000, "Unlimited output was truncated to the former UI default");
    }

    void convertsSameNamedInputsFromDifferentFoldersWithoutTemporaryCollision()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString firstFolder = directory.filePath(QStringLiteral("first"));
        const QString secondFolder = directory.filePath(QStringLiteral("second"));
        const QString outputFolder = directory.filePath(QStringLiteral("output"));
        QVERIFY(QDir().mkpath(firstFolder));
        QVERIFY(QDir().mkpath(secondFolder));
        QVERIFY(QDir().mkpath(outputFolder));

        const QString firstInput = QDir(firstFolder).filePath(QStringLiteral("shared.wav"));
        const QString secondInput = QDir(secondFolder).filePath(QStringLiteral("shared.wav"));
        const QString firstOutput = QDir(outputFolder).filePath(QStringLiteral("first.wav"));
        const QString secondOutput = QDir(outputFolder).filePath(QStringLiteral("second.wav"));
        QVERIFY(writeInputWav(firstInput));
        QVERIFY(writeInputWav(secondInput, 44100, 2, 16, 8192));

        Resampler resampler;
        const ResampleResult firstResult = resampler.convertFile(firstInput, firstOutput);
        QVERIFY2(firstResult.ok, qPrintable(firstResult.error));
        const ResampleResult secondResult = resampler.convertFile(secondInput, secondOutput);
        QVERIFY2(secondResult.ok, qPrintable(secondResult.error));

        QVERIFY(QFileInfo(firstOutput).size() > 44);
        QVERIFY(QFileInfo(secondOutput).size() > 44);
        const QStringList temporaryFiles = QDir(outputFolder)
                                                   .entryList({ QStringLiteral(".wavconverter-*") },
                                                              QDir::Files | QDir::Hidden | QDir::NoDotAndDotDot);
        QVERIFY(temporaryFiles.isEmpty());
    }

    void rejectsMalformedInputsAndLeavesNoTemporaryFiles()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QStringList names = { QStringLiteral("empty.wav"), QStringLiteral("one-byte.wav"),
                                    QStringLiteral("header-only.wav") };
        QFile empty(directory.filePath(names.at(0)));
        QVERIFY(empty.open(QIODevice::WriteOnly));
        empty.close();

        QFile oneByte(directory.filePath(names.at(1)));
        QVERIFY(oneByte.open(QIODevice::WriteOnly));
        QCOMPARE(oneByte.write("x", 1), qint64(1));
        oneByte.close();

        QFile headerOnly(directory.filePath(names.at(2)));
        QVERIFY(headerOnly.open(QIODevice::WriteOnly));
        const QByteArray emptyHeader = WavHeader::makePcmHeader(2, 44100, 16, 0);
        QCOMPARE(headerOnly.write(emptyHeader), qint64(44));
        headerOnly.close();

        Resampler resampler;
        for (const QString &name : names)
        {
            const QString input = directory.filePath(name);
            const QString output = directory.filePath(name + QStringLiteral(".out.wav"));
            const ResampleResult result = resampler.convertFile(input, output);
            QVERIFY2(!result.ok, qPrintable(name + QStringLiteral(": ") + result.error));
            QVERIFY(!QFileInfo::exists(output));
        }

        const QStringList files = QDir(directory.path()).entryList(QDir::Files | QDir::Hidden | QDir::NoDotAndDotDot);
        QCOMPARE(files.size(), names.size());
    }

    void refusesSourceOverwriteAndExistingDestination()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString input = directory.filePath(QStringLiteral("source.wav"));
        QVERIFY(writeInputWav(input));

        Resampler resampler;
        const ResampleResult sameFile = resampler.convertFile(input, input, true);
        QVERIFY(!sameFile.ok);

        const QString destination = directory.filePath(QStringLiteral("existing.wav"));
        QFile existing(destination);
        QVERIFY(existing.open(QIODevice::WriteOnly));
        QCOMPARE(existing.write("preserve", 8), qint64(8));
        existing.close();

        const ResampleResult result = resampler.convertFile(input, destination);
        QVERIFY(!result.ok);
        QVERIFY(existing.open(QIODevice::ReadOnly));
        QCOMPARE(existing.readAll(), QByteArrayLiteral("preserve"));
        existing.close();

        const ResampleResult overwriteResult = resampler.convertFile(input, destination, true);
        QVERIFY2(overwriteResult.ok, qPrintable(overwriteResult.error));
        QVERIFY(existing.open(QIODevice::ReadOnly));
        QCOMPARE(existing.read(4), QByteArrayLiteral("RIFF"));
    }

    void cancelsSoXFlowBeforeTheEntireInputIsProcessed()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());

        const QString input = directory.filePath(QStringLiteral("long.wav"));
        const QString output = directory.filePath(QStringLiteral("cancelled.wav"));
        constexpr quint32 dataSize = 256U * 1024U * 1024U;
        QFile inputFile(input);
        QVERIFY(inputFile.open(QIODevice::WriteOnly));
        const QByteArray header = WavHeader::makePcmHeader(2, 44100, 16, dataSize);
        QCOMPARE(inputFile.write(header), qint64(header.size()));
        QVERIFY(inputFile.resize(static_cast<qint64>(header.size()) + dataSize));
        inputFile.close();

        std::atomic_bool cancelRequested { false };
        std::thread cancellation([&cancelRequested]
                                 {
                                     std::this_thread::sleep_for(std::chrono::milliseconds(10));
                                     cancelRequested.store(true);
                                 });

        Resampler resampler;
        QElapsedTimer elapsed;
        elapsed.start();
        const ResampleResult result = resampler.convertFile(input, output, false, &cancelRequested);
        cancellation.join();

        QVERIFY(result.cancelled);
        QVERIFY(!result.ok);
        QVERIFY2(elapsed.elapsed() < 2000, "SoX cancellation did not interrupt the active effects flow promptly");
        QVERIFY(!QFileInfo::exists(output));
        QCOMPARE(QDir(directory.path()).entryList({ QStringLiteral(".wavconverter-*") },
                                                  QDir::Files | QDir::Hidden | QDir::NoDotAndDotDot).size(),
                 0);
    }

    void supportsUnicodePaths()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString input = directory.filePath(QString::fromUtf8("аудио-🎧.wav"));
        const QString output = directory.filePath(QString::fromUtf8("готово-🎵.wav"));
        QVERIFY(writeInputWav(input));

        Resampler resampler;
        const ResampleResult result = resampler.convertFile(input, output);
        QVERIFY2(result.ok, qPrintable(result.error));
        QVERIFY(QFileInfo::exists(output));
    }
};

QTEST_GUILESS_MAIN(ConverterResamplerTests)
#include "converter_resampler_tests.moc"
