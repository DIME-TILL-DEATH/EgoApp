import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: root
    objectName: "applicationTour"
    visible: active
    z: 1000
    SystemPalette {
        id: systemPalette
    }

    property var settings
    property Item workspaceTarget
    property Item playlistTarget
    property Item sdContentTarget
    property Item playbackTarget
    property var playbackTargets: []
    property bool active: false
    property int step: 0
    readonly property int stepCount: 5
    signal tourCompleted
    signal tourDismissed

    function startTour() {
        step = 0;
        active = true;
    }
    function closeTour() {
        active = false;
        tourDismissed();
    }
    function nextStep() {
        if (step + 1 < stepCount)
            step += 1;
        else {
            active = false;
            tourCompleted();
        }
    }
    function currentTarget() {
        switch (step) {
        case 0:
            return workspaceTarget;
        case 1:
            return playlistTarget;
        case 2:
            return sdContentTarget;
        case 3:
            return playbackTarget;
        default:
            return null;
        }
    }
    function targetGeometry() {
        const targets = step === 3 && playbackTargets.length > 0 ? playbackTargets : [currentTarget()];
        let left = root.width;
        let top = root.height;
        let right = 0;
        let bottom = 0;
        let foundTarget = false;
        for (const target of targets) {
            if (!target || !target.visible)
                continue;
            const point = target.mapToItem(root, 0, 0);
            left = Math.min(left, point.x - 6);
            top = Math.min(top, point.y - 6);
            right = Math.max(right, point.x + target.width + 6);
            bottom = Math.max(bottom, point.y + target.height + 6);
            foundTarget = true;
        }
        if (!foundTarget)
            return Qt.rect(0, 0, 0, 0);
        left = Math.max(0, left);
        top = Math.max(0, top);
        right = Math.min(root.width, right);
        bottom = Math.min(root.height, bottom);
        return Qt.rect(left, top, Math.max(0, right - left), Math.max(0, bottom - top));
    }
    property int geometryRevision: 0
    readonly property rect highlightRect: {
        geometryRevision;
        return targetGeometry();
    }
    readonly property bool hasHighlight: highlightRect.width > 0 && highlightRect.height > 0

    Connections {
        target: root.currentTarget()
        function onXChanged() {
            root.geometryRevision += 1;
        }
        function onYChanged() {
            root.geometryRevision += 1;
        }
        function onWidthChanged() {
            root.geometryRevision += 1;
        }
        function onHeightChanged() {
            root.geometryRevision += 1;
        }
    }
    Connections {
        target: root.step === 3 && root.playbackTargets.length > 1 ? root.playbackTargets[1] : null
        function onXChanged() {
            root.geometryRevision += 1;
        }
        function onYChanged() {
            root.geometryRevision += 1;
        }
        function onWidthChanged() {
            root.geometryRevision += 1;
        }
        function onHeightChanged() {
            root.geometryRevision += 1;
        }
    }
    Connections {
        target: root.step === 3 && root.playbackTargets.length > 2 ? root.playbackTargets[2] : null
        function onXChanged() {
            root.geometryRevision += 1;
        }
        function onYChanged() {
            root.geometryRevision += 1;
        }
        function onWidthChanged() {
            root.geometryRevision += 1;
        }
        function onHeightChanged() {
            root.geometryRevision += 1;
        }
    }

    MouseArea {
        anchors.fill: parent
        z: 0
        acceptedButtons: Qt.AllButtons
        onClicked: mouse => mouse.accepted = true
        onPressed: mouse => mouse.accepted = true
        onWheel: wheel => wheel.accepted = true
    }
    Rectangle {
        z: 1
        x: 0
        y: 0
        width: parent.width
        height: root.hasHighlight ? root.highlightRect.y : parent.height
        color: "#B8000000"
    }
    Rectangle {
        z: 1
        x: 0
        y: root.hasHighlight ? root.highlightRect.y : 0
        width: root.hasHighlight ? root.highlightRect.x : 0
        height: root.hasHighlight ? root.highlightRect.height : 0
        color: "#B8000000"
    }
    Rectangle {
        z: 1
        x: root.hasHighlight ? root.highlightRect.x + root.highlightRect.width : parent.width
        y: root.hasHighlight ? root.highlightRect.y : 0
        width: root.hasHighlight ? parent.width - x : 0
        height: root.hasHighlight ? root.highlightRect.height : 0
        color: "#B8000000"
    }
    Rectangle {
        z: 1
        x: 0
        y: root.hasHighlight ? root.highlightRect.y + root.highlightRect.height : 0
        width: parent.width
        height: root.hasHighlight ? parent.height - y : 0
        color: "#B8000000"
    }
    Rectangle {
        z: 2
        visible: root.hasHighlight
        x: root.highlightRect.x
        y: root.highlightRect.y
        width: root.highlightRect.width
        height: root.highlightRect.height
        radius: 8
        color: "transparent"
        border.width: 2
        border.color: systemPalette.highlight
    }
    Rectangle {
        id: tourCard
        z: 3
        anchors.horizontalCenter: parent.horizontalCenter
        y: root.step === 0 && root.hasHighlight ? root.highlightRect.y + root.highlightRect.height + 12 : (root.hasHighlight && root.highlightRect.y + root.highlightRect.height > parent.height * 0.55 ? 20 : parent.height - height - 20)
        width: Math.min(parent.width - 32, 520)
        radius: 10
        color: systemPalette.window
        border.color: systemPalette.mid
        border.width: 1
        implicitHeight: cardLayout.implicitHeight + 32
        height: implicitHeight

        ColumnLayout {
            id: cardLayout
            anchors.fill: parent
            anchors.margins: 16
            spacing: 10
            RowLayout {
                Layout.fillWidth: true
                Label {
                    Layout.fillWidth: true
                    text: qsTr("Application tour")
                    font.bold: true
                    font.pixelSize: 20
                }
                Label {
                    text: qsTr("%1 of %2").arg(root.step + 1).arg(root.stepCount)
                    opacity: 0.7
                }
                ToolButton {
                    text: "×"
                    Accessible.name: qsTr("Close tour")
                    onClicked: root.closeTour()
                }
            }
            Label {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                font.bold: true
                font.pixelSize: 16
                text: [qsTr("Workspace"), qsTr("Playlists"), qsTr("SD-card content"), qsTr("Playback levels"), qsTr("Help and documentation")][root.step]
            }
            Label {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                text: [qsTr("Choose the folder that represents your EgoGIG SD card."), qsTr("Create and manage playlists here. Add songs from your workspace and arrange the set list."), qsTr("Browse the SD-card folder tree. Add WAV or MIDI files and folders by dragging them here."), qsTr("Adjust the output level and mute controls for the tracks. These controls remain available while you work with playlists and SD-card content."), qsTr("Open Help at any time to replay this tour, visit the AMT and EgoGig pages, or open the device manual.")][root.step]
            }
            CheckBox {
                objectName: "dontShowTourAutomaticallyCheckBox"
                Layout.fillWidth: true
                text: qsTr("Don’t show automatically")
                checked: root.settings ? root.settings.dontShowTourAutomatically : true
                onToggled: {
                    if (root.settings)
                        root.settings.dontShowTourAutomatically = checked;
                }
            }
            RowLayout {
                Layout.fillWidth: true
                Item {
                    Layout.fillWidth: true
                }
                Button {
                    text: root.step === root.stepCount - 1 ? qsTr("Finish") : qsTr("Next")
                    highlighted: true
                    onClicked: root.nextStep()
                }
            }
        }
    }
}
