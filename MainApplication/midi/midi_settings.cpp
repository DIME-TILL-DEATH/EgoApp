#include "midi_settings.h"
#include "midi_settings_file.h"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QVariantMap>
#include <utility>
MidiSettingsController::MidiSettingsController(QObject *parent)
    : QObject(parent)
    , m_controlData(MidiSettingsFile::ControlFileSize, '\0')
    , m_mappingData(MidiSettingsFile::MappingFileSize, '\0')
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
    return MidiSettingsFile::midiChannel(m_controlData);
}
QVariantList MidiSettingsController::commands() const
{
    QVariantList result;
    result.reserve(MidiSettingsFile::CommandCount);
    for (int i = 0; i < MidiSettingsFile::CommandCount; ++i)
    {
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
        const int type = MidiSettingsFile::commandType(m_controlData, i);
        const int rawValue = MidiSettingsFile::commandValue(m_controlData, i);
        result.append(QVariantMap { { QStringLiteral("name"), commandName },
                                    { QStringLiteral("type"), type },
                                    { QStringLiteral("value"), MidiSettingsFile::displayValue(type, rawValue) } });
    }
    return result;
}
QVariantList MidiSettingsController::songMappings() const
{
    QVariantList result;
    result.reserve(MidiSettingsFile::SongCount);
    for (int i = 0; i < MidiSettingsFile::SongCount; ++i)
    {
        const int type = MidiSettingsFile::songMappingType(m_mappingData, i);
        const int rawValue = MidiSettingsFile::songMappingValue(m_mappingData, i);
        result.append(QVariantMap { { QStringLiteral("songNumber"), i + 1 },
                                    { QStringLiteral("type"), type },
                                    { QStringLiteral("value"), MidiSettingsFile::displayValue(type, rawValue) } });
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
    MidiSettingsFile::ValidationError validationError = MidiSettingsFile::ValidationError::None;
    QString error;
    if (!readSettingsFile(QStringLiteral("ctrl.ego"), MidiSettingsFile::ControlFileSize, &controlData, &error))
    {
        setErrorMessage(error);
        return false;
    }
    if (!MidiSettingsFile::validateControlData(controlData, &validationError))
    {
        setErrorMessage(validationErrorMessage(validationError, QStringLiteral("ctrl.ego")));
        return false;
    }
    if (!readSettingsFile(QStringLiteral("midi_map.ego"), MidiSettingsFile::MappingFileSize, &mappingData, &error))
    {
        setErrorMessage(error);
        return false;
    }
    if (!MidiSettingsFile::validateMappingData(mappingData, &validationError))
    {
        setErrorMessage(validationErrorMessage(validationError, QStringLiteral("midi_map.ego")));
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
    MidiSettingsFile::setMidiChannel(m_controlData, channel);
    setControlDirty(true);
    emit midiChannelChanged();

    return true;
}
bool MidiSettingsController::setCommand(int commandIndex, int type, int value)
{
    if (!m_loaded || commandIndex < 0 || commandIndex >= MidiSettingsFile::CommandCount
        || !MidiSettingsFile::isValidMessage(type, value))
        return false;
    if (MidiSettingsFile::commandType(m_controlData, commandIndex) == type
        && MidiSettingsFile::commandValue(m_controlData, commandIndex) == MidiSettingsFile::storedValue(type, value))
        return true;
    MidiSettingsFile::setCommand(m_controlData, commandIndex, type, value);
    setControlDirty(true);
    return true;
}
bool MidiSettingsController::setSongMapping(int songIndex, int type, int value)
{
    if (!m_loaded || songIndex < 0 || songIndex >= MidiSettingsFile::SongCount
        || !MidiSettingsFile::isValidMessage(type, value))
        return false;
    if (MidiSettingsFile::songMappingType(m_mappingData, songIndex) == type
        && MidiSettingsFile::songMappingValue(m_mappingData, songIndex) == MidiSettingsFile::storedValue(type, value))
        return true;
    MidiSettingsFile::setSongMapping(m_mappingData, songIndex, type, value);
    setMappingsDirty(true);
    emit songMappingsChanged();
    return true;
}
bool MidiSettingsController::saveControlSettings()
{
    QString error;
    MidiSettingsFile::ValidationError validationError = MidiSettingsFile::ValidationError::None;
    if (!m_loaded || !MidiSettingsFile::validateControlData(m_controlData, &validationError)
        || !writeSettingsFile(QStringLiteral("ctrl.ego"), m_controlData, &error))
    {
        if (error.isEmpty())
            error = MidiSettingsFile::validationErrorMessage(validationError, QStringLiteral("ctrl.ego"));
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
    MidiSettingsFile::ValidationError validationError = MidiSettingsFile::ValidationError::None;
    if (!m_loaded || !MidiSettingsFile::validateMappingData(m_mappingData, &validationError)
        || !writeSettingsFile(QStringLiteral("midi_map.ego"), m_mappingData, &error))
    {
        if (error.isEmpty())
            error = MidiSettingsFile::validationErrorMessage(validationError, QStringLiteral("midi_map.ego"));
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
QString MidiSettingsController::validationErrorMessage(MidiSettingsFile::ValidationError error,
                                                       const QString &fileName) const
{
    switch (error)
    {
    case MidiSettingsFile::ValidationError::InvalidSize:
        return fileName == QStringLiteral("ctrl.ego") ? tr("ctrl.ego must contain exactly 32 bytes.")
                                                      : tr("midi_map.ego must contain exactly 256 bytes.");
    case MidiSettingsFile::ValidationError::InvalidMidiChannel:
        return tr("ctrl.ego contains an invalid MIDI channel.");
    case MidiSettingsFile::ValidationError::InvalidMessageType:
    case MidiSettingsFile::ValidationError::InvalidMessageValue:
        return fileName == QStringLiteral("ctrl.ego") ? tr("ctrl.ego contains an invalid MIDI command.")
                                                      : tr("midi_map.ego contains an invalid song mapping.");
    case MidiSettingsFile::ValidationError::None:
        break;
    }
    return {};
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
