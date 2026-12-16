import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: _root

    property int mode: 0
    property var navigationController: null
    property alias libraryManagerView: _libraryManagerView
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

        RowLayout {
            Layout.fillWidth: true
            Layout.preferredHeight: 32
            spacing: 4

            ButtonGroup {
                id: _modeGroup
            }

            Button {
                id: _mediaButton
                text: qsTr("MEDIA")
                checkable: true
                checked: _root.mode === 0
                ButtonGroup.group: _modeGroup
                Layout.fillWidth: true
                onClicked: _root.mode = 0
            }

            Button {
                id: _songsButton
                text: qsTr("SONGS")
                checkable: true
                checked: _root.mode === 1
                ButtonGroup.group: _modeGroup
                Layout.fillWidth: true
                onClicked: {
                    _root.mode = 1;
                    UiCore.libraryManager.refresh();
                }
            }
        }

        StackLayout {
            id: _managerStack
            Layout.fillWidth: true
            Layout.fillHeight: true
            currentIndex: _root.mode

            SdContentManager {
                id: _sdManager
                navigationController: _root.navigationController
                onNavigationRequested: _root.navigationRequested()
            }

            LibraryManagerView {
                id: _libraryManagerView
                navigationController: _root.navigationController
                onNavigationRequested: _root.navigationRequested()
            }
        }
    }
}
