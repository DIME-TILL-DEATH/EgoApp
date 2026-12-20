#ifndef MIDI_SETTINGS_FILE_H
#define MIDI_SETTINGS_FILE_H

#include <QByteArray>

// Pure binary-format contract for ctrl.ego and midi_map.ego.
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

    // Structural and field validation.
    static bool validateControlData(const QByteArray &data, ValidationError *error = nullptr);
    static bool validateMappingData(const QByteArray &data, ValidationError *error = nullptr);
    static bool isValidMessage(int type, int displayValue);

    // Global channel and command mappings.
    static int midiChannel(const QByteArray &data);
    static void setMidiChannel(QByteArray &data, int channel);
    static int commandType(const QByteArray &data, int index);
    static int commandValue(const QByteArray &data, int index);
    static bool setCommand(QByteArray &data, int index, int type, int value);

    // Per-song mappings.
    static int songMappingType(const QByteArray &data, int index);
    static int songMappingValue(const QByteArray &data, int index);
    static bool setSongMapping(QByteArray &data, int index, int type, int value);

    // Conversion between stored and UI values.
    static int displayValue(int type, int storedValue);
    static int storedValue(int type, int displayValue);
};

#endif // MIDI_SETTINGS_FILE_H
