import QtQuick
import QtQuick.Window

ListView {
    id: root
    signal navigationRequested
    focus: true
    activeFocusOnTab: true
    currentIndex: -1
    boundsBehavior: Flickable.StopAtBounds
    onActiveFocusChanged: if (activeFocus)
        navigationRequested()
    function moveSelection(delta) {
        if (!count)
            return;
        currentIndex = delta < 0 ? (currentIndex < 0 ? count - 1 : Math.max(0, currentIndex - 1)) : (currentIndex < 0 ? 0 : Math.min(count - 1, currentIndex + 1));
    }
    function focusWhenReady() {
        if (Window.window && visible)
            forceActiveFocus();
    }
    onWindowChanged: focusWhenReady()
    Component.onCompleted: Qt.callLater(focusWhenReady)
}
