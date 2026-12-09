import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import QtQuick.Window

ApplicationWindow {
    id: root

    property bool startupReady: false
    property bool modal: true
    property var candidates: UiCore.workspaceCandidates
    property alias folderDialogCurrentFolder: _folderDialog.currentFolder

    readonly property string presentationState: state
    readonly property bool foundButtonVisible: state === "workspaceFound" && candidates.length === 1
    readonly property bool otherButtonVisible: state === "workspaceFound"
    readonly property bool manualButtonVisible: state !== "workspaceFound"

    signal chooseFoundWorkspace(string rootPath)

    function openOtherWorkspace() {
        if (UiCore.workspaceAccessRequiresAuthorization)
            UiCore.requestWorkspaceSelection();
        else
            _folderDialog.open();
    }

    width: 460
    height: candidates.length > 1 ? 250 + (candidates.length - 1) * 44 : 220
    minimumWidth: 420
    maximumWidth: 640
    minimumHeight: 190
    maximumHeight: 520
    visible: startupReady && UiCore.workspaceSelectionRequired
    modality: modal ? Qt.ApplicationModal : Qt.NonModal
    transientParent: null
    flags: Qt.Dialog
    title: qsTr("Workspace is not selected")

    state: candidates.length > 0
           ? "workspaceFound"
           : UiCore.workspaceDiscoveryIncomplete
             ? "workspaceDiscoveryIncomplete"
             : "workspaceNotFound"

    background: Rectangle {
        color: root.palette.window
    }

    x: (Screen.width - width) / 2
    y: (Screen.height - height) / 2

    onClosing: function (close) {
        if (UiCore.workspaceSelectionRequired)
            Qt.quit();
    }

    FolderDialog {
        id: _folderDialog
        onAccepted: UiCore.setWorkspace(_folderDialog.selectedFolder)
    }

    states: [
        State {
            name: "workspaceFound"
            PropertyChanges {
                target: _foundMessage
                visible: true
                text: qsTr("EgoGIG SD card(s) containing system.ego were found. Choose a card or select another workspace.")
            }
            PropertyChanges {
                target: _notFoundMessage
                visible: false
            }
            PropertyChanges {
                target: _foundActions
                visible: true
            }
            PropertyChanges {
                target: _manualActions
                visible: false
            }
        },
        State {
            name: "workspaceNotFound"
            PropertyChanges {
                target: _foundMessage
                visible: false
            }
            PropertyChanges {
                target: _notFoundMessage
                visible: true
                text: qsTr("No EgoGIG SD card containing system.ego was found. Choose a workspace folder to continue.")
            }
            PropertyChanges {
                target: _foundActions
                visible: false
            }
            PropertyChanges {
                target: _manualActions
                visible: true
            }
        },
        State {
            name: "workspaceDiscoveryIncomplete"
            PropertyChanges {
                target: _foundMessage
                visible: false
            }
            PropertyChanges {
                target: _notFoundMessage
                visible: true
                text: qsTr("No usable EgoGIG SD card was found among the disks that could be checked. Some disks could not be inspected. Choose a workspace folder to continue.")
            }
            PropertyChanges {
                target: _foundActions
                visible: false
            }
            PropertyChanges {
                target: _manualActions
                visible: true
            }
        }
    ]

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 24
        spacing: 18

        Label {
            Layout.fillWidth: true
            color: root.palette.windowText
            text: qsTr("Workspace is not selected")
            font.bold: true
            font.pixelSize: 18
            wrapMode: Text.WordWrap
        }

        Label {
            id: _foundMessage
            Layout.fillWidth: true
            visible: false
            color: root.palette.windowText
            wrapMode: Text.WordWrap
        }

        Label {
            id: _notFoundMessage
            Layout.fillWidth: true
            visible: false
            color: root.palette.windowText
            wrapMode: Text.WordWrap
        }

        RowLayout {
            id: _foundActions
            Layout.fillWidth: true
            visible: false
            spacing: 8

            Repeater {
                model: root.candidates

                delegate: Button {
                    required property var modelData
                    text: qsTr("Use %1").arg(modelData.displayName)
                    onClicked: root.chooseFoundWorkspace(modelData.rootPath)
                }
            }

            Item {
                Layout.fillWidth: true
            }

            Button {
                id: _otherButton
                text: qsTr("Other…")
                onClicked: root.openOtherWorkspace()
            }
        }

        RowLayout {
            id: _manualActions
            Layout.fillWidth: true
            visible: false

            Item {
                Layout.fillWidth: true
            }

            Button {
                id: _manualButton
                text: qsTr("Choose Workspace…")
                onClicked: root.openOtherWorkspace()
            }
        }
    }
}
