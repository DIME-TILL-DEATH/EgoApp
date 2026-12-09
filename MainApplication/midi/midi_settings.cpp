#include "midi_settings.h"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QVariantMap>
#include <utility>
namespace
{
constexpr int MidiChannelOffset = 1;
constexpr int FirstCommandOffset = 2;
constexpr int MessageTypeCount = 3;
constexpr int MidiValueMaximum = 127;
}
MidiSettingsController::MidiSettingsController(QObject *parent)
    : QObject(parent)
    , m_controlData(ControlFileSize, '\0')
    , m_mappingData(MappingFileSize, '\0')
{
}

QString MidiSettingsController::workspacePath() const
{
    return m_workspacePath;
}
void MidiSettingsController::setWorkspacePath(const QString &path)
{
    const QString normalized = path.isEmpty() ? QString() : QDir(path).absolutePath();
    if (m_workspacePath == normalized)
        return;
    m_workspacePath = normalized;
    m_loaded = false;
    m_controlData.fill('\0');
    m_mappingData.fill('\0');
    setControlDirty(false);
    setMappingsDirty(false);
    setErrorMessage({});
    emit workspacePathChanged();
    emit loadedChanged();
    emit midiChannelChanged();
    emit commandsChanged();
    emit songMappingsChanged();
}
int MidiSettingsController::midiChannel() const
{
    return m_controlData.size() == ControlFileSize
            ? static_cast<int>(static_cast<quint8>(m_controlData.at(MidiChannelOffset))) + 1
            : 1;
}
QVariantList MidiSettingsController::commands() const
{
    QVariantList result;
    result.reserve(CommandCount);
    for (int i = 0; i < CommandCount; ++i)
    {
        const int offset = FirstCommandOffset + i * 2;
        QString commandName;
        switch (i)
        {
        case 0:
            commandName = tr("Play");
            break;
        case 1:
            commandName = tr("Pause");
            break;
        case 2:
            commandName = tr("Stop");
            break;
        case 3:
            commandName = tr("Next song");
            break;
        case 4:
            commandName = tr("Previous song");
            break;
        }
        const int type = static_cast<quint8>(m_controlData.at(offset));
        const int rawValue = static_cast<quint8>(m_controlData.at(offset + 1));
        result.append(QVariantMap { { QStringLiteral("name"), commandName },
                                    { QStringLiteral("type"), type },
                                    { QStringLiteral("value"), rawValue + (type == 0 ? 1 : 0) } });
    }
    return result;
}
QVariantList MidiSettingsController::songMappings() const
{
    QVariantList result;
    result.reserve(SongCount);
    for (int i = 0; i < SongCount; ++i)
    {
        const int offset = i * 2;
        const int type = static_cast<quint8>(m_mappingData.at(offset));
        const int rawValue = static_cast<quint8>(m_mappingData.at(offset + 1));
        result.append(QVariantMap { { QStringLiteral("songNumber"), i + 1 },
                                    { QStringLiteral("type"), type },
                                    { QStringLiteral("value"), rawValue + (type == 0 ? 1 : 0) } });
    }
    return result;
}
bool MidiSettingsController::loaded() const
{
    return m_loaded;
}

bool MidiSettingsController::controlDirty() const
{
    return m_controlDirty;
}

bool MidiSettingsController::mappingsDirty() const
{
    return m_mappingsDirty;
}

QString MidiSettingsController::errorMessage() const
{
    return m_errorMessage;
}
bool MidiSettingsController::load()
{
    const bool wasLoaded = m_loaded;
    m_loaded = false;
    m_controlData.fill('\0');
    m_mappingData.fill('\0');
    setControlDirty(false);
    setMappingsDirty(false);
    if (wasLoaded)
        emit loadedChanged();
    emit midiChannelChanged();
    emit commandsChanged();
    emit songMappingsChanged();

    if (m_workspacePath.isEmpty() || !QDir(m_workspacePath).exists() || !QDir(m_workspacePath).isReadable())
    {
        setErrorMessage(tr("Select an active workspace before loading MIDI settings."));
        return false;
    }
    QByteArray controlData, mappingData;
    QString error;
    if (!readSettingsFile(QStringLiteral("ctrl.ego"), ControlFileSize, &controlData, &error)
        || !validateControlData(controlData, &error)
        || !readSettingsFile(QStringLiteral("midi_map.ego"), MappingFileSize, &mappingData, &error)
        || !validateMappingData(mappingData, &error))
    {
        setErrorMessage(error);
        return false;
    }
    m_controlData = std::move(controlData);
    m_mappingData = std::move(mappingData);
    m_loaded = true;
    setErrorMessage({});
    emit loadedChanged();
    emit midiChannelChanged();
    emit commandsChanged();
    emit songMappingsChanged();
    return true;
}
bool MidiSettingsController::setMidiChannel(int channel)
{
    if (!m_loaded || channel < 1 || channel > 16)
        return false;
    if (midiChannel() == channel)
        return true;
    m_controlData[MidiChannelOffset] = static_cast<char>(channel - 1);
    setControlDirty(true);
    emit midiChannelChanged();

    return true;
}
bool MidiSettingsController::setCommand(int commandIndex, int type, int value)
{
    if (!m_loaded || commandIndex < 0 || commandIndex >= CommandCount || type < 0 || type >= MessageTypeCount
        || value < (type == 0 ? 1 : 0) || value > (type == 0 ? 128 : MidiValueMaximum))
        return false;
    const int offset = FirstCommandOffset + commandIndex * 2;
    const int storedValue = value - (type == 0 ? 1 : 0);
    if (static_cast<quint8>(m_controlData.at(offset)) == type
        && static_cast<quint8>(m_controlData.at(offset + 1)) == storedValue)
        return true;
    m_controlData[offset] = static_cast<char>(type);
    m_controlData[offset + 1] = static_cast<char>(storedValue);
    setControlDirty(true);
    emit commandsChanged();
    return true;
}
bool MidiSettingsController::setSongMapping(int songIndex, int type, int value)
{
    if (!m_loaded || songIndex < 0 || songIndex >= SongCount || type < 0 || type >= MessageTypeCount || value < 0
        || value < (type == 0 ? 1 : 0) || value > (type == 0 ? 128 : MidiValueMaximum))
        return false;
    const int offset = songIndex * 2;
    const int storedValue = value - (type == 0 ? 1 : 0);
    if (static_cast<quint8>(m_mappingData.at(offset)) == type
        && static_cast<quint8>(m_mappingData.at(offset + 1)) == storedValue)
        return true;
    m_mappingData[offset] = static_cast<char>(type);
    m_mappingData[offset + 1] = static_cast<char>(storedValue);
    setMappingsDirty(true);
    emit songMappingsChanged();
    return true;
}
bool MidiSettingsController::saveControlSettings()
{
    QString error;
    if (!m_loaded || !validateControlData(m_controlData, &error)
        || !writeSettingsFile(QStringLiteral("ctrl.ego"), m_controlData, &error))
    {
        setErrorMessage(error.isEmpty() ? tr("MIDI control settings are not loaded.") : error);
        return false;
    }
    setControlDirty(false);
    setErrorMessage({});
    return true;
}
bool MidiSettingsController::saveSongMappings()
{
    QString error;
    if (!m_loaded || !validateMappingData(m_mappingData, &error)
        || !writeSettingsFile(QStringLiteral("midi_map.ego"), m_mappingData, &error))
    {
        setErrorMessage(error.isEmpty() ? tr("MIDI song mappings are not loaded.") : error);
        return false;
    }
    setMappingsDirty(false);
    setErrorMessage({});
    return true;
}
void MidiSettingsController::setErrorMessage(const QString &message)
{
    if (m_errorMessage == message)
        return;
    m_errorMessage = message;
    emit errorMessageChanged();
}
void MidiSettingsController::setControlDirty(bool dirty)
{
    if (m_controlDirty == dirty)
        return;
    m_controlDirty = dirty;
    emit controlDirtyChanged();
}
void MidiSettingsController::setMappingsDirty(bool dirty)
{
    if (m_mappingsDirty == dirty)
        return;
    m_mappingsDirty = dirty;
    emit mappingsDirtyChanged();
}
bool MidiSettingsController::validateControlData(const QByteArray &data, QString *error)
{
    if (data.size() != ControlFileSize)
    {
        if (error)
            *error = MidiSettingsController::tr("ctrl.ego must contain exactly 32 bytes.");
        return false;
    }
    if (static_cast<quint8>(data.at(MidiChannelOffset)) > 15)
    {
        if (error)
            *error = MidiSettingsController::tr("ctrl.ego contains an invalid MIDI channel.");
        return false;
    }
    for (int i = 0; i < CommandCount; ++i)
    {
        const int offset = FirstCommandOffset + i * 2;
        if (static_cast<quint8>(data.at(offset)) >= MessageTypeCount
            || static_cast<quint8>(data.at(offset + 1)) > MidiValueMaximum)
        {
            if (error)
                *error = MidiSettingsController::tr("ctrl.ego contains an invalid MIDI command.");
            return false;
        }
    }
    return true;
}
bool MidiSettingsController::validateMappingData(const QByteArray &data, QString *error)
{
    if (data.size() != MappingFileSize)
    {
        if (error)
            *error = MidiSettingsController::tr("midi_map.ego must contain exactly 256 bytes.");
        return false;
    }
    for (int i = 0; i < SongCount; ++i)
    {
        const int offset = i * 2;
        if (static_cast<quint8>(data.at(offset)) >= MessageTypeCount
            || static_cast<quint8>(data.at(offset + 1)) > MidiValueMaximum)
        {
            if (error)
                *error = MidiSettingsController::tr("midi_map.ego contains an invalid song mapping.");
            return false;
        }
    }
    return true;
}
bool MidiSettingsController::readSettingsFile(const QString &fileName, int expectedSize, QByteArray *data,
                                              QString *error) const
{
    const QString path = QDir(m_workspacePath).filePath(fileName);
    const QFileInfo info(path);
    if (info.isSymLink())
    {
        if (error)
            *error = tr("%1 must not be a symbolic link.").arg(fileName);
        return false;
    }
    if (!info.exists())
    {
        *data = QByteArray(expectedSize, '\0');
        return true;
    }
    if (!info.isFile())
    {
        if (error)
            *error = tr("%1 is not a regular file.").arg(fileName);
        return false;
    }
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
    {
        if (error)
            *error = tr("Can't read %1: %2").arg(fileName, file.errorString());
        return false;
    }
    const QByteArray contents = file.readAll();
    if (file.error() != QFileDevice::NoError || contents.size() != expectedSize)
    {
        if (error)
            *error = tr("%1 must contain exactly %2 bytes.").arg(fileName).arg(expectedSize);
        return false;
    }
    *data = contents;
    return true;
}
bool MidiSettingsController::writeSettingsFile(const QString &fileName, const QByteArray &data, QString *error) const
{
    if (m_workspacePath.isEmpty() || !QDir(m_workspacePath).exists())
    {
        if (error)
            *error = tr("The active workspace is unavailable.");
        return false;
    }
    const QString path = QDir(m_workspacePath).filePath(fileName);
    const QFileInfo oldInfo(path);
    if (oldInfo.isSymLink() || (oldInfo.exists() && !oldInfo.isFile()))
    {
        if (error)
            *error = tr("%1 is not a regular file.").arg(fileName);
        return false;
    }
    QSaveFile file(path);
    file.setDirectWriteFallback(false);
    if (!file.open(QIODevice::WriteOnly))
    {
        if (error)
            *error = tr("Can't write %1: %2").arg(fileName, file.errorString());
        return false;
    }
    if (file.write(data) != data.size())
    {
        if (error)
            *error = tr("Can't write the complete %1 file: %2").arg(fileName, file.errorString());
        file.cancelWriting();
        return false;
    }
    if (oldInfo.exists() && !file.setPermissions(oldInfo.permissions()))
    {
        if (error)
            *error = tr("Can't preserve permissions for %1.").arg(fileName);
        file.cancelWriting();
        return false;
    }
    if (!file.commit())
    {
        if (error)
            *error = tr("Can't replace %1: %2").arg(fileName, file.errorString());
        return false;
    }
    return true;
}
