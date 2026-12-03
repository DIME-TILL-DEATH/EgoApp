import QtQuick

ListView {
    id: root

    focus: true
    activeFocusOnTab: true
    boundsBehavior: Flickable.StopAtBounds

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

    Component.onCompleted: forceActiveFocus()
}
