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
