import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Dialog {
    id: root

    title: qsTr("Playlists")
    modal: true
    focus: true
    parent: Overlay.overlay
    width: Math.min(560, parent ? parent.width * 0.85 : 560)
    height: Math.min(560, parent ? parent.height * 0.85 : 560)
    anchors.centerIn: Overlay.overlay
    closePolicy: Popup.NoAutoClose

    property string selectedPath: ""
    property var expandedPaths: ({})

    signal playlistChosen(string path)

    ListModel {
        id: treeRows
    }

    function hasChildren(path) {
        var prefix = path + "/";
        var paths = UiCore.avaliablePlaylists;
        for (var i = 0; i < paths.length; ++i) {
            if (paths[i].startsWith(prefix))
                return true;
        }
        return false;
    }

    function isPathVisible(path) {
        var parentPath = path.substring(0, path.lastIndexOf("/"));
        while (parentPath !== "") {
            if (expandedPaths[parentPath] !== true)
                return false;
            parentPath = parentPath.substring(0, parentPath.lastIndexOf("/"));
        }
        return true;
    }

    function rebuildTree() {
        treeRows.clear();
        var paths = UiCore.avaliablePlaylists;
        for (var i = 0; i < paths.length; ++i) {
            var path = paths[i];
            if (!isPathVisible(path))
                continue;

            var separator = path.lastIndexOf("/");
            treeRows.append({
                "path": path,
                "displayName": separator < 0 ? path : path.substring(separator + 1),
                "depth": path.split("/").length - 1,
                "hasChildren": hasChildren(path),
                "expanded": expandedPaths[path] === true
            });
        }
    }

    function toggleExpanded(path) {
        var next = {};
        for (var key in expandedPaths)
            next[key] = expandedPaths[key];
        next[path] = expandedPaths[path] !== true;
        expandedPaths = next;
        rebuildTree();
    }

    function expandParentPaths(path) {
        var next = {};
        for (var key in expandedPaths)
            next[key] = expandedPaths[key];

        var parentPath = path;
        while (parentPath.indexOf("/") >= 0) {
            parentPath = parentPath.substring(0, parentPath.lastIndexOf("/"));
            next[parentPath] = true;
        }
        expandedPaths = next;
    }

    function descendantCount(path) {
        var prefix = path + "/";
        var count = 0;
        var paths = UiCore.avaliablePlaylists;
        for (var i = 0; i < paths.length; ++i) {
            if (paths[i].startsWith(prefix))
                ++count;
        }
        return count;
    }

    function deletionPrompt() {
        var descendants = descendantCount(selectedPath);
        var message = qsTr("Delete playlist '%1'?").arg(selectedPath);
        if (descendants > 0)
            message += "\n\n" + qsTr("This also deletes %1 nested playlist(s).").arg(descendants);
        var active = UiCore.currentPlaylist;
        if (active !== null
                && (active.playlistPath === selectedPath
                    || active.playlistPath.startsWith(selectedPath + "/"))) {
            message += "\n\n" + qsTr("The active playlist is inside this folder and will be removed.");
        }
        return message;
    }

    function createSelectedPlaylist() {
        var name = playlistNameField.text.trim();
        if (name === "" || !playlistNameField.acceptableInput)
            return;

        var newPath = selectedPath === "" ? name : selectedPath + "/" + name;
        if (!UiCore.addPlaylistInFolder(name, selectedPath))
            return;
        selectedPath = newPath;
        expandParentPaths(newPath);
        rebuildTree();
    }

    function deleteSelectedPlaylist() {
        var index = UiCore.avaliablePlaylists.indexOf(selectedPath);
        if (index < 0)
            return;

        UiCore.deletePlaylist(index);
        selectedPath = "";
        expandedPaths = ({});
        rebuildTree();
    }

    onOpened: {
        selectedPath = "";
        expandedPaths = ({});
        rebuildTree();
    }

    Connections {
        target: UiCore
        function onWorkspaceChanged() {
            root.rebuildTree();
        }
    }

    contentItem: ColumnLayout {
        spacing: 10

        Label {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            text: root.selectedPath === ""
                  ? qsTr("Select a playlist folder. New playlists will be created in PLAYLIST when no folder is selected.")
                  : qsTr("Selected folder: %1").arg(root.selectedPath)
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            color: palette.base
            border.color: palette.mid
            radius: 4

            ListView {
                id: playlistTree
                anchors.fill: parent
                anchors.margins: 4
                clip: true
                model: treeRows
                boundsBehavior: Flickable.StopAtBounds

                delegate: ItemDelegate {
                    required property string path
                    required property string displayName
                    required property int depth
                    required property bool hasChildren
                    required property bool expanded

                    width: ListView.view.width
                    highlighted: root.selectedPath === path
                    leftPadding: 10 + depth * 22

                    contentItem: RowLayout {
                        spacing: 6

                        ToolButton {
                            Layout.preferredWidth: 26
                            Layout.preferredHeight: 28
                            text: hasChildren ? (expanded ? "▾" : "▸") : ""
                            enabled: hasChildren
                            onClicked: root.toggleExpanded(path)
                        }

                        Label {
                            Layout.fillWidth: true
                            elide: Text.ElideRight
                            text: displayName
                        }
                    }

                    onClicked: root.selectedPath = root.selectedPath === path ? "" : path
                }

                ScrollBar.vertical: ScrollBar {}
            }
        }

        Label {
            Layout.fillWidth: true
            color: palette.placeholderText
            wrapMode: Text.WordWrap
            text: qsTr("A selected folder is also a playlist. Deleting it removes all nested playlists.")
        }
    }

    footer: RowLayout {
        spacing: 8

        Button {
            text: qsTr("Create")
            enabled: UiCore.workspacePath !== ""
            onClicked: createPlaylistDialog.open()
        }

        Button {
            text: qsTr("Delete")
            enabled: root.selectedPath !== ""
            onClicked: deletePlaylistDialog.open()
        }

        Item { Layout.fillWidth: true }

        Button {
            text: qsTr("Select")
            enabled: root.selectedPath !== ""
            onClicked: {
                root.playlistChosen(root.selectedPath);
                root.close();
            }
        }

        Button {
            text: qsTr("Close")
            onClicked: root.close()
        }
    }

    Dialog {
        id: createPlaylistDialog
        title: qsTr("New playlist")
        modal: true
        parent: Overlay.overlay
        anchors.centerIn: Overlay.overlay
        standardButtons: Dialog.Ok | Dialog.Cancel
        contentItem: TextField {
            id: playlistNameField
            placeholderText: qsTr("Playlist name")
            selectByMouse: true
            validator: RegularExpressionValidator {
                regularExpression: /^[a-zA-Z0-9][a-zA-Z0-9_.() -]*$/
            }
        }
        onOpened: {
            playlistNameField.text = "";
            playlistNameField.forceActiveFocus();
        }
        onAccepted: root.createSelectedPlaylist()
    }

    Dialog {
        id: deletePlaylistDialog
        title: qsTr("Delete playlist?")
        modal: true
        parent: Overlay.overlay
        anchors.centerIn: Overlay.overlay
        standardButtons: Dialog.Ok | Dialog.Cancel
        contentItem: Label {
            width: 360
            wrapMode: Text.WordWrap
            text: root.deletionPrompt()
        }
        onAccepted: root.deleteSelectedPlaylist()
    }
}
