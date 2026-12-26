import QtQuick
import QtQuick.Controls

AppDialog {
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

    function activatePlaylist(index) {
        if (index < 0)
            return;
        UiCore.currentPlaylistIndex = index;
        root.accept();
    }

    contentItem: Item {
        implicitWidth: 480
        implicitHeight: 420

        Column {
            anchors.fill: parent
            spacing: 10

            TreeView {
                id: playlistTree
                objectName: "playlistManagerTreeView"

                width: parent.width
                height: parent.height - selectedRow.height - actionRow.height - 20
                clip: true
                model: UiCore.playlistTreeModel
                palette: root.palette
                selectionModel: ItemSelectionModel {}
                columnWidthProvider: function (column) {
                    return playlistTree.width;
                }

                delegate: TreeViewDelegate {
                    id: treeDelegate
                    objectName: "playlistManagerTreeDelegate"

                    required property string playlistPath
                    required property int playlistIndex
                    required property string playlistName
                    required property bool playlistHasIssues

                    // "display" is a final AbstractButton property on TreeViewDelegate.
                    // Read the model role explicitly to avoid shadowing that property.
                    text: model.display
                    highlighted: current
                    contentItem: Label {
                        palette: treeDelegate.palette
                        text: treeDelegate.text
                        color: treeDelegate.playlistHasIssues ? "#E53935" : (treeDelegate.current ? treeDelegate.palette.highlightedText : treeDelegate.palette.text)
                        verticalAlignment: Text.AlignVCenter
                        elide: Text.ElideRight
                    }
                    background: Rectangle {
                        color: treeDelegate.current ? treeDelegate.palette.highlight : treeDelegate.hovered ? treeDelegate.palette.alternateBase : "transparent"
                    }

                    onClicked: {
                        root.selectedPath = playlistPath;
                        root.selectedIndex = playlistIndex;
                        if (hasChildren && playlistTree.currentRow >= 0)
                            playlistTree.toggleExpanded(playlistTree.currentRow);
                    }

                    TapHandler {
                        acceptedButtons: Qt.LeftButton
                        onDoubleTapped: root.activatePlaylist(treeDelegate.playlistIndex)
                    }
                }

                ScrollBar.vertical: ScrollBar {}
            }

            Row {
                id: selectedRow

                width: parent.width
                height: 36
                spacing: 8

                Rectangle {
                    width: parent.width - selectButton.width - parent.spacing
                    height: parent.height
                    radius: 4
                    color: "transparent"
                    border.width: 1
                    border.color: root.selectedPath.length > 0 ? root.palette.highlight : root.palette.mid

                    Label {
                        anchors.fill: parent
                        anchors.leftMargin: 8
                        anchors.rightMargin: 8
                        verticalAlignment: Text.AlignVCenter
                        elide: Text.ElideMiddle
                        text: root.selectedPath.length > 0 ? root.selectedPath : qsTr("No playlist selected — creation in PLAYLIST root")
                    }
                }

                Button {
                    id: selectButton
                    objectName: "playlistManagerSelectButton"

                    height: parent.height
                    text: qsTr("Select")
                    enabled: root.selectedIndex >= 0
                    onClicked: root.activatePlaylist(root.selectedIndex)
                }
            }

            Row {
                id: actionRow

                width: parent.width
                height: 36

                Row {
                    id: managementButtons
                    height: parent.height
                    spacing: 8

                    Button {
                        height: parent.height
                        text: qsTr("Create")
                        onClicked: createDialog.open()
                    }

                    Button {
                        height: parent.height
                        text: qsTr("Delete")
                        enabled: root.selectedIndex >= 0
                        onClicked: removeConfirmation.open()
                    }
                }

                Item {
                    width: parent.width - managementButtons.width - dialogButtons.width
                    height: parent.height
                }

                Row {
                    id: dialogButtons
                    height: parent.height
                    spacing: 8

                    Button {
                        height: parent.height
                        text: qsTr("Clear selection")
                        onClicked: {
                            root.selectedPath = "";
                            root.selectedIndex = -1;
                            playlistTree.selectionModel.clear();
                        }
                    }

                    Button {
                        height: parent.height
                        text: qsTr("Cancel")
                        onClicked: root.reject()
                    }
                }
            }
        }
    }

    AppDialog {
        id: createDialog

        title: qsTr("Enter playlist name")
        modal: true
        dim: true
        closePolicy: Popup.CloseOnEscape
        anchors.centerIn: Overlay.overlay
        width: 360
        standardButtons: Dialog.Ok | Dialog.Cancel

        contentItem: Item {
            implicitWidth: 300
            implicitHeight: nameField.implicitHeight

            TextField {
                id: nameField

                width: parent.implicitWidth
                placeholderText: qsTr("Playlist name")
                selectByMouse: true
                validator: RegularExpressionValidator {
                    regularExpression: /^[^\/\\]+$/
                }
            }
        }

        onOpened: {
            nameField.clear();
            nameField.forceActiveFocus();
        }

        onAccepted: {
            if (UiCore.createPlaylist(root.selectedPath, nameField.text.trim()))
                nameField.clear();
        }
    }

    AppDialog {
        id: removeConfirmation

        title: qsTr("Delete playlist?")
        modal: true
        dim: true
        closePolicy: Popup.CloseOnEscape
        anchors.centerIn: Overlay.overlay
        width: 380
        standardButtons: Dialog.Yes | Dialog.No

        property bool activePlaylistIsInside: UiCore.currentPlaylist !== null && (UiCore.currentPlaylist.playlistPath === root.selectedPath || UiCore.currentPlaylist.playlistPath.startsWith(root.selectedPath + "/"))

        contentItem: Item {
            implicitWidth: 340
            implicitHeight: confirmationText.implicitHeight

            Label {
                id: confirmationText

                width: parent.implicitWidth
                wrapMode: Text.Wrap
                text: removeConfirmation.activePlaylistIsInside ? qsTr("Delete %1 and all playlists inside it? The active playlist will be changed.").arg(root.selectedPath) : qsTr("Delete %1 and all playlists inside it?").arg(root.selectedPath)
            }
        }

        onAccepted: {
            if (UiCore.removePlaylist(root.selectedPath)) {
                root.selectedPath = "";
                root.selectedIndex = -1;
                playlistTree.selectionModel.clear();
            }
        }
    }

    onOpened: {
        selectedPath = "";
        selectedIndex = -1;
        playlistTree.selectionModel.clear();
    }
}
