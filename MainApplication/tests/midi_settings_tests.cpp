#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>
#include <QtTest>
#include <memory>

#include "midi_settings.h"

class MidiSettingsTests final : public QObject
{
    Q_OBJECT

private:
    std::unique_ptr<QTemporaryDir> m_workspace;

    bool writeFile(const QString &name, const QByteArray &data)
    {
        QFile file(QDir(m_workspace->path()).filePath(name));
        if (!file.open(QIODevice::WriteOnly) || file.write(data) != data.size())
            return false;
        file.close();
        return file.error() == QFileDevice::NoError;
    }

    QByteArray readFile(const QString &name)
    {
        QFile file(QDir(m_workspace->path()).filePath(name));
        if (!file.open(QIODevice::ReadOnly))
            return {};
        return file.readAll();
    }

private slots:
    void init()
    {
        m_workspace = std::make_unique<QTemporaryDir>();
        QVERIFY(m_workspace->isValid());
    }

    void loadsFirmwareLayoutsAndExposesKnownSettings()
    {
        QByteArray control(32, '\0');
        control[1] = char(9);
        control[2] = char(0);
        control[3] = char(42);
        control[4] = char(1);
        control[5] = char(43);
        QByteArray mappings(256, '\0');
        mappings[0] = char(2);
        mappings[1] = char(64);
        mappings[196] = char(1);
        mappings[197] = char(127);
        QVERIFY(writeFile(QStringLiteral("ctrl.ego"), control));
        QVERIFY(writeFile(QStringLiteral("midi_map.ego"), mappings));

        MidiSettingsController settings;
        settings.setWorkspacePath(m_workspace->path());
        QVERIFY2(settings.load(), qPrintable(settings.errorMessage()));

        QCOMPARE(settings.midiChannel(), 10);
        const QVariantList commands = settings.commands();
        QCOMPARE(commands.size(), 5);
        QCOMPARE(commands.at(0).toMap().value(QStringLiteral("type")).toInt(), 0);
        QCOMPARE(commands.at(0).toMap().value(QStringLiteral("value")).toInt(), 43);
        QCOMPARE(commands.at(1).toMap().value(QStringLiteral("type")).toInt(), 1);
        QCOMPARE(commands.at(1).toMap().value(QStringLiteral("value")).toInt(), 43);

        const QVariantList songs = settings.songMappings();
        QCOMPARE(songs.size(), 99);
        QCOMPARE(songs.at(0).toMap().value(QStringLiteral("type")).toInt(), 2);
        QCOMPARE(songs.at(0).toMap().value(QStringLiteral("value")).toInt(), 64);
        QCOMPARE(songs.at(98).toMap().value(QStringLiteral("type")).toInt(), 1);
        QCOMPARE(songs.at(98).toMap().value(QStringLiteral("value")).toInt(), 127);
    }

    void savesOnlyChangedControlFieldsAndPreservesReservedBytes()
    {
        QByteArray control(32, char(0xA5));
        control[1] = char(3);
        for (int i = 0; i < 5; ++i)
        {
            control[2 + i * 2] = char(i % 3);
            control[3 + i * 2] = char(10 + i);
        }
        QVERIFY(writeFile(QStringLiteral("ctrl.ego"), control));
        QVERIFY(writeFile(QStringLiteral("midi_map.ego"), QByteArray(256, '\0')));

        MidiSettingsController settings;
        settings.setWorkspacePath(m_workspace->path());
        QVERIFY(settings.load());
        QVERIFY(settings.setMidiChannel(16));
        QVERIFY(settings.setCommand(2, 2, 127));
        QVERIFY(settings.saveControlSettings());
        QVERIFY(!settings.controlDirty());

        const QByteArray saved = readFile(QStringLiteral("ctrl.ego"));
        QCOMPARE(saved.size(), 32);
        QCOMPARE(static_cast<quint8>(saved.at(1)), quint8(15));
        QCOMPARE(static_cast<quint8>(saved.at(6)), quint8(2));
        QCOMPARE(static_cast<quint8>(saved.at(7)), quint8(127));
        QCOMPARE(saved.left(1), control.left(1));
        QCOMPARE(saved.mid(12), control.mid(12));
        QCOMPARE(readFile(QStringLiteral("midi_map.ego")), QByteArray(256, '\0'));
    }

    void savesSongMappingsWithoutChangingReservedTail()
    {
        QByteArray mappings(256, char(0x5A));
        for (int i = 0; i < 99; ++i)
        {
            mappings[i * 2] = char(i % 3);
            mappings[i * 2 + 1] = char(i % 128);
        }
        QVERIFY(writeFile(QStringLiteral("ctrl.ego"), QByteArray(32, '\0')));
        QVERIFY(writeFile(QStringLiteral("midi_map.ego"), mappings));

        MidiSettingsController settings;
        settings.setWorkspacePath(m_workspace->path());
        QVERIFY(settings.load());
        QVERIFY(settings.setSongMapping(98, 0, 100));
        QVERIFY(settings.saveSongMappings());
        QVERIFY(!settings.mappingsDirty());

        const QByteArray saved = readFile(QStringLiteral("midi_map.ego"));
        QCOMPARE(saved.size(), 256);
        QCOMPARE(static_cast<quint8>(saved.at(196)), quint8(0));
        QCOMPARE(static_cast<quint8>(saved.at(197)), quint8(99));
        QCOMPARE(saved.mid(198), mappings.mid(198));
    }

    void persistsOneBasedProgramChangeValuesAsZeroBasedBytes()
    {
        QVERIFY(writeFile(QStringLiteral("ctrl.ego"), QByteArray(32, '\\0')));
        QVERIFY(writeFile(QStringLiteral("midi_map.ego"), QByteArray(256, '\\0')));

        MidiSettingsController settings;
        settings.setWorkspacePath(m_workspace->path());
        QVERIFY(settings.load());
        QCOMPARE(settings.midiChannel(), 1);
        QVERIFY(settings.setMidiChannel(16));
        QVERIFY(settings.setCommand(0, 0, 128));
        QVERIFY(settings.setSongMapping(98, 0, 1));
        QCOMPARE(settings.commands().at(0).toMap().value(QStringLiteral("value")).toInt(), 128);
        QCOMPARE(settings.songMappings().at(98).toMap().value(QStringLiteral("value")).toInt(), 1);
        QVERIFY(settings.saveControlSettings());
        QVERIFY(settings.saveSongMappings());

        QCOMPARE(static_cast<quint8>(readFile(QStringLiteral("ctrl.ego")).at(1)), quint8(15));
        QCOMPARE(static_cast<quint8>(readFile(QStringLiteral("ctrl.ego")).at(3)), quint8(127));
        QCOMPARE(static_cast<quint8>(readFile(QStringLiteral("midi_map.ego")).at(196)), quint8(0));
    }

    void missingFilesUseFirmwareZeroDefaultsUntilExplicitSave()
    {
        MidiSettingsController settings;
        settings.setWorkspacePath(m_workspace->path());
        QVERIFY2(settings.load(), qPrintable(settings.errorMessage()));
        QCOMPARE(settings.midiChannel(), 1);
        QCOMPARE(settings.commands().size(), 5);
        QCOMPARE(settings.songMappings().size(), 99);
        QVERIFY(!QFile::exists(QDir(m_workspace->path()).filePath(QStringLiteral("ctrl.ego"))));
        QVERIFY(!QFile::exists(QDir(m_workspace->path()).filePath(QStringLiteral("midi_map.ego"))));

        QVERIFY(settings.saveControlSettings());
        QCOMPARE(readFile(QStringLiteral("ctrl.ego")).size(), 32);
        QVERIFY(!QFile::exists(QDir(m_workspace->path()).filePath(QStringLiteral("midi_map.ego"))));
    }

    void reopeningReloadsDiskValuesAndDiscardsUnsavedEdits()
    {
        QByteArray control(32, '\\0');
        QByteArray mappings(256, '\\0');
        QVERIFY(writeFile(QStringLiteral("ctrl.ego"), control));
        QVERIFY(writeFile(QStringLiteral("midi_map.ego"), mappings));

        MidiSettingsController settings;
        settings.setWorkspacePath(m_workspace->path());
        QVERIFY(settings.load());
        QVERIFY(settings.setMidiChannel(5));
        QVERIFY(settings.setSongMapping(4, 1, 77));
        QVERIFY(settings.controlDirty());
        QVERIFY(settings.mappingsDirty());

        control[1] = char(11);
        mappings[8] = char(2);
        mappings[9] = char(91);
        QVERIFY(writeFile(QStringLiteral("ctrl.ego"), control));
        QVERIFY(writeFile(QStringLiteral("midi_map.ego"), mappings));

        QVERIFY(settings.load());
        QCOMPARE(settings.midiChannel(), 12);
        QCOMPARE(settings.songMappings().at(4).toMap().value(QStringLiteral("type")).toInt(), 2);
        QCOMPARE(settings.songMappings().at(4).toMap().value(QStringLiteral("value")).toInt(), 91);
        QVERIFY(!settings.controlDirty());
        QVERIFY(!settings.mappingsDirty());
    }

    void failedReloadInvalidatesPreviousInMemorySettings()
    {
        QVERIFY(writeFile(QStringLiteral("ctrl.ego"), QByteArray(32, '\\0')));
        QVERIFY(writeFile(QStringLiteral("midi_map.ego"), QByteArray(256, '\\0')));

        MidiSettingsController settings;
        settings.setWorkspacePath(m_workspace->path());
        QVERIFY(settings.load());
        QVERIFY(settings.setMidiChannel(8));
        QVERIFY(settings.controlDirty());

        QVERIFY(writeFile(QStringLiteral("ctrl.ego"), QByteArray(31, char(0x55))));
        QVERIFY(!settings.load());
        QVERIFY(!settings.loaded());
        QVERIFY(!settings.controlDirty());
        QVERIFY(!settings.mappingsDirty());
    }

    void rejectsTruncatedFilesWithoutReplacingExistingData()
    {
        const QByteArray truncated(31, char(0x33));
        QVERIFY(writeFile(QStringLiteral("ctrl.ego"), truncated));
        QVERIFY(writeFile(QStringLiteral("midi_map.ego"), QByteArray(256, '\0')));

        MidiSettingsController settings;
        settings.setWorkspacePath(m_workspace->path());
        QVERIFY(!settings.load());
        QVERIFY(!settings.errorMessage().isEmpty());
        QCOMPARE(readFile(QStringLiteral("ctrl.ego")), truncated);
    }

    void rejectsInvalidFirmwareFieldValuesWithoutChangingFiles()
    {
        QByteArray control(32, '\\0');
        QByteArray mappings(256, '\\0');
        control[1] = char(16);
        QVERIFY(writeFile(QStringLiteral("ctrl.ego"), control));
        QVERIFY(writeFile(QStringLiteral("midi_map.ego"), mappings));

        MidiSettingsController settings;
        settings.setWorkspacePath(m_workspace->path());
        QVERIFY(!settings.load());
        QCOMPARE(readFile(QStringLiteral("ctrl.ego")), control);

        control[1] = char(0);
        control[2] = char(3);
        QVERIFY(writeFile(QStringLiteral("ctrl.ego"), control));
        QVERIFY(!settings.load());
        QCOMPARE(readFile(QStringLiteral("ctrl.ego")), control);

        control[2] = char(0);
        mappings[196] = char(3);
        QVERIFY(writeFile(QStringLiteral("ctrl.ego"), control));
        QVERIFY(writeFile(QStringLiteral("midi_map.ego"), mappings));
        QVERIFY(!settings.load());
        QCOMPARE(readFile(QStringLiteral("midi_map.ego")), mappings);
    }

    void refusesToReplaceNonFileDestinationOnSave()
    {
        QVERIFY(writeFile(QStringLiteral("ctrl.ego"), QByteArray(32, '\\0')));
        QVERIFY(writeFile(QStringLiteral("midi_map.ego"), QByteArray(256, '\\0')));

        MidiSettingsController settings;
        settings.setWorkspacePath(m_workspace->path());
        QVERIFY(settings.load());
        QVERIFY(settings.setMidiChannel(5));

        QVERIFY(QFile::remove(QDir(m_workspace->path()).filePath(QStringLiteral("ctrl.ego"))));
        QVERIFY(QDir(m_workspace->path()).mkdir(QStringLiteral("ctrl.ego")));
        QVERIFY(!settings.saveControlSettings());
        QVERIFY(settings.controlDirty());
        QVERIFY(QFileInfo(QDir(m_workspace->path()).filePath(QStringLiteral("ctrl.ego"))).isDir());
    }

    void rejectsInvalidSettingsAndDoesNotPersistThem()
    {
        QVERIFY(writeFile(QStringLiteral("ctrl.ego"), QByteArray(32, '\0')));
        QVERIFY(writeFile(QStringLiteral("midi_map.ego"), QByteArray(256, '\0')));

        MidiSettingsController settings;
        settings.setWorkspacePath(m_workspace->path());
        QVERIFY(settings.load());
        QVERIFY(!settings.setMidiChannel(-1));
        QVERIFY(!settings.setMidiChannel(0));
        QVERIFY(!settings.setMidiChannel(17));
        QVERIFY(settings.setMidiChannel(16));
        QVERIFY(!settings.setCommand(0, 3, 10));
        QVERIFY(!settings.setCommand(0, 1, 128));
        QVERIFY(!settings.setCommand(0, 0, 0));
        QVERIFY(!settings.setCommand(0, 0, 129));
        QVERIFY(!settings.setSongMapping(-1, 0, 10));
        QVERIFY(!settings.setSongMapping(99, 0, 10));
        QVERIFY(!settings.setSongMapping(0, 2, 128));
        QVERIFY(!settings.setSongMapping(0, 0, 0));
        QVERIFY(!settings.setSongMapping(0, 0, 129));
        QCOMPARE(settings.midiChannel(), 16);
        QCOMPARE(static_cast<quint8>(readFile(QStringLiteral("ctrl.ego")).at(1)), quint8(0));
    }
};

QTEST_GUILESS_MAIN(MidiSettingsTests)
#include "midi_settings_tests.moc"
