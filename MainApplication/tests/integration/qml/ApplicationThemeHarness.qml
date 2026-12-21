import QtQuick
import QtQuick.Controls
import EgoApp

ApplicationWindow {
    id: root

    width: 480
    height: 320
    visible: true

    property color expectedWindowColor: "#182838"
    property color expectedWindowTextColor: "#e8eef4"

    palette.window: expectedWindowColor
    palette.windowText: expectedWindowTextColor
    palette.highlight: "#d07838"
    palette.mid: "#607080"

    Rectangle {
        id: tourTarget
        x: 32
        y: 32
        width: 120
        height: 32
    }

    ApplicationTour {
        anchors.fill: parent
        applicationPalette: root.palette
        content: QtObject {
            property var tourSteps: [{
                    title: "Test step",
                    description: "Test description"
                }]
        }
        workspaceTarget: tourTarget
        active: true
    }
}
