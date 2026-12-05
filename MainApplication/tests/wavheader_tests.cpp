#include <limits>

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

    void rejectsRiffSizeOverflow()
    {
        QString error;
        const QByteArray header = WavHeader::makePcmHeader(2, 44100, 16,
                                                           static_cast<quint64>(std::numeric_limits<quint32>::max()),
                                                           &error);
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
