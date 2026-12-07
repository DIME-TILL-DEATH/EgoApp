import QtQuick
import EgoApp

Item {
    id: root
    visible: false

    property var uiCore: UiCore
    property string observedWorkspace: UiCore.workspacePath
    property int availablePlaylistCount: UiCore.availablePlaylists.length
    property var mediaModel: UiCore.sdContentModel
    property var currentPlaylist: UiCore.currentPlaylist
    property int workspaceChangeCount: 0
    property int errorCount: 0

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
