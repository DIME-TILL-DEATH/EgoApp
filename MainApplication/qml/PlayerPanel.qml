import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: _root

    border.width: playbackActive ? 3 : 1
    border.color: palette.highlight
    radius: 4

    color: "transparent"

    implicitHeight: 80
    implicitWidth: 240
    Layout.minimumWidth: implicitWidth

    property alias label: _label.text
    property alias trackLabel: _trackLabel.text

    property alias duration: _slider.to
    property alias value: _slider.value
    property alias position: _slider.position
    property bool controlsEnabled: true
    property bool playbackActive: false
    property bool playbackPaused: SoundCore.playbackPaused

    // property alias timeLabel: _timeLabel.text

    signal moved

    signal playPause
    signal stop

    Column {
        anchors.fill: parent
        anchors.margins: 4

        Column {
            x: 5
            width: parent.width - 10
            spacing: 0

            Label {
                id: _label
                width: parent.width
                elide: Text.ElideRight
                text: "Label Player"
                font.pixelSize: 12
            }

            Label {
                id: _trackLabel
                width: parent.width
                elide: Text.ElideRight
                text: ""
                font.pixelSize: 12
            }
        }

        RowLayout {
            id: _layout

            width: parent.width - x * 2
            height: Math.max(30, parent.height - _label.height - _trackLabel.height - 2)

            x: 5
            Layout.minimumHeight: 30

            Button {
                enabled: _root.controlsEnabled
                Layout.minimumWidth: 28
                Layout.minimumHeight: 28
                Layout.preferredHeight: Math.max(28, parent.height * 0.7)
                Layout.preferredWidth: Math.max(28, height)

                icon.source: _root.playbackActive && !_root.playbackPaused ? "qrc:/icons/pause.svg" : "qrc:/icons/play.svg"

                onClicked: _root.playPause()
            }

            Button {
                enabled: _root.controlsEnabled
                Layout.minimumWidth: 36
                Layout.minimumHeight: 36
                Layout.preferredHeight: Math.max(36, parent.height * 0.7)
                Layout.preferredWidth: Math.max(36, height)

                icon.source: "qrc:/icons/stop.svg"

                onClicked: _root.stop()
            }

            Slider {
                id: _slider
                enabled: _root.controlsEnabled

                Layout.fillWidth: true

                onMoved: {
                    _root.moved();
                }
            }

            Label {
                id: _timeLabel

                Layout.preferredWidth: parent.width / 8

                text: Math.trunc(_slider.value / 1000 / 60).toString().padStart(2, '0') + ":" + Math.trunc(_slider.value / 1000 % 60).toString().padStart(2, '0')
            }
        }
    }
}
