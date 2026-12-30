import QtQuick
import QtQuick.Controls

Item {
    id: _root

    readonly property real headerHeight: _modeButton.height + 4
    property bool dualMono: false
    property alias value: _stereo.value
    property alias muted: _stereo.muted
    property alias leftEnabled: _stereo.leftEnabled
    property alias rightEnabled: _stereo.rightEnabled
    property alias monoLeftVolume: _monoLeft.value
    property alias monoRightVolume: _monoRight.value
    property alias monoLeftMuted: _monoLeft.muted
    property alias monoRightMuted: _monoRight.muted

    signal mixModeRequested(bool dualMono)
    signal sliderValueChanged(var value)
    signal trackMuteChanged
    signal leftMuteChanged(var state)
    signal rightMuteChanged(var state)
    signal monoLeftVolumeRequested(var value)
    signal monoRightVolumeRequested(var value)
    signal monoLeftMuteRequested
    signal monoRightMuteRequested

    implicitWidth: dualMono ? 88 : 44
    width: implicitWidth

    Button {
        id: _modeButton
        objectName: "track2MonitoringModeButton"

        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        height: implicitHeight
        text: _root.dualMono ? "DM" : "ST"
        ToolTip.visible: hovered
        ToolTip.text: qsTr("Track 2 monitoring mode")
        Accessible.name: ToolTip.text
        onClicked: _modeMenu.open()

        Menu {
            id: _modeMenu

            y: _modeButton.height

            MenuItem {
                objectName: "track2StereoMenuItem"
                text: qsTr("Stereo")
                checkable: true
                checked: !_root.dualMono
                autoExclusive: true
                onTriggered: _root.mixModeRequested(false)
            }

            MenuItem {
                objectName: "track2DualMonoMenuItem"
                text: qsTr("Dual Mono")
                checkable: true
                checked: _root.dualMono
                autoExclusive: true
                onTriggered: _root.mixModeRequested(true)
            }
        }
    }

    Row {
        anchors.top: _modeButton.bottom
        anchors.topMargin: 4
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom

        VolumeControl {
            id: _stereo

            width: 44
            height: parent.height
            visible: !_root.dualMono
            label: "T2"
            onSliderValueChanged: value => _root.sliderValueChanged(value)
            onTrackMuteChanged: _root.trackMuteChanged()
            onLeftMuteChanged: value => _root.leftMuteChanged(value)
            onRightMuteChanged: value => _root.rightMuteChanged(value)
        }

        VolumeControl {
            id: _monoLeft

            width: 44
            height: parent.height
            visible: _root.dualMono
            label: "T2 L"
            showChannelRouting: false
            onSliderValueChanged: value => _root.monoLeftVolumeRequested(value)
            onTrackMuteChanged: _root.monoLeftMuteRequested()
        }

        VolumeControl {
            id: _monoRight

            width: 44
            height: parent.height
            visible: _root.dualMono
            label: "T2 R"
            showChannelRouting: false
            onSliderValueChanged: value => _root.monoRightVolumeRequested(value)
            onTrackMuteChanged: _root.monoRightMuteRequested()
        }
    }
}
