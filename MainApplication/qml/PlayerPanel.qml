import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: _root
    border.width: playbackActive ? 3 : 1
    border.color: palette.highlight
    radius: 4
    color: "transparent"
    implicitHeight: 112
    implicitWidth: 240

    property alias label: _label.text
    property alias trackLabel: _trackLabel.text
    property alias duration: _slider.to
    property alias value: _slider.value
    property alias position: _slider.position
    property bool controlsEnabled: true
    property bool playbackActive: false
    property bool playbackPaused: SoundCore.playbackPaused

    signal moved
    signal playPause
    signal stop

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 7
        spacing: 2

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 0
            Label {
                id: _label
                Layout.fillWidth: true
                elide: Text.ElideRight
                text: "Label Player"
            }
            Label {
                id: _trackLabel
                Layout.fillWidth: true
                elide: Text.ElideRight
                text: ""
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.preferredHeight: 32
            spacing: 4
            Button {
                enabled: _root.controlsEnabled
                Layout.preferredWidth: 32
                Layout.preferredHeight: 30
                padding: 3
                icon.source: _root.playbackActive && !_root.playbackPaused ? "qrc:/icons/pause.svg" : "qrc:/icons/play.svg"
                onClicked: _root.playPause()
            }
            Button {
                enabled: _root.controlsEnabled
                Layout.preferredWidth: 32
                Layout.preferredHeight: 30
                padding: 3
                icon.source: "qrc:/icons/stop.svg"
                onClicked: _root.stop()
            }
            Item {
                Layout.fillWidth: true
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.preferredHeight: 20
            spacing: 6
            Slider {
                id: _slider
                enabled: _root.controlsEnabled
                Layout.fillWidth: true
                Layout.preferredHeight: 20
                onMoved: _root.moved()
            }
            Label {
                id: _timeLabel
                Layout.preferredWidth: 42
                horizontalAlignment: Text.AlignRight
                text: Math.trunc(_slider.value / 1000 / 60).toString().padStart(2, '0') + ":" + Math.trunc(_slider.value / 1000 % 60).toString().padStart(2, '0')
            }
        }
    }
}
