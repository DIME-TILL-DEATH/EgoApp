import QtQuick
import QtQuick.Controls

TreeViewDelegate {
    id: _delegate

    property bool directory: false
    property bool treeActiveFocus: false

    implicitHeight: 28
    font.bold: directory

    background: Rectangle {
        color: _delegate.highlighted
            ? _delegate.palette.highlight
            : (_delegate.row % 2 === 0 ? _delegate.palette.base : _delegate.palette.alternateBase)
    }

    contentItem: Label {
        text: _delegate.text
        font: _delegate.font
        color: _delegate.highlighted
            ? _delegate.palette.highlightedText
            : (_delegate.directory ? _delegate.palette.link : _delegate.palette.text)
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }

    Rectangle {
        anchors.fill: parent
        color: "transparent"
        border.width: visible ? 1 : 0
        border.color: _delegate.palette.highlightedText
        visible: _delegate.treeActiveFocus && _delegate.current
        z: 2
    }
}
