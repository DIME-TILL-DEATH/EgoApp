#include "wavheader.h"

#include <limits>
#include <QtTest>

class WavHeaderTests final : public QObject
{
    Q_OBJECT

private slots:
    void canonical44100Stereo16BitHeader()
    {
        QByteArray header;
        QString error;
        QVERIFY2(WavHeader::makePcmHeader(2, 44100, 16, 0, &header, &error), qPrintable(error));
        const QByteArray expected = QByteArray::fromHex(
            "524946462400000057415645666d7420100000000100020044ac000010b1020004001000"
            "6461746100000000");
        QCOMPARE(header, expected);
        QCOMPARE(header.size(), WavHeader::HeaderSize);
    }

    void oddDataSizeIncludesRiffPadding()
    {
        QByteArray header;
        QVERIFY(WavHeader::makePcmHeader(1, 44100, 16, 5, &header));
        QCOMPARE(header.mid(4, 4), QByteArray::fromHex("2a000000"));
        QCOMPARE(header.mid(40, 4), QByteArray::fromHex("05000000"));
    }

    void rejectsRiffOverflow()
    {
        QByteArray header("stale");
        QString error;
        QVERIFY(!WavHeader::makePcmHeader(
            2, 44100, 16, static_cast<quint64>(std::numeric_limits<quint32>::max()) - 35, &header, &error));
        QVERIFY(header.isEmpty());
        QVERIFY(!error.isEmpty());
    }

    void rejectsInvalidFormat()
    {
        QByteArray header;
        QString error;
        QVERIFY(!WavHeader::makePcmHeader(3, 44100, 16, 0, &header, &error));
        QVERIFY(header.isEmpty());
        QVERIFY(!error.isEmpty());
    }
};

QTEST_GUILESS_MAIN(WavHeaderTests)
#include "wavheader_tests.moc"
