import QtQuick
import QtQuick.Window
import "../../qml" as App

Rectangle {
    width: 240
    height: 180
    property alias playlistList: songList
    property alias navigationControllerRef: navigationController

    function isWithin(item, ancestor) {
        while (item) {
            if (item === ancestor)
                return true;
            item = item.parent;
        }
        return false;
    }

    TextInput {
        objectName: "otherControl"
        anchors.bottom: parent.bottom
        width: parent.width
        height: 28
        text: "Other control"
    }

    QtObject {
        id: playlistTarget
        objectName: "playlistTarget"
        property int focusCount: 0
        property int lastDelta: 0
        property int toggleCount: 0
        function focusNavigationList() {
            focusCount++;
            playlistList.forceActiveFocus();
        }
        function moveSelection(delta) {
            lastDelta = delta;
            playlistList.moveSelection(delta);
        }
        function togglePlayback() {
            toggleCount++;
        }
    }
    Item {
        id: audioTreeTarget
        objectName: "audioTreeTarget"
        width: 20
        height: 20
        anchors.top: parent.top
        anchors.right: parent.right
        opacity: 0
        activeFocusOnTab: true
        Keys.priority: Keys.BeforeItem
        Keys.onPressed: function (event) {
            navigationControllerRef.activateAudioTree();
            if (navigationControllerRef.handleKey(event.key))
                event.accepted = true;
        }
        property int focusCount: 0
        property int lastDelta: 0
        property int toggleCount: 0
        function focusNavigationList() {
            focusCount++;
            forceActiveFocus();
        }
        function moveSelection(delta) {
            lastDelta = delta;
        }
        function togglePlayback() {
            toggleCount++;
        }
    }
    App.EditorNavigationController {
        id: navigationController
        objectName: "navigationController"
        playlistTarget: playlistTarget
        audioTreeTarget: audioTreeTarget
    }
    App.PlaylistSongListView {
        id: songList
        objectName: "songList"
        anchors.fill: parent
        model: ["First", "Second", "Third"]
        Keys.priority: Keys.BeforeItem
        Keys.onPressed: function (event) {
            navigationControllerRef.activatePlaylist();
            if (navigationControllerRef.handleKey(event.key))
                event.accepted = true;
        }
        delegate: Text {
            required property string modelData
            text: modelData
            height: 32
        }
    }
}
