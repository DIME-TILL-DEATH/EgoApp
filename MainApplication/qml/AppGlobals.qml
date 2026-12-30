pragma Singleton
import QtQuick

QtObject {
    readonly property int defaultEdgeInset: 8
    readonly property int managerTreeRowHeight: 28
    function modalScrimColor(windowColor: color): color {
        const luminance = 0.2126 * windowColor.r + 0.7152 * windowColor.g + 0.0722 * windowColor.b;
        return Qt.rgba(0, 0, 0, luminance < 0.5 ? 0.55 : 0.40);
    }

    property string addSongShortcut
    property string deleteSongShortcut
    property string setLink1Shortcut
    property string setLink2Shortcut
    property string togglePlayNextShortcut
    property string playEgoShortcut
    property string playWavShortcut
}
