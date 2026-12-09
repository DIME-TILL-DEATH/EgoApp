import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ApplicationWindow {
    id: midiSettingsWindow
    width: 760
    height: 720
    minimumWidth: 620
    minimumHeight: 520
    visible: false
    modality: Qt.NonModal
    title: qsTr("MIDI settings")
    property var settings: UiCore.midiSettings
    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 16
        spacing: 12
        Label {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            font.bold: true
            color: palette.text
            text: qsTr("Configured MIDI commands are executed only on EgoGIG firmware version 1.04.01 and newer.")
        }
        GroupBox {
            Layout.fillWidth: true
            title: qsTr("MIDI channel and transport commands")
            ColumnLayout {
                anchors.fill: parent
                spacing: 8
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
                    model: midiSettingsWindow.settings.commands
                    delegate: RowLayout {
                        required property int index
                        required property var modelData
                        Layout.fillWidth: true
                        Label {
                            Layout.preferredWidth: 120
                            text: modelData.name
                        }
                        ComboBox {
                            id: commandType
                            Layout.fillWidth: true
                            model: [qsTr("Program Change"), qsTr("Control Change"), qsTr("Note")]
                            currentIndex: modelData.type
                            enabled: midiSettingsWindow.settings.loaded
                            onActivated: {
                                if (currentIndex === 0 && commandValue.value === 0)
                                    commandValue.value = 1;
                                else if (currentIndex !== 0 && commandValue.value > 127)
                                    commandValue.value = 127;
                                midiSettingsWindow.settings.setCommand(index, currentIndex, commandValue.value);
                            }
                        }
                        SpinBox {
                            id: commandValue
                            from: commandType.currentIndex === 0 ? 1 : 0
                            to: commandType.currentIndex === 0 ? 128 : 127
                            value: modelData.value
                            enabled: midiSettingsWindow.settings.loaded
                            onValueModified: midiSettingsWindow.settings.setCommand(index, commandType.currentIndex, value)
                        }
                    }
                }
                RowLayout {
                    Layout.fillWidth: true
                    Item {
                        Layout.fillWidth: true
                    }
                    Button {
                        text: qsTr("Save commands")
                        enabled: midiSettingsWindow.settings.loaded && midiSettingsWindow.settings.controlDirty
                        onClicked: midiSettingsWindow.settings.saveControlSettings()
                    }
                }
            }
        }
        GroupBox {
            Layout.fillWidth: true
            Layout.fillHeight: true
            title: qsTr("Song number mappings")
            ScrollView {
                anchors.fill: parent
                clip: true
                ColumnLayout {
                    width: parent.width
                    spacing: 4
                    Repeater {
                        model: midiSettingsWindow.settings.songMappings
                        delegate: RowLayout {
                            required property int index
                            required property var modelData
                            Layout.fillWidth: true
                            Label {
                                Layout.preferredWidth: 90
                                text: qsTr("Song %1").arg(modelData.songNumber)
                            }
                            ComboBox {
                                id: mappingType
                                Layout.fillWidth: true
                                model: [qsTr("Program Change"), qsTr("Control Change"), qsTr("Note")]
                                currentIndex: modelData.type
                                enabled: midiSettingsWindow.settings.loaded
                                onActivated: {
                                    if (currentIndex === 0 && mappingValue.value === 0)
                                        mappingValue.value = 1;
                                    else if (currentIndex !== 0 && mappingValue.value > 127)
                                        mappingValue.value = 127;
                                    midiSettingsWindow.settings.setSongMapping(index, currentIndex, mappingValue.value);
                                }
                            }
                            SpinBox {
                                id: mappingValue
                                from: mappingType.currentIndex === 0 ? 1 : 0
                                to: mappingType.currentIndex === 0 ? 128 : 127
                                value: modelData.value
                                enabled: midiSettingsWindow.settings.loaded
                                onValueModified: midiSettingsWindow.settings.setSongMapping(index, mappingType.currentIndex, value)
                            }
                        }
                    }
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
                text: qsTr("Save song mappings")
                enabled: midiSettingsWindow.settings.loaded && midiSettingsWindow.settings.mappingsDirty
                onClicked: midiSettingsWindow.settings.saveSongMappings()
            }
            Button {
                text: qsTr("Close")
                onClicked: midiSettingsWindow.close()
            }
        }
    }
    onVisibleChanged: {
        if (visible && !settings.loaded)
            settings.load();
    }
}
