import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ApplicationWindow {
    id: midiSettingsWindow

    width: 760
    height: Math.max(minimumHeight, midiSettingsContent.implicitHeight + 32)
    minimumWidth: 620
    minimumHeight: 420
    visible: false
    modality: Qt.NonModal
    title: qsTr("MIDI settings")

    property var settings: UiCore.midiSettings
    property bool allowClose: false
    property int selectedSongNumber: 1
    property var selectedSongMapping: settings.songMappings.length >= selectedSongNumber ? settings.songMappings[selectedSongNumber - 1] : ({
            "type": 0,
            "value": 1
        })
    property bool hasUnsavedChanges: settings.controlDirty || settings.mappingsDirty

    function saveAllSettings() {
        if (settings.controlDirty && !settings.saveControlSettings())
            return false;
        if (settings.mappingsDirty && !settings.saveSongMappings())
            return false;
        return true;
    }

    ColumnLayout {
        id: midiSettingsContent
        objectName: "midiSettingsContent"
        anchors.fill: parent
        anchors.margins: 12
        spacing: 8

        Label {
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
            font.bold: true
            objectName: "midiFirmwareWarning"
            font.pointSize: 14
            color: palette.text
            text: qsTr("Configured MIDI commands are executed only on EgoGIG firmware version 1.04.01 and newer.")
        }

        GroupBox {
            Layout.fillWidth: true
            title: qsTr("MIDI channel and transport commands")

            ColumnLayout {
                anchors.fill: parent
                spacing: 4

                RowLayout {
                    Label {
                        text: qsTr("MIDI channel")
                    }
                    SpinBox {
                        from: 1
                        to: 16
                        value: midiSettingsWindow.settings.midiChannel
                        enabled: midiSettingsWindow.settings.loaded
                        onValueModified: midiSettingsWindow.settings.setMidiChannel(value)
                    }
                }

                Repeater {
                    objectName: "midiCommandRepeater"
                    model: midiSettingsWindow.settings.commands

                    delegate: RowLayout {
                        required property int index
                        readonly property int commandIndex: index
                        required property var modelData

                        Layout.fillWidth: true

                        Label {
                            Layout.preferredWidth: 120
                            text: modelData.name
                        }

                        ComboBox {
                            id: commandType
                            objectName: "midiCommandType" + commandIndex
                            Layout.fillWidth: true
                            model: [qsTr("Program Change"), qsTr("Control Change"), qsTr("Note")]
                            currentIndex: modelData.type
                            enabled: midiSettingsWindow.settings.loaded

                            onActivated: function (activatedIndex) {
                                if (activatedIndex === 0 && commandValue.value === 0)
                                    commandValue.value = 1;
                                else if (activatedIndex !== 0 && commandValue.value > 127)
                                    commandValue.value = 127;
                                midiSettingsWindow.settings.setCommand(commandIndex, activatedIndex, commandValue.value);
                            }
                        }

                        SpinBox {
                            id: commandValue
                            from: commandType.currentIndex === 0 ? 1 : 0
                            to: commandType.currentIndex === 0 ? 128 : 127
                            value: modelData.value
                            enabled: midiSettingsWindow.settings.loaded
                            onValueModified: midiSettingsWindow.settings.setCommand(commandIndex, commandType.currentIndex, value)
                        }
                    }
                }
            }
        }

        GroupBox {
            Layout.fillWidth: true
            title: qsTr("Song number mappings")

            RowLayout {
                anchors.fill: parent
                spacing: 8

                Label {
                    text: qsTr("Song number")
                }

                SpinBox {
                    id: songNumberSpinBox
                    objectName: "midiSongNumberSpinBox"
                    from: 1
                    to: 99
                    editable: true
                    value: midiSettingsWindow.selectedSongNumber
                    enabled: midiSettingsWindow.settings.loaded

                    onValueModified: midiSettingsWindow.selectedSongNumber = value
                }

                ComboBox {
                    id: mappingType
                    objectName: "midiSongMappingType"
                    Layout.fillWidth: true
                    model: [qsTr("Program Change"), qsTr("Control Change"), qsTr("Note")]
                    currentIndex: midiSettingsWindow.selectedSongMapping.type
                    enabled: midiSettingsWindow.settings.loaded

                    onActivated: function (activatedIndex) {
                        if (activatedIndex === 0 && mappingValue.value === 0)
                            mappingValue.value = 1;
                        else if (activatedIndex !== 0 && mappingValue.value > 127)
                            mappingValue.value = 127;
                        midiSettingsWindow.settings.setSongMapping(midiSettingsWindow.selectedSongNumber - 1, activatedIndex, mappingValue.value);
                    }
                }

                SpinBox {
                    id: mappingValue
                    objectName: "midiSongMappingValue"
                    from: mappingType.currentIndex === 0 ? 1 : 0
                    to: mappingType.currentIndex === 0 ? 128 : 127
                    value: midiSettingsWindow.selectedSongMapping.value
                    enabled: midiSettingsWindow.settings.loaded

                    onValueModified: midiSettingsWindow.settings.setSongMapping(midiSettingsWindow.selectedSongNumber - 1, mappingType.currentIndex, value)
                }
            }
        }

        Label {
            Layout.fillWidth: true
            visible: midiSettingsWindow.settings.errorMessage.length > 0
            wrapMode: Text.WordWrap
            color: palette.text
            text: midiSettingsWindow.settings.errorMessage
        }

        RowLayout {
            Layout.fillWidth: true

            Item {
                Layout.fillWidth: true
            }

            Button {
                objectName: "midiSettingsSaveButton"
                text: qsTr("Save")
                enabled: midiSettingsWindow.settings.loaded && midiSettingsWindow.hasUnsavedChanges
                onClicked: midiSettingsWindow.saveAllSettings()
            }

            Button {
                text: qsTr("Close")
                onClicked: midiSettingsWindow.close()
            }
        }
    }

    AppDialog {
        id: unsavedChangesDialog
        objectName: "unsavedChangesDialog"
        width: Math.min(480, midiSettingsWindow.width - 80)
        parent: Overlay.overlay
        anchors.centerIn: parent
        modal: true
        title: qsTr("Unsaved changes")

        contentItem: Label {
            width: Math.min(420, midiSettingsWindow.width - 80)
            wrapMode: Text.WordWrap
            text: qsTr("You have unsaved MIDI settings. Do you want to save them before closing?")
        }

        footer: RowLayout {
            spacing: 8

            Item {
                Layout.fillWidth: true
            }

            Button {
                text: qsTr("Save")
                onClicked: {
                    if (midiSettingsWindow.saveAllSettings()) {
                        unsavedChangesDialog.close();
                        midiSettingsWindow.allowClose = true;
                        midiSettingsWindow.close();
                    }
                }
            }

            Button {
                objectName: "unsavedDiscardButton"
                text: qsTr("Discard")
                onClicked: {
                    unsavedChangesDialog.close();
                    midiSettingsWindow.allowClose = true;
                    midiSettingsWindow.close();
                }
            }

            Button {
                objectName: "unsavedCancelButton"
                text: qsTr("Cancel")
                onClicked: unsavedChangesDialog.close()
            }
        }
    }

    onVisibleChanged: {
        if (visible)
            settings.load();
    }

    onClosing: function (close) {
        if (allowClose) {
            allowClose = false;
            return;
        }
        if (hasUnsavedChanges) {
            close.accepted = false;
            unsavedChangesDialog.open();
        }
    }
}
