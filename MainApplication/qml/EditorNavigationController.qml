import QtQuick
import QtQml

QtObject {
    readonly property int playlistContext: 0
    readonly property int audioTreeContext: 1
    property int activeContext: playlistContext
    property var playlistTarget: null
    property var audioTreeTarget: null
    function activatePlaylist() {
        activeContext = playlistContext;
    }
    function activateAudioTree() {
        activeContext = audioTreeContext;
    }
    function switchContext() {
        if (activeContext === playlistContext) {
            activateAudioTree();
            if (audioTreeTarget)
                audioTreeTarget.focusNavigationList();
        } else {
            activatePlaylist();
            if (playlistTarget)
                playlistTarget.focusNavigationList();
        }
    }
    function moveSelection(delta) {
        var target = activeContext === playlistContext ? playlistTarget : audioTreeTarget;
        if (target)
            target.moveSelection(delta);
    }
    function togglePlayback() {
        var target = activeContext === playlistContext ? playlistTarget : audioTreeTarget;
        if (target)
            target.togglePlayback();
    }
    function handleKey(key) {
        if (key === Qt.Key_Tab) {
            switchContext();
            return true;
        }
        if (key === Qt.Key_Up) {
            moveSelection(-1);
            return true;
        }
        if (key === Qt.Key_Down) {
            moveSelection(1);
            return true;
        }
        if (key === Qt.Key_Space) {
            togglePlayback();
            return true;
        }
        return false;
    }
}
