import QtQuick
import QtQuick.Controls
import QtQuick.Window
import EgoApp

Window {
    id: root
    width: 320
    height: 240
    visible: true

    property var uiCore: UiCore
    property bool workspaceSelectionRequired: UiCore.workspaceSelectionRequired
    property bool sdTreeHasModel: sdTree.model !== null
    property bool sdTreeRootIndexValid: sdTree.rootIndex.valid
    property string observedWorkspace: UiCore.workspacePath
    property int availablePlaylistCount: UiCore.availablePlaylists.length
    property var mediaModel: UiCore.sdContentModel
    property var currentPlaylist: UiCore.currentPlaylist
    property int workspaceChangeCount: 0
    property int errorCount: 0
    property var candidateOverride: null
    property bool discoveryDialogVisible: startupDialog.visible
    property string startupDialogState: startupDialog.presentationState
    property bool startupFoundButtonVisible: startupDialog.foundButtonVisible
    property bool startupOtherButtonVisible: startupDialog.otherButtonVisible
    property bool startupManualButtonVisible: startupDialog.manualButtonVisible
    property bool startupDialogIsApplicationWindow: startupDialog instanceof ApplicationWindow
    property bool startupDialogHasThemedBackground: startupDialog.background !== null && startupDialog.background.color === startupDialog.palette.window

    WorkspaceDiscoveryDialog {
        id: startupDialog
        objectName: "workspaceDiscoveryDialog"
        startupReady: true
        modal: false
        candidates: root.candidateOverride === null ? UiCore.workspaceCandidates : root.candidateOverride
    }

    TreeView {
        id: sdTree
        objectName: "sdContentTreeView"
        anchors.fill: parent
        model: UiCore.workspaceSelectionRequired ? null : UiCore.sdContentModel.sdProxyModel
        rootIndex: UiCore.sdContentModel.rootIndex
    }

    Connections {
        target: UiCore
        function onWorkspaceChanged() {
            root.workspaceChangeCount += 1;
        }

        function onErrorOccurred() {
            root.errorCount += 1;
        }
    }

    Component.onCompleted: UiCore.initialize()
}
