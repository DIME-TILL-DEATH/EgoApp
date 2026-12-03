import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Dialog {
    id: root
    title: qsTr("Manage playlists")
    modal: true
    dim: true
    focus: true
    width: Math.min(480, parent ? parent.width * 0.85 : 480)
    height: Math.min(420, parent ? parent.height * 0.85 : 420)
    anchors.centerIn: Overlay.overlay
    property string selectedPath: ""

    function createSelectedPlaylist() {
        if (UiCore.createPlaylist(selectedPath, nameField.text.trim())) {
            nameField.clear()
            playlistTree.forceLayout()
        }
    }

    contentItem: ColumnLayout {
        spacing: 10
        Label {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: root.selectedPath.length > 0
                  ? qsTr("New playlist will be created in: %1").arg(root.selectedPath)
                  : qsTr("New playlist will be created in PLAYLIST")
        }
        TreeView {
            id: playlistTree
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            model: UiCore.playlistTreeModel
            delegate: TreeViewDelegate {
                required property string playlistPath
                required property int playlistIndex
                required property string playlistName
                text: playlistName
                onClicked: {
                    root.selectedPath = playlistPath
                    UiCore.currentPlaylistIndex = playlistIndex
                }
            }
            ScrollBar.vertical: ScrollBar {}
        }
        RowLayout {
            Layout.fillWidth: true
            TextField {
                id: nameField
                Layout.fillWidth: true
                placeholderText: qsTr("Playlist name")
                selectByMouse: true
                onAccepted: root.createSelectedPlaylist()
                validator: RegularExpressionValidator { regularExpression: /^[^\/\\]+$/ }
            }
            Button {
                text: qsTr("Root")
                onClicked: {
                    root.selectedPath = ""
                    playlistTree.currentIndex = Qt.invalidModelIndex
                }
            }
            Button {
                text: qsTr("Create")
                enabled: nameField.text.trim().length > 0
                         && nameField.text.trim() !== "."
                         && nameField.text.trim() !== ".."
                onClicked: root.createSelectedPlaylist()
            }
            Button {
                text: qsTr("Delete")
                enabled: root.selectedPath.length > 0
                onClicked: removeConfirmation.open()
            }
        }
    }

    Dialog {
        id: removeConfirmation
        title: qsTr("Delete playlist?")
        modal: true
        dim: true
        anchors.centerIn: Overlay.overlay
        standardButtons: Dialog.Yes | Dialog.No
        property bool activePlaylistIsInside: UiCore.currentPlaylist !== null
                                             && (UiCore.currentPlaylist.playlistPath === root.selectedPath
                                                 || UiCore.currentPlaylist.playlistPath.startsWith(root.selectedPath + "/"))
        contentItem: Label {
            width: 320
            wrapMode: Text.Wrap
            text: removeConfirmation.activePlaylistIsInside
                  ? qsTr("Delete %1 and all playlists inside it? The active playlist will be changed.").arg(root.selectedPath)
                  : qsTr("Delete %1 and all playlists inside it?").arg(root.selectedPath)
        }
        onAccepted: {
            if (UiCore.removePlaylist(root.selectedPath)) {
                root.selectedPath = ""
                playlistTree.currentIndex = Qt.invalidModelIndex
            }
        }
    }

    onOpened: {
        selectedPath = ""
        playlistTree.currentIndex = Qt.invalidModelIndex
        nameField.clear()
    }
}
