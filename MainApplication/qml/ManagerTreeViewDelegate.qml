import QtQuick
import QtQuick.Controls

TreeViewDelegate {
    id: _delegate

    required property string name
    required property string size
    required property string type
    required property string modified
    required property bool isDirectory
    property bool treeActiveFocus: false
    readonly property string cellText: {
        switch (column) {
        case 0: return name;
        case 1: return size;
        case 2: return type;
        case 3: return modified;
        default: return "";
        }
    }

    implicitHeight: 28
    font.bold: isDirectory

    background: Rectangle {
        color: _delegate.highlighted
            ? _delegate.palette.highlight
            : (_delegate.row % 2 === 0 ? _delegate.palette.base : _delegate.palette.alternateBase)
    }

    contentItem: Label {
        text: _delegate.cellText
        font: _delegate.font
        color: _delegate.highlighted
            ? _delegate.palette.highlightedText
            : (_delegate.isDirectory ? _delegate.palette.link : _delegate.palette.text)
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
