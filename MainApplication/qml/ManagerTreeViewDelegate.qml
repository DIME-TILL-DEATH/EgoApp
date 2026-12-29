import QtQuick
import QtQuick.Controls

TreeViewDelegate {
    id: _delegate

    required property string managerItemName
    required property string managerItemSizeText
    required property string managerItemTypeText
    required property string managerItemModifiedText
    required property bool managerItemIsDirectory
    property bool treeActiveFocus: false
    readonly property string cellText: {
        switch (column) {
        case 0:
            return managerItemName;
        case 1:
            return managerItemSizeText;
        case 2:
            return managerItemTypeText;
        case 3:
            return managerItemModifiedText;
        default:
            return "";
        }
    }

    implicitHeight: AppGlobals.managerTreeRowHeight
    font.bold: managerItemIsDirectory

    background: Rectangle {
        color: _delegate.highlighted ? _delegate.palette.highlight : (_delegate.row % 2 === 0 ? _delegate.palette.base : _delegate.palette.alternateBase)
    }

    contentItem: Label {
        text: _delegate.cellText
        font: _delegate.font
        color: _delegate.highlighted ? _delegate.palette.highlightedText : (_delegate.managerItemIsDirectory ? _delegate.palette.link : _delegate.palette.text)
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
