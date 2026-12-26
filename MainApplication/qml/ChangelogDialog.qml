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
        // Keep the style-provided scrollbar outside the text viewport.
        rightPadding: (ScrollBar.vertical ? ScrollBar.vertical.implicitWidth : 0) + AppGlobals.defaultEdgeInset
        contentWidth: availableWidth
        contentHeight: changelogText.implicitHeight

        ScrollBar.vertical.policy: contentHeight > availableHeight ? ScrollBar.AlwaysOn : ScrollBar.AlwaysOff
        ScrollBar.vertical.interactive: true
        ScrollBar.horizontal.policy: ScrollBar.AlwaysOff

        Text {
            id: changelogText
            width: scrollView.availableWidth
            textFormat: Text.RichText
            wrapMode: Text.Wrap
            color: root.palette.windowText
            text: root.htmlContent
        }
    }
}
