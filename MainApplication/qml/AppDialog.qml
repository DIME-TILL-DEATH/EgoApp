import QtQuick
import QtQuick.Controls

Dialog {
    id: root

    Overlay.modal: Rectangle {
        color: AppGlobals.modalScrimColor(root.palette.window)
    }

    background: Rectangle {
        implicitWidth: 200
        implicitHeight: 100
        color: root.palette.window
        border.width: 1
        border.color: Qt.rgba(root.palette.windowText.r, root.palette.windowText.g, root.palette.windowText.b, 0.65)
    }
}
