import QtQuick
import QtQuick.Controls

AppDialog {
    id: root
    property string htmlContent: ""

    title: qsTr("What’s new in EgoGIG %1").arg(Qt.application.version)
    modal: true
    anchors.centerIn: Overlay.overlay
    width: Math.min(parent ? parent.width - 40 : 560, 560)
    padding: 18
    standardButtons: Dialog.Ok

    contentItem: ScrollView {
        id: scrollView
        clip: true
        implicitWidth: Math.min(root.width - root.leftPadding - root.rightPadding, 520)
        implicitHeight: Math.min(changelogText.implicitHeight + 20, 360)
        contentWidth: availableWidth

        ScrollBar.vertical: ScrollBar {
            id: verticalScrollBar
        }

        Text {
            id: changelogText
            width: Math.max(0, scrollView.availableWidth - verticalScrollBar.implicitWidth - AppGlobals.defaultEdgeInset)
            textFormat: Text.RichText
            wrapMode: Text.Wrap
            color: root.palette.windowText
            text: root.htmlContent
        }
    }
}
