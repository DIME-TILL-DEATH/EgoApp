#include <QtTest>

#include "midi_settings_file.h"

class MidiSettingsFileTests final : public QObject
{
    Q_OBJECT

private slots:

    void validatesFileSizesAndDefinedFields()
    {
        MidiSettingsFile::ValidationError error = MidiSettingsFile::ValidationError::None;
        QVERIFY(MidiSettingsFile::validateControlData(QByteArray(32, '\0'), &error));
        QVERIFY(MidiSettingsFile::validateMappingData(QByteArray(256, '\0'), &error));
        QVERIFY(!MidiSettingsFile::validateControlData(QByteArray(31, '\0'), &error));
        QCOMPARE(error, MidiSettingsFile::ValidationError::InvalidSize);

        QByteArray control(32, char(0xA5));
        control[1] = 15;
        for (int i = 0; i < 5; ++i)
        {
            control[2 + i * 2] = char(i % 3);
            control[3 + i * 2] = 127;
        }
        QVERIFY(MidiSettingsFile::validateControlData(control));
        control[1] = 16;
        QVERIFY(!MidiSettingsFile::validateControlData(control, &error));
        QCOMPARE(error, MidiSettingsFile::ValidationError::InvalidMidiChannel);
        control[1] = 0;
        control[2] = 3;
        QVERIFY(!MidiSettingsFile::validateControlData(control, &error));
        QCOMPARE(error, MidiSettingsFile::ValidationError::InvalidMessageType);
        control[2] = 0;
        control[3] = char(128);
        QVERIFY(!MidiSettingsFile::validateControlData(control, &error));
        QCOMPARE(error, MidiSettingsFile::ValidationError::InvalidMessageValue);

        QByteArray mappings(256, '\0');
        QVERIFY(MidiSettingsFile::validateMappingData(mappings, &error));
        QVERIFY(!MidiSettingsFile::validateMappingData(QByteArray(255, '\0'), &error));
        QCOMPARE(error, MidiSettingsFile::ValidationError::InvalidSize);
        mappings[0] = 3;
        QVERIFY(!MidiSettingsFile::validateMappingData(mappings, &error));
        QCOMPARE(error, MidiSettingsFile::ValidationError::InvalidMessageType);
        mappings[0] = 0;
        mappings[1] = char(128);
        QVERIFY(!MidiSettingsFile::validateMappingData(mappings, &error));
        QCOMPARE(error, MidiSettingsFile::ValidationError::InvalidMessageValue);
    }

    void convertsProgramChangeValues()
    {
        QCOMPARE(MidiSettingsFile::displayValue(0, 0), 1);
        QCOMPARE(MidiSettingsFile::displayValue(0, 127), 128);
        QCOMPARE(MidiSettingsFile::storedValue(0, 1), 0);
        QCOMPARE(MidiSettingsFile::storedValue(0, 128), 127);
        QCOMPARE(MidiSettingsFile::displayValue(1, 0), 0);
        QCOMPARE(MidiSettingsFile::storedValue(2, 127), 127);
        QVERIFY(MidiSettingsFile::isValidMessage(0, 128));
        QVERIFY(!MidiSettingsFile::isValidMessage(0, 0));
        QVERIFY(!MidiSettingsFile::isValidMessage(3, 10));
        QVERIFY(!MidiSettingsFile::isValidMessage(1, 128));
    }

    void updatesControlAndMappingsPreservingReservedBytes()
    {
        QByteArray control(32, char(0xA5));
        control[1] = 0;
        for (int i = 0; i < 5; ++i)
        {
            control[2 + i * 2] = char(i % 3);
            control[3 + i * 2] = char(i);
        }
        const QByteArray reservedControl = control.left(1) + control.mid(12);
        QCOMPARE(MidiSettingsFile::midiChannel(control), 1);
        MidiSettingsFile::setMidiChannel(control, 16);
        QVERIFY(MidiSettingsFile::setCommand(control, 4, 0, 128));
        QCOMPARE(MidiSettingsFile::midiChannel(control), 16);
        QCOMPARE(MidiSettingsFile::commandValue(control, 4), 127);
        QCOMPARE(control.left(1) + control.mid(12), reservedControl);
        QVERIFY(!MidiSettingsFile::setCommand(control, -1, 0, 1));
        QCOMPARE(MidiSettingsFile::commandType(control, -1), 0);
        QCOMPARE(MidiSettingsFile::commandValue(control, 2147483647), 0);
        QVERIFY(!MidiSettingsFile::setCommand(control, 0, 0, 0));

        QByteArray mappings(256, char(0x5A));
        for (int i = 0; i < 99; ++i)
        {
            mappings[i * 2] = char(i % 3);
            mappings[i * 2 + 1] = char(i % 128);
        }
        const QByteArray reservedTail = mappings.mid(198);
        QVERIFY(MidiSettingsFile::setSongMapping(mappings, 98, 0, 100));
        QCOMPARE(MidiSettingsFile::songMappingValue(mappings, 98), 99);
        QCOMPARE(mappings.mid(198), reservedTail);
        QVERIFY(!MidiSettingsFile::setSongMapping(mappings, 99, 0, 1));
        QCOMPARE(MidiSettingsFile::songMappingType(mappings, -1), 0);
        QCOMPARE(MidiSettingsFile::songMappingValue(mappings, 2147483647), 0);
    }
};

QTEST_GUILESS_MAIN(MidiSettingsFileTests)
#include "midi_settings_file_tests.moc"
