import QtQuick
import QtQuick.Controls

Dialog {
    id: root
    property string htmlContent: ""

    title: qsTr("What’s new in EgoGig %1").arg(Qt.application.version)
    modal: true
    anchors.centerIn: Overlay.overlay
    width: Math.min(parent ? parent.width - 40 : 560, 560)
    padding: 18
    standardButtons: Dialog.Ok

    background: Rectangle {
        radius: 12
        color: root.palette.window
        border.color: root.palette.highlight
        border.width: 2
    }

    contentItem: ScrollView {
        id: scrollView
        clip: true
        implicitWidth: Math.min(root.width - root.leftPadding - root.rightPadding, 520)
        implicitHeight: Math.min(changelogText.implicitHeight + 20, 360)
        contentWidth: availableWidth

        Text {
            id: changelogText
            width: scrollView.availableWidth
            textFormat: Text.RichText
            wrapMode: Text.WordWrap
            color: root.palette.windowText
            text: root.htmlContent
        }
    }
}
