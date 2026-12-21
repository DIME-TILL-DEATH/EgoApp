import QtQuick
import QtQuick.Controls
import QtQuick.Window
import EgoApp

ApplicationWindow {
    id: root
    width: 320
    height: 240
    visible: true

    property bool mainMenuAttachedToRoot: Qt.platform.os === "osx"
                                          ? _nativeMainMenuLoader.item !== null
                                                    && _nativeMainMenuLoader.item.window === root
                                                    && _quickMainMenuLoader.item === null
                                          : _quickMainMenuLoader.item !== null
                                                    && menuBar === _quickMainMenuLoader.item
                                                    && _nativeMainMenuLoader.item === null

    property var uiCore: UiCore
    property bool workspaceSelectionRequired: UiCore.workspaceSelectionRequired
    property bool workspaceDiscoveryInProgress: UiCore.workspaceDiscoveryInProgress
    property bool sdTreeHasModel: sdTree.model !== null
    property bool sdTreeRootIndexValid: sdTree.rootIndex.valid
    property string observedWorkspace: UiCore.workspacePath
    property int availablePlaylistCount: UiCore.availablePlaylists.length
    property var mediaModel: UiCore.sdContentModel
    property var currentPlaylist: UiCore.currentPlaylist
    property int workspaceChangeCount: 0
    property int errorCount: 0
    property var candidateOverride: null
    property bool discoveryDialogVisible: discoveryDialog.visible
    property string discoveryDialogState: discoveryDialog.presentationState
    property bool discoveryFoundButtonVisible: discoveryDialog.foundButtonVisible
    property bool discoveryOtherButtonVisible: discoveryDialog.otherButtonVisible
    property bool discoveryManualButtonVisible: discoveryDialog.manualButtonVisible
    property bool discoveryDialogIsApplicationWindow: discoveryDialog instanceof ApplicationWindow
    property bool discoveryDialogHasThemedBackground: discoveryDialog.background !== null && discoveryDialog.background.color === discoveryDialog.palette.window

    menuBar: _quickMainMenuLoader.item

    Loader {
        id: _quickMainMenuLoader
        active: Qt.platform.os !== "osx"
        sourceComponent: Component {
            MainMenu {
                objectName: "mainMenu"
            }
        }
    }

    Loader {
        id: _nativeMainMenuLoader
        active: Qt.platform.os === "osx"
        sourceComponent: Component {
            MacOSMainMenu {
                window: root
            }
        }
    }

    MidiSettingsWindow {
        id: midiSettingsWindow
        objectName: "midiSettingsWindow"
    }

    PlaylistManagerDialog {
        id: playlistManagerDialog
        objectName: "playlistManagerDialog"
        parent: Overlay.overlay
        anchors.centerIn: Overlay.overlay
    }

    WorkspaceDiscoveryDialog {
        id: discoveryDialog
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
