import QtQuick

ListView {
    id: root

    focus: true
    activeFocusOnTab: true
    currentIndex: -1
    boundsBehavior: Flickable.StopAtBounds

    Keys.enabled: root.activeFocus
    Keys.priority: Keys.BeforeItem

    Keys.onUpPressed: function(event) {
        if (count === 0)
            return;

        currentIndex = currentIndex < 0 ? count - 1 : Math.max(0, currentIndex - 1);
        event.accepted = true;
    }

    Keys.onDownPressed: function(event) {
        if (count === 0)
            return;

        currentIndex = currentIndex < 0 ? 0 : Math.min(count - 1, currentIndex + 1);
        event.accepted = true;
    }

    function focusWhenReady() {
        if (window && visible)
            forceActiveFocus()
    }

    onWindowChanged: focusWhenReady()
    Component.onCompleted: Qt.callLater(focusWhenReady)
}
