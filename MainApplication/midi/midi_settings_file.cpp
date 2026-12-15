#include "midi_settings_file.h"

#include <QtGlobal>

namespace
{
constexpr int ChannelOffset = 1;
constexpr int FirstCommandOffset = 2;
constexpr int MessageWidth = 2;
constexpr int MessageTypeCount = 3;
constexpr int ValueMaximum = 127;

void setError(MidiSettingsFile::ValidationError *out, MidiSettingsFile::ValidationError value)
{
    if (out)
        *out = value;
}
} // namespace

bool MidiSettingsFile::validateControlData(const QByteArray &data, ValidationError *error)
{
    setError(error, ValidationError::None);
    if (data.size() != ControlFileSize)
    {
        setError(error, ValidationError::InvalidSize);
        return false;
    }
    if (static_cast<quint8>(data.at(ChannelOffset)) > 15)
    {
        setError(error, ValidationError::InvalidMidiChannel);
        return false;
    }
    for (int i = 0; i < CommandCount; ++i)
    {
        const int offset = FirstCommandOffset + i * MessageWidth;
        if (static_cast<quint8>(data.at(offset)) >= MessageTypeCount)
        {
            setError(error, ValidationError::InvalidMessageType);
            return false;
        }
        if (static_cast<quint8>(data.at(offset + 1)) > ValueMaximum)
        {
            setError(error, ValidationError::InvalidMessageValue);
            return false;
        }
    }
    return true;
}

bool MidiSettingsFile::validateMappingData(const QByteArray &data, ValidationError *error)
{
    setError(error, ValidationError::None);
    if (data.size() != MappingFileSize)
    {
        setError(error, ValidationError::InvalidSize);
        return false;
    }
    for (int i = 0; i < SongCount; ++i)
    {
        const int offset = i * MessageWidth;
        if (static_cast<quint8>(data.at(offset)) >= MessageTypeCount)
        {
            setError(error, ValidationError::InvalidMessageType);
            return false;
        }
        if (static_cast<quint8>(data.at(offset + 1)) > ValueMaximum)
        {
            setError(error, ValidationError::InvalidMessageValue);
            return false;
        }
    }
    return true;
}

int MidiSettingsFile::midiChannel(const QByteArray &data)
{
    return data.size() == ControlFileSize ? static_cast<int>(static_cast<quint8>(data.at(ChannelOffset))) + 1 : 1;
}

void MidiSettingsFile::setMidiChannel(QByteArray &data, int channel)
{
    if (data.size() == ControlFileSize && channel >= 1 && channel <= 16)
        data[ChannelOffset] = static_cast<char>(channel - 1);
}

int MidiSettingsFile::commandType(const QByteArray &data, int index)
{
    if (data.size() != ControlFileSize || index < 0 || index >= CommandCount)
        return 0;
    const int offset = FirstCommandOffset + index * MessageWidth;
    return static_cast<int>(static_cast<quint8>(data.at(offset)));
}

int MidiSettingsFile::commandValue(const QByteArray &data, int index)
{
    if (data.size() != ControlFileSize || index < 0 || index >= CommandCount)
        return 0;
    const int offset = FirstCommandOffset + index * MessageWidth + 1;
    return static_cast<int>(static_cast<quint8>(data.at(offset)));
}

bool MidiSettingsFile::setCommand(QByteArray &data, int index, int type, int value)
{
    if (index < 0 || index >= CommandCount || data.size() != ControlFileSize || !isValidMessage(type, value))
        return false;
    const int offset = FirstCommandOffset + index * MessageWidth;
    data[offset] = static_cast<char>(type);
    data[offset + 1] = static_cast<char>(storedValue(type, value));
    return true;
}

int MidiSettingsFile::songMappingType(const QByteArray &data, int index)
{
    if (data.size() != MappingFileSize || index < 0 || index >= SongCount)
        return 0;
    const int offset = index * MessageWidth;
    return static_cast<int>(static_cast<quint8>(data.at(offset)));
}

int MidiSettingsFile::songMappingValue(const QByteArray &data, int index)
{
    if (data.size() != MappingFileSize || index < 0 || index >= SongCount)
        return 0;
    const int offset = index * MessageWidth + 1;
    return static_cast<int>(static_cast<quint8>(data.at(offset)));
}

bool MidiSettingsFile::setSongMapping(QByteArray &data, int index, int type, int value)
{
    if (index < 0 || index >= SongCount || data.size() != MappingFileSize || !isValidMessage(type, value))
        return false;
    const int offset = index * MessageWidth;
    data[offset] = static_cast<char>(type);
    data[offset + 1] = static_cast<char>(storedValue(type, value));
    return true;
}

bool MidiSettingsFile::isValidMessage(int type, int value)
{
    if (type < 0 || type >= MessageTypeCount)
        return false;
    return type == 0 ? value >= 1 && value <= 128 : value >= 0 && value <= ValueMaximum;
}

int MidiSettingsFile::displayValue(int type, int value)
{
    return value + (type == 0 ? 1 : 0);
}

int MidiSettingsFile::storedValue(int type, int value)
{
    return value - (type == 0 ? 1 : 0);
}
