#ifndef MIDI_SETTINGS_FILE_H
#define MIDI_SETTINGS_FILE_H

#include <QByteArray>

class MidiSettingsFile final
{
public:
    static constexpr int ControlFileSize = 32;
    static constexpr int MappingFileSize = 256;
    static constexpr int CommandCount = 5;
    static constexpr int SongCount = 99;

    enum class ValidationError
    {
        None,
        InvalidSize,
        InvalidMidiChannel,
        InvalidMessageType,
        InvalidMessageValue
    };

    static bool validateControlData(const QByteArray &data, ValidationError *error = nullptr);
    static bool validateMappingData(const QByteArray &data, ValidationError *error = nullptr);
    static int midiChannel(const QByteArray &data);
    static void setMidiChannel(QByteArray &data, int channel);
    static int commandType(const QByteArray &data, int index);
    static int commandValue(const QByteArray &data, int index);
    static bool setCommand(QByteArray &data, int index, int type, int value);
    static int songMappingType(const QByteArray &data, int index);
    static int songMappingValue(const QByteArray &data, int index);
    static bool setSongMapping(QByteArray &data, int index, int type, int value);
    static bool isValidMessage(int type, int displayValue);
    static int displayValue(int type, int storedValue);
    static int storedValue(int type, int displayValue);
};

#endif // MIDI_SETTINGS_FILE_H
