#include <limits>

#include <QBuffer>
#include <QtTest>

#include "wavheader.h"

class WavHeaderTests final : public QObject
{
    Q_OBJECT

private slots:

    void pcmHeaderMatchesGoldenBytes()
    {
        const QByteArray expected = QByteArray::fromHex(
                "524946462400000057415645666d7420100000000100020044ac000010b10200040010006461746100000000");
        QCOMPARE(WavHeader::makePcmHeader(2, 44100, 16, 0), expected);
        QCOMPARE(expected.size(), 44);
    }

    void oddDataSizeIncludesRiffPaddingButNotDataPadding()
    {
        QString error;
        const QByteArray header = WavHeader::makePcmHeader(1, 44100, 16, 1, &error);

        QVERIFY2(error.isEmpty(), qPrintable(error));
        QCOMPARE(header.size(), 44);
        QCOMPARE(static_cast<quint8>(header.at(4)), quint8(38));
        QCOMPARE(static_cast<quint8>(header.at(40)), quint8(1));
    }

    void readsPcmDuration()
    {
        QByteArray wav = WavHeader::makePcmHeader(1, 8000, 8, 12000);
        wav.append(QByteArray(12000, '\0'));
        QBuffer input(&wav);
        QVERIFY(input.open(QIODevice::ReadOnly));
        const auto duration = WavHeader::readPcmDurationMs(input);
        QVERIFY(duration.has_value());
        QCOMPARE(*duration, qint64(1500));
    }

    void readsOddMetadataChunk()
    {
        QByteArray wav = WavHeader::makePcmHeader(1, 1000, 8, 1000);
        wav.insert(12, QByteArray::fromHex("4a554e4b0300000061626300"));
        wav[4] = char(0x18);
        wav[5] = char(0x04);
        wav.append(QByteArray(1000, '\0'));
        QBuffer input(&wav);
        QVERIFY(input.open(QIODevice::ReadOnly));
        const auto duration = WavHeader::readPcmDurationMs(input);
        QVERIFY(duration.has_value());
        QCOMPARE(*duration, qint64(1000));
    }

    void rejectsTruncatedAndInvalidPcm()
    {
        QByteArray wav = WavHeader::makePcmHeader(2, 44100, 16, 176400);
        QBuffer input(&wav);
        QVERIFY(input.open(QIODevice::ReadOnly));
        QVERIFY(!WavHeader::readPcmDurationMs(input).has_value());
        wav.append(QByteArray(176400, '\0'));
        wav[32] = 0;
        QVERIFY(!WavHeader::readPcmDurationMs(input).has_value());
    }

    void zeroDurationIsKnown()
    {
        QByteArray wav = WavHeader::makePcmHeader(2, 44100, 16, 0);
        QBuffer input(&wav);
        QVERIFY(input.open(QIODevice::ReadOnly));
        const auto duration = WavHeader::readPcmDurationMs(input);
        QVERIFY(duration.has_value());
        QCOMPARE(*duration, qint64(0));
    }

    void rejectsRiffSizeOverflow()
    {
        QString error;
        const quint64 tooLarge = std::numeric_limits<quint32>::max();
        const QByteArray header = WavHeader::makePcmHeader(2, 44100, 16, tooLarge, &error);
        QVERIFY(header.isEmpty());
        QVERIFY(!error.isEmpty());
    }

    void rejectsInvalidFormat()
    {
        QString error;
        QVERIFY(WavHeader::makePcmHeader(0, 44100, 16, 0, &error).isEmpty());
        QVERIFY(!error.isEmpty());
    }
};

QTEST_GUILESS_MAIN(WavHeaderTests)
#include "wavheader_tests.moc"
