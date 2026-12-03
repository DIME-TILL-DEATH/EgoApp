import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Dialog {
    id: root

    title: qsTr("Manage playlists")
    modal: true
    dim: true
    focus: true
    closePolicy: Popup.CloseOnEscape
    width: Math.min(520, parent ? parent.width * 0.9 : 520)
    height: Math.min(500, parent ? parent.height * 0.9 : 500)
    anchors.centerIn: Overlay.overlay

    property string selectedPath: ""
    property int selectedIndex: -1

    contentItem: ColumnLayout {
        spacing: 10

        TreeView {
            id: playlistTree

            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            model: UiCore.playlistTreeModel

            delegate: TreeViewDelegate {
                required property string display
                required property string playlistPath
                required property int playlistIndex
                required property string playlistName
                required property int row
                required property int column
                required property bool hasChildren

                text: display
                highlighted: row === playlistTree.currentRow

                onClicked: {
                    playlistTree.currentIndex = playlistTree.index(row, column)
                    root.selectedPath = playlistPath
                    root.selectedIndex = playlistIndex
                    if (hasChildren)
                        playlistTree.toggleExpanded(row)
                }
            }

            ScrollBar.vertical: ScrollBar {}
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            Label {
                Layout.fillWidth: true
                elide: Text.ElideMiddle
                text: root.selectedPath.length > 0
                      ? root.selectedPath
                      : qsTr("No playlist selected — creation in PLAYLIST root")
            }

            Button {
                text: qsTr("Select")
                enabled: root.selectedIndex >= 0
                onClicked: {
                    UiCore.currentPlaylistIndex = root.selectedIndex
                    root.accept()
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            Button {
                text: qsTr("Create")
                onClicked: createDialog.open()
            }

            Button {
                text: qsTr("Delete")
                enabled: root.selectedIndex >= 0
                onClicked: removeConfirmation.open()
            }

            Button {
                text: qsTr("Root")
                onClicked: {
                    root.selectedPath = ""
                    root.selectedIndex = -1
                    playlistTree.currentIndex = Qt.invalidModelIndex
                }
            }

            Item { Layout.fillWidth: true }
        }
    }

    Dialog {
        id: createDialog

        title: qsTr("Enter playlist name")
        modal: true
        dim: true
        closePolicy: Popup.CloseOnEscape
        anchors.centerIn: Overlay.overlay
        standardButtons: Dialog.Ok | Dialog.Cancel

        contentItem: TextField {
            id: nameField
            width: 300
            placeholderText: qsTr("Playlist name")
            selectByMouse: true
            validator: RegularExpressionValidator {
                regularExpression: /^[^\/\\]+$/
            }
        }

        onOpened: {
            nameField.clear()
            nameField.forceActiveFocus()
        }

        onAccepted: {
            if (UiCore.createPlaylist(root.selectedPath, nameField.text.trim()))
                nameField.clear()
        }
    }

    Dialog {
        id: removeConfirmation

        title: qsTr("Delete playlist?")
        modal: true
        dim: true
        closePolicy: Popup.CloseOnEscape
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
                root.selectedIndex = -1
                playlistTree.currentIndex = Qt.invalidModelIndex
            }
        }
    }

    onOpened: {
        selectedPath = ""
        selectedIndex = -1
        playlistTree.currentIndex = Qt.invalidModelIndex
    }
}
