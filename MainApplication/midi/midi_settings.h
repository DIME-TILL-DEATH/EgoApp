#ifndef MIDI_SETTINGS_H
#define MIDI_SETTINGS_H
#include <QByteArray>
#include <QObject>
#include <QString>
#include <QVariantList>
#include "midi_settings_file.h"

class MidiSettingsController final : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString workspacePath READ workspacePath NOTIFY workspacePathChanged FINAL)
    Q_PROPERTY(int midiChannel READ midiChannel NOTIFY midiChannelChanged FINAL)
    Q_PROPERTY(QVariantList commands READ commands NOTIFY commandsChanged FINAL)
    Q_PROPERTY(QVariantList songMappings READ songMappings NOTIFY songMappingsChanged FINAL)
    Q_PROPERTY(bool loaded READ loaded NOTIFY loadedChanged FINAL)
    Q_PROPERTY(bool controlDirty READ controlDirty NOTIFY controlDirtyChanged FINAL)
    Q_PROPERTY(bool mappingsDirty READ mappingsDirty NOTIFY mappingsDirtyChanged FINAL)
    Q_PROPERTY(QString errorMessage READ errorMessage NOTIFY errorMessageChanged FINAL)

public:
    explicit MidiSettingsController(QObject *parent = nullptr);

    // Workspace and exposed settings state.
    QString workspacePath() const;
    void setWorkspacePath(const QString &path);
    int midiChannel() const;
    QVariantList commands() const;
    QVariantList songMappings() const;
    bool loaded() const;
    bool controlDirty() const;
    bool mappingsDirty() const;
    QString errorMessage() const;

    // Load, edit, and persist the two independent settings files.
    Q_INVOKABLE bool load();
    Q_INVOKABLE bool setMidiChannel(int channel);
    Q_INVOKABLE bool setCommand(int commandIndex, int type, int value);
    Q_INVOKABLE bool setSongMapping(int songIndex, int type, int value);
    Q_INVOKABLE bool saveControlSettings();
    Q_INVOKABLE bool saveSongMappings();

signals:
    void workspacePathChanged();
    void midiChannelChanged();
    void commandsChanged();
    void songMappingsChanged();
    void loadedChanged();
    void controlDirtyChanged();
    void mappingsDirtyChanged();
    void errorMessageChanged();

private:
    // Current workspace data and dirty/load state.
    QString m_workspacePath;
    QByteArray m_controlData;
    QByteArray m_mappingData;
    bool m_loaded { false };
    bool m_controlDirty { false };
    bool m_mappingsDirty { false };
    QString m_errorMessage;

    // Validation, persistence, and state notification helpers.
    void setErrorMessage(const QString &message);
    void setControlDirty(bool dirty);
    void setMappingsDirty(bool dirty);
    QString validationErrorMessage(MidiSettingsFile::ValidationError error, const QString &fileName) const;
    bool readSettingsFile(const QString &fileName, int expectedSize, QByteArray *data, QString *error) const;
    bool writeSettingsFile(const QString &fileName, const QByteArray &data, QString *error) const;
};
#endif // MIDI_SETTINGS_H
