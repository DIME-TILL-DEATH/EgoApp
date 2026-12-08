import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import QtQuick.Window

Window {
    id: root

    property bool startupReady: false
    property bool modal: true
    property var candidates: UiCore.workspaceCandidates
    property bool workspaceFound: candidates.length > 0
    property alias folderDialogCurrentFolder: _folderDialog.currentFolder

    readonly property string presentationState: contentRoot.state
    readonly property bool foundButtonVisible: contentRoot.state === "workspaceFound" && candidates.length === 1
    readonly property bool otherButtonVisible: contentRoot.state === "workspaceFound"
    readonly property bool manualButtonVisible: contentRoot.state === "workspaceNotFound"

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

    Item {
        id: contentRoot
        anchors.fill: parent

        states: [
            State {
                name: "workspaceFound"
                when: root.workspaceFound
                PropertyChanges {
                    target: _foundMessage
                    visible: true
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
                when: !root.workspaceFound
                PropertyChanges {
                    target: _foundMessage
                    visible: false
                }
                PropertyChanges {
                    target: _notFoundMessage
                    visible: true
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
                text: qsTr("Workspace is not selected")
                font.bold: true
                font.pixelSize: 18
                wrapMode: Text.WordWrap
            }

            Label {
                id: _foundMessage
                Layout.fillWidth: true
                visible: false
                text: root.candidates.length === 1 ? qsTr("An EgoGIG SD card containing system.ego was found: %1. You can use it or choose another workspace.").arg(root.candidates[0].displayName) : qsTr("EgoGIG SD cards containing system.ego were found. Choose one or select another workspace.")
                wrapMode: Text.WordWrap
            }

            Label {
                id: _notFoundMessage
                Layout.fillWidth: true
                visible: false
                text: UiCore.workspaceDiscoveryIncomplete ? qsTr("No usable EgoGIG SD card was found among the disks that could be checked. Some disks could not be inspected. Choose a workspace folder to continue.") : qsTr("No EgoGIG SD card containing system.ego was found. Choose a workspace folder to continue.")
                wrapMode: Text.WordWrap
            }

            RowLayout {
                id: _foundActions
                Layout.fillWidth: true
                visible: false
                spacing: 8

                Button {
                    id: _foundButton
                    visible: root.candidates.length === 1
                    text: qsTr("Choose found SD card")
                    onClicked: root.chooseFoundWorkspace(root.candidates[0].rootPath)
                }

                Repeater {
                    model: root.candidates.length > 1 ? root.candidates : []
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
                    onClicked: root.chooseOtherWorkspace()
                }
            }
        }
    }
}
