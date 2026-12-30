import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: _root

    property int mode: 0
    readonly property real minimumEditorWidth: Math.max(_modeTabs.Layout.minimumWidth + 2 * AppGlobals.defaultEdgeInset, mode === 1 ? _libraryManagerView.minimumEditorWidth : _sdManager.minimumEditorWidth)
    property int playlistSelectedRow: -1
    property bool playlistHasSelectedSong: false
    property int playlistSelectedFileNum: -1
    property bool playlistCorrupted: false
    property var navigationController: null
    property alias libraryManagerView: _libraryManagerView
    property alias modeTabsTarget: _modeTabs
    readonly property var previewVolumeTarget: _sdManager.wavVolumeTarget
    readonly property var navigationFocusItem: mode === 0 ? _sdManager.navigationFocusItem : _libraryManagerView.navigationFocusItem
    signal navigationRequested

    function focusNavigationList() {
        if (mode === 0)
            _sdManager.focusNavigationList();
        else
            _libraryManagerView.focusNavigationList();
    }

    function moveSelection(delta) {
        if (mode === 0)
            _sdManager.moveSelection(delta);
        else
            _libraryManagerView.moveSelection(delta);
    }

    function togglePlayback() {
        if (mode === 0)
            _sdManager.togglePlayback();
        else
            _libraryManagerView.togglePlayback();
    }

    function copyFromPlaylist(playlistPath, fileNum) {
        _libraryManagerView.copyFromPlaylist(playlistPath, fileNum);
    }

    function copyToPlaylist(playlistPath, insertionPosition) {
        _libraryManagerView.copyToPlaylist(playlistPath, insertionPosition);
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 5

        TabBar {
            id: _modeTabs
            Layout.leftMargin: AppGlobals.defaultEdgeInset
            Layout.rightMargin: AppGlobals.defaultEdgeInset
            Layout.fillWidth: true
            Layout.preferredHeight: 34
            currentIndex: _root.mode
            onCurrentIndexChanged: {
                if (_root.mode !== currentIndex)
                    _root.mode = currentIndex;
            }

            TabButton {
                text: qsTr("MEDIA")
                background: Rectangle {
                    color: parent.checked ? palette.highlight : palette.button
                    border.color: parent.checked ? palette.highlight : palette.mid
                    radius: 4
                }
                contentItem: Label {
                    text: parent.text
                    color: parent.checked ? palette.highlightedText : palette.buttonText
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
            }

            TabButton {
                text: qsTr("SONGS")
                background: Rectangle {
                    color: parent.checked ? palette.highlight : palette.button
                    border.color: parent.checked ? palette.highlight : palette.mid
                    radius: 4
                }
                contentItem: Label {
                    text: parent.text
                    color: parent.checked ? palette.highlightedText : palette.buttonText
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
            }
        }

        StackLayout {
            id: _managerStack
            Layout.fillWidth: true
            Layout.fillHeight: true
            currentIndex: _root.mode

            SDContentManagerView {
                id: _sdManager
                navigationController: _root.navigationController
                onNavigationRequested: _root.navigationRequested()
            }

            LibraryManagerView {
                id: _libraryManagerView
                playlistSelectedRow: _root.playlistSelectedRow
                playlistHasSelectedSong: _root.playlistHasSelectedSong
                playlistSelectedFileNum: _root.playlistSelectedFileNum
                playlistCorrupted: _root.playlistCorrupted
                navigationController: _root.navigationController
                onNavigationRequested: _root.navigationRequested()
            }
        }
    }
}
