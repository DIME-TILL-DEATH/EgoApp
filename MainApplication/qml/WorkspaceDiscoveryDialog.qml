import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import QtQuick.Window

ApplicationWindow {
    id: root

    property bool startupReady: false
    property bool discoveryDialogRequested: false
    property bool modal: true
    property var candidates: UiCore.workspaceCandidates
    property alias folderDialogCurrentFolder: _folderDialog.currentFolder

    readonly property string presentationState: _presentationStateGroup.state
    readonly property bool foundButtonVisible: _presentationStateGroup.state === "workspaceFound" && candidates.length === 1
    readonly property bool otherButtonVisible: _presentationStateGroup.state === "workspaceFound"
    readonly property bool manualButtonVisible: _presentationStateGroup.state === "workspaceNotFound" || _presentationStateGroup.state === "workspaceDiscoveryIncomplete"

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
    visible: startupReady && (UiCore.workspaceSelectionRequired || discoveryDialogRequested)
    modality: modal ? Qt.ApplicationModal : Qt.NonModal
    transientParent: null
    flags: Qt.Dialog
    title: qsTr("Workspace discovery")

    background: Rectangle {
        color: root.palette.window
    }

    x: (Screen.width - width) / 2
    y: (Screen.height - height) / 2

    onClosing: function (close) {
        if (UiCore.workspaceSelectionRequired)
            Qt.quit();
        else
            discoveryDialogRequested = false;
    }

    function openForDiscovery() {
        discoveryDialogRequested = true;
        UiCore.startWorkspaceDiscovery();
    }

    Connections {
        target: UiCore
        function onWorkspaceChanged() {
            if (!UiCore.workspaceSelectionRequired)
                root.discoveryDialogRequested = false;
        }
    }

    FolderDialog {
        id: _folderDialog
        onAccepted: UiCore.setWorkspace(_folderDialog.selectedFolder)
    }

    StateGroup {
        id: _presentationStateGroup
        objectName: "workspaceDiscoveryPresentationStates"
        state: UiCore.workspaceDiscoveryInProgress ? "workspaceDiscoveryInProgress" : root.candidates.length > 0 ? "workspaceFound" : UiCore.workspaceDiscoveryIncomplete ? "workspaceDiscoveryIncomplete" : "workspaceNotFound"

        states: [
            State {
                name: "workspaceDiscoveryInProgress"
                PropertyChanges {
                    target: _dialogTitle
                    text: qsTr("Searching for an EgoGIG4 SD card…")
                }
                PropertyChanges {
                    target: _foundMessage
                    visible: false
                }
                PropertyChanges {
                    target: _notFoundMessage
                    visible: false
                }
                PropertyChanges {
                    target: _foundActions
                    visible: false
                }
                PropertyChanges {
                    target: _manualActions
                    visible: false
                }
                PropertyChanges {
                    target: _searchingIndicator
                    visible: true
                }
            },
            State {
                name: "workspaceFound"
                PropertyChanges {
                    target: _dialogTitle
                    text: qsTr("EgoGIG4 SD card found")
                }
                PropertyChanges {
                    target: _foundMessage
                    visible: true
                    text: qsTr("One or more EgoGIG4 SD cards containing system.ego were found. Choose a card or select another workspace.")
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
                    target: _dialogTitle
                    text: qsTr("No EgoGIG4 SD card found")
                }
                PropertyChanges {
                    target: _foundMessage
                    visible: false
                }
                PropertyChanges {
                    target: _notFoundMessage
                    visible: true
                    text: UiCore.workspaceSelectionRequired ? qsTr("No EgoGIG4 SD card containing system.ego was found. Choose a workspace folder to continue.") : qsTr("No EgoGIG4 SD card containing system.ego was found.")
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
                    target: _dialogTitle
                    text: qsTr("SD card search was incomplete")
                }
                PropertyChanges {
                    target: _foundMessage
                    visible: false
                }
                PropertyChanges {
                    target: _notFoundMessage
                    visible: true
                    text: UiCore.workspaceSelectionRequired ? qsTr("No usable EgoGIG4 SD card was found among the disks that could be checked. Some disks could not be inspected. Choose a workspace folder to continue.") : qsTr("No usable EgoGIG4 SD card was found among the disks that could be checked. Some disks could not be inspected.")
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
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 24
        spacing: 18

        Label {
            id: _dialogTitle
            Layout.fillWidth: true
            color: root.palette.windowText
            text: UiCore.workspaceSelectionRequired ? qsTr("Workspace is not selected") : qsTr("Find an EgoGIG4 SD card")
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

        BusyIndicator {
            id: _searchingIndicator
            Layout.alignment: Qt.AlignHCenter
            running: visible
            visible: false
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

            Button {
                text: qsTr("Close")
                visible: !UiCore.workspaceSelectionRequired
                onClicked: root.close()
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
                text: UiCore.workspaceSelectionRequired ? qsTr("Choose Workspace…") : qsTr("Choose another Workspace…")
                onClicked: root.openOtherWorkspace()
            }

            Button {
                text: qsTr("Close")
                visible: !UiCore.workspaceSelectionRequired
                onClicked: root.close()
            }
        }
    }
}
