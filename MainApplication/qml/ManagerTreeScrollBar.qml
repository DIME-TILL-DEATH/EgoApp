import QtQuick
import QtQuick.Controls

ScrollBar {
    id: _root

    required property TreeView treeView

    anchors.top: treeView.top
    anchors.bottom: treeView.bottom
    anchors.right: parent.right
    width: 12
    padding: 2
    z: 2

    palette: treeView.palette
    policy: treeView.contentHeight > treeView.height ? ScrollBar.AlwaysOn : ScrollBar.AlwaysOff
    interactive: true
    hoverEnabled: true

    // Qt sizes and positions contentItem from the attached Flickable's visibleArea.
    minimumSize: Math.min(1, 12 / Math.max(1, availableHeight))

    background: Rectangle {
        radius: width / 2
        color: _root.palette.base
        border.color: _root.palette.mid
        border.width: 1
    }

    contentItem: Rectangle {
        implicitWidth: 8
        implicitHeight: 8
        radius: Math.min(width, height) / 2
        color: _root.palette.text
    }
}
