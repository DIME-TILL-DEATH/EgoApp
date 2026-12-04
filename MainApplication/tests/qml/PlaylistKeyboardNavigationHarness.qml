import QtQuick
import "../../qml" as App

Rectangle {
    width: 240
    height: 180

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
        function focusNavigationList() { focusCount++ }
        function moveSelection(delta) { lastDelta = delta }
        function togglePlayback() { toggleCount++ }
    }
    QtObject {
        id: audioTreeTarget
        objectName: "audioTreeTarget"
        property int focusCount: 0
        property int lastDelta: 0
        property int toggleCount: 0
        function focusNavigationList() { focusCount++ }
        function moveSelection(delta) { lastDelta = delta }
        function togglePlayback() { toggleCount++ }
    }
    App.EditorNavigationController {
        objectName: "navigationController"
        playlistTarget: playlistTarget
        audioTreeTarget: audioTreeTarget
    }
    App.PlaylistSongListView {
        objectName: "songList"
        anchors.fill: parent
        model: ["First", "Second", "Third"]
        delegate: Text {
            required property string modelData
            text: modelData
            height: 32
        }
    }
}
