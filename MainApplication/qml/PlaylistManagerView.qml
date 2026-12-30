import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs as QmlDialogs

Rectangle {
    id: _root

    color: "transparent"

    readonly property real minimumEditorWidth: Math.ceil(_track1VolumeControl.implicitWidth + _track2VolumeControl.implicitWidth + 2 * AppGlobals.defaultEdgeInset + _playlistContent.Layout.minimumWidth)

    property bool currentPlaylistCorrupted: UiCore.currentPlaylist !== null && UiCore.currentPlaylist.corrupted
    property bool hasSelectedSong: UiCore.currentPlaylist !== null && _listView.currentIndex >= 0 && _listView.currentIndex < UiCore.currentPlaylist.rowCount()
    readonly property int selectedRow: _listView.currentIndex
    readonly property int selectedFileNum: hasSelectedSong ? UiCore.currentPlaylist.data(UiCore.currentPlaylist.index(_listView.currentIndex, 0), PlaylistModel.FileNumRole) : -1
    property alias navigationFocusItem: _listView
    property alias track1VolumeTarget: _track1VolumeControl
    property alias track2VolumeTarget: _track2VolumeControl
    property var navigationController: null
    property bool libraryDropActive: false
    property int libraryDropPosition: -1
    property real libraryDropIndicatorY: 0
    signal librarySongsDropped(var songPaths, int insertionPosition)
    signal navigationRequested
    signal damagedPlaylistDetected(string title, string description)
    function updateLibraryDropPosition(drag) {
        if (!drag.source || drag.source.isLibraryDrag !== true || UiCore.currentPlaylist === null)
            return;
        var contentY = drag.y + _listView.contentY;
        var row = _listView.indexAt(drag.x, contentY);
        if (row < 0) {
            _root.libraryDropPosition = UiCore.currentPlaylist.rowCount();
            _root.libraryDropIndicatorY = _listView.height - 2;
        } else {
            var item = _listView.itemAtIndex(row);
            var after = item !== null && contentY > item.y + item.height / 2;
            _root.libraryDropPosition = row + (after ? 1 : 0);
            _root.libraryDropIndicatorY = item !== null ? item.y - _listView.contentY + (after ? item.height : 0) : 0;
        }
        _root.libraryDropActive = true;
    }

    function formatDuration(milliseconds) {
        const seconds = Math.floor(milliseconds / 1000);
        const hours = Math.floor(seconds / 3600);
        const minutes = Math.floor(seconds / 60) % 60;
        const remainder = seconds % 60;
        return String(hours).padStart(2, "0") + ":" + String(minutes).padStart(2, "0") + ":" + String(remainder).padStart(2, "0");
    }

    function focusNavigationList() {
        _listView.forceActiveFocus(Qt.TabFocusReason);
    }
    function moveSelection(delta) {
        if (!_root.currentPlaylistCorrupted)
            _listView.moveSelection(delta);
    }
    function togglePlayback() {
        if (!_root.currentPlaylistCorrupted && _root.hasSelectedSong)
            SoundCore.PlayPause(SoundPlayer.PlayEgo, UiCore.currentPlaylist.index(_listView.currentIndex, 0));
    }

    function updatePlayNext(state) {
        var playlist = UiCore.currentPlaylist;
        if (playlist === null || !hasSelectedSong)
            return;
        var songIndex = playlist.index(_listView.currentIndex, 0);
        if (!playlist.setPlayNext(songIndex, state))
            _cbPlayNext.checked = playlist.data(songIndex, PlaylistModel.PlayNextRole);
    }

    TrackVolumeControl {
        id: _track1VolumeControl
        anchors.left: parent.left
        anchors.leftMargin: AppGlobals.defaultEdgeInset
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        trackNumber: 1
        dualMono: SoundCore.track1DualMono
        monoLeftVolume: SoundCore.track1MonoLeftVolume
        monoRightVolume: SoundCore.track1MonoRightVolume
        monoLeftMuted: SoundCore.track1MonoLeftMuted
        monoRightMuted: SoundCore.track1MonoRightMuted
        onMixModeRequested: value => SoundCore.track1DualMono = value
        onMonoLeftVolumeRequested: value => SoundCore.track1MonoLeftVolume = value
        onMonoRightVolumeRequested: value => SoundCore.track1MonoRightVolume = value
        onMonoLeftMuteRequested: SoundCore.track1MonoLeftMuted = !SoundCore.track1MonoLeftMuted
        onMonoRightMuteRequested: SoundCore.track1MonoRightMuted = !SoundCore.track1MonoRightMuted
        value: SoundCore.track1Volume
        muted: SoundCore.track1Muted
        leftEnabled: SoundCore.track1LEnabled
        rightEnabled: SoundCore.track1REnabled
        onSliderValueChanged: value => SoundCore.track1Volume = value
        onTrackMuteChanged: SoundCore.track1Muted = !SoundCore.track1Muted
        onLeftMuteChanged: value => SoundCore.track1LEnabled = value
        onRightMuteChanged: value => SoundCore.track1REnabled = value
    }

    TrackVolumeControl {
        id: _track2VolumeControl
        anchors.left: _track1VolumeControl.right
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        trackNumber: 2
        dualMono: SoundCore.track2DualMono
        monoLeftVolume: SoundCore.track2MonoLeftVolume
        monoRightVolume: SoundCore.track2MonoRightVolume
        monoLeftMuted: SoundCore.track2MonoLeftMuted
        monoRightMuted: SoundCore.track2MonoRightMuted
        onMixModeRequested: value => SoundCore.track2DualMono = value
        onMonoLeftVolumeRequested: value => SoundCore.track2MonoLeftVolume = value
        onMonoRightVolumeRequested: value => SoundCore.track2MonoRightVolume = value
        onMonoLeftMuteRequested: SoundCore.track2MonoLeftMuted = !SoundCore.track2MonoLeftMuted
        onMonoRightMuteRequested: SoundCore.track2MonoRightMuted = !SoundCore.track2MonoRightMuted
        value: SoundCore.track2Volume
        muted: SoundCore.track2Muted
        leftEnabled: SoundCore.track2LEnabled
        rightEnabled: SoundCore.track2REnabled
        onSliderValueChanged: value => SoundCore.track2Volume = value
        onTrackMuteChanged: SoundCore.track2Muted = !SoundCore.track2Muted
        onLeftMuteChanged: value => SoundCore.track2LEnabled = value
        onRightMuteChanged: value => SoundCore.track2REnabled = value
    }

    ColumnLayout {
        id: _playlistContent
        clip: true
        anchors.left: _track2VolumeControl.right
        anchors.leftMargin: AppGlobals.defaultEdgeInset
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.bottom: parent.bottom

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: false
            Layout.preferredHeight: 30
            spacing: 6

            Label {
                text: qsTr("Playlist:")
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.minimumWidth: 48
                Layout.preferredHeight: 28
                radius: 4
                color: "transparent"
                border.width: 1
                border.color: UiCore.currentPlaylist !== null ? palette.highlight : palette.mid

                Label {
                    anchors.fill: parent
                    anchors.leftMargin: 6
                    anchors.rightMargin: 6
                    verticalAlignment: Text.AlignVCenter
                    elide: Text.ElideMiddle
                    text: UiCore.currentPlaylist !== null ? UiCore.currentPlaylist.playlistPath : qsTr("No playlist selected")
                    opacity: _root.currentPlaylistCorrupted ? 0.45 : 1
                }
            }

            Button {
                objectName: "managePlaylistsButton"
                text: qsTr("Manage playlists…")
                Layout.minimumWidth: Math.max(implicitWidth, 240)
                Layout.preferredWidth: Layout.minimumWidth
                Layout.maximumWidth: Math.max(implicitWidth, 270)
                Layout.rightMargin: AppGlobals.defaultEdgeInset
                onClicked: _playlistManager.open()
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.rightMargin: AppGlobals.defaultEdgeInset
            visible: UiCore.currentPlaylist !== null

            Label {
                text: qsTr("Songs: %1").arg(UiCore.currentPlaylist !== null ? UiCore.currentPlaylist.songCount : 0)
            }

            Item {
                Layout.fillWidth: true
            }

            Label {
                text: {
                    const playlist = UiCore.currentPlaylist;
                    if (playlist === null)
                        return "";
                    if (playlist.durationState === PlaylistModel.DurationCalculating)
                        return qsTr("Total: Calculating…");
                    if (playlist.durationState === PlaylistModel.DurationReady)
                        return qsTr("Total: %1").arg(_root.formatDuration(playlist.totalDurationMs));
                    return qsTr("Total: %1").arg("—");
                }
            }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true

            color: "transparent"

            PlaylistSongListView {
                id: _listView
                clip: true

                anchors.fill: parent
                anchors.margins: 5
                enabled: !_root.currentPlaylistCorrupted
                opacity: _root.currentPlaylistCorrupted ? 0.45 : 1

                boundsBehavior: Flickable.StopAtBounds

                spacing: 2
                onNavigationRequested: _root.navigationRequested()
                Keys.priority: Keys.BeforeItem
                Keys.onPressed: function (event) {
                    if (!_root.navigationController)
                        return;
                    _root.navigationController.activatePlaylist();
                    if (_root.navigationController.handleKey(event.key))
                        event.accepted = true;
                }
                DropArea {
                    anchors.fill: parent

                    z: -5

                    onDropped: function (drag) {
                        // handling drop cancel
                        var from = drag.source.visualIndex;
                        var to = (drag.source as Item).dragParent.modelIndex;
                        _visualModel.items.move(from, to);
                    }
                }

                model: DelegateModel {
                    id: _visualModel

                    model: UiCore.currentPlaylist

                    delegate: DropArea {
                        id: _delegateRoot

                        height: 20
                        width: _listView.width - 20

                        property int modelIndex
                        property int visualIndex: DelegateModel.itemsIndex

                        property string trackT1Path: t1Path
                        property string trackT2Path: t2Path
                        property bool trackT1Missing: t1Missing
                        property bool trackT2Missing: t2Missing

                        onEntered: function (drag) {
                            if (drag.source.Drag.active) {
                                var from = drag.source.visualIndex;
                                var to = _thing.visualIndex;
                                _visualModel.items.move(from, to);
                            }
                        }

                        onDropped: function (drag) {
                            var from = (drag.source as Item).dragParent.modelIndex;
                            var to = (drag.source as Item).visualIndex;
                            if (!UiCore.currentPlaylist.moveSong(from, to))
                                _visualModel.items.move(to, from);
                        }

                        Rectangle {
                            id: _thing

                            width: _delegateRoot.width
                            height: _delegateRoot.height

                            color: "transparent"

                            property Item dragParent: _delegateRoot
                            property int visualIndex: _delegateRoot.visualIndex
                            property bool isPlaylistDrag: true
                            property string sourcePlaylistPath: UiCore.currentPlaylist ? UiCore.currentPlaylist.playlistPath : ""
                            property int sourceFileNum: fileNum

                            Drag.active: _mouseAreaDrag.drag.active
                            Drag.source: _thing
                            Drag.keys: ["ego-playlist-song"]
                            Drag.hotSpot.x: width / 2
                            Drag.hotSpot.y: height / 2

                            opacity: Drag.active ? 0.5 : 1

                            MouseArea {
                                id: _mouseAreaDrag
                                anchors.fill: parent

                                drag.target: _thing
                                drag.axis: Drag.YAxis

                                drag.minimumY: _listView.y
                                drag.maximumY: _listView.y + _listView.height - height

                                // (_listView.contentHeight < _listView.height ? _listView.contentHeight : _listView.height)
                                //      - height

                                onPressed: mouse => {
                                    _listView.forceActiveFocus();
                                    _listView.currentIndex = index;
                                    _delegateRoot.modelIndex = _thing.visualIndex;
                                }

                                onReleased: {
                                    _thing.Drag.drop();
                                    _listView.currentIndex = index;
                                }

                                onPositionChanged: mouse => {
                                    if (!_slowDownTimer.running) {
                                        if (mapToItem(_listView, mouse.x, mouse.y).y < _listView.y && _listView.contentY > _delegateRoot.height) {
                                            _listView.contentY = _listView.contentY - _delegateRoot.height;
                                        }
                                        if (mapToItem(_listView, mouse.x, mouse.y).y > _listView.y + _listView.height - height && _listView.contentY < _listView.contentHeight - _listView.height - height) {
                                            _listView.contentY = _listView.contentY + _delegateRoot.height;
                                        }
                                        _slowDownTimer.start();
                                    }
                                }

                                Timer {
                                    id: _slowDownTimer

                                    interval: 10
                                }
                            }

                            Row {
                                width: parent.width
                                height: parent.height

                                Label {
                                    id: _text

                                    width: parent.width - (_midiImage.visible ? _midiImage.width : 0) - (_nextImage.visible ? _nextImage.width : 0)
                                    color: fileMissing ? "red" : palette.text
                                    elide: Text.ElideMiddle
                                    wrapMode: Text.NoWrap
                                    clip: true
                                    verticalAlignment: Text.AlignVCenter

                                    text: (index + 1) + ((index != fileNum) ? "(" + fileNum + ".ego)" : "") + ": " + (t1Name !== "" ? t1Name : t2Name) + (t1Name !== "" && t2Name !== "" ? " | " + t2Name : "")
                                }

                                Image {
                                    id: _midiImage

                                    height: parent.height
                                    width: height

                                    visible: midiExist

                                    source: "qrc:/icons/midi.svg"
                                }

                                Image {
                                    id: _nextImage

                                    height: parent.height
                                    width: height

                                    visible: playNext

                                    source: "qrc:/icons/next.svg"
                                }
                            }

                            Rectangle {
                                anchors.fill: parent
                                color: "transparent"
                                border.width: visible ? 1 : 0
                                border.color: palette.highlightedText
                                visible: _listView.activeFocus && _listView.currentIndex === index
                                z: 1
                            }

                            states: State {
                                when: _mouseAreaDrag.drag.active

                                ParentChange {
                                    target: _thing
                                    parent: _listView
                                }

                                AnchorChanges {
                                    target: _thing
                                    anchors.horizontalCenter: undefined
                                    anchors.verticalCenter: undefined
                                }
                            }
                        }
                    }
                }

                DropArea {
                    id: _libraryPlaylistDropArea
                    parent: _listView
                    anchors.fill: _listView
                    z: 100
                    keys: ["ego-library-song"]

                    onEntered: function (drag) {
                        _root.updateLibraryDropPosition(drag);
                    }
                    onPositionChanged: function (drag) {
                        _root.updateLibraryDropPosition(drag);
                    }
                    onExited: {
                        _root.libraryDropActive = false;
                        _root.libraryDropPosition = -1;
                    }
                    onDropped: function (drag) {
                        if (!drag.source || drag.source.isLibraryDrag !== true)
                            return;
                        if (UiCore.currentPlaylist !== null && drag.source.songPaths.length > 0)
                            _root.librarySongsDropped(drag.source.songPaths, _root.libraryDropPosition);
                        _root.libraryDropActive = false;
                        _root.libraryDropPosition = -1;
                    }

                    Rectangle {
                        id: _libraryDropIndicator
                        x: 0
                        y: _root.libraryDropIndicatorY
                        width: parent.width
                        height: 2
                        color: palette.highlight
                        visible: _root.libraryDropActive
                        z: 2
                    }
                }

                highlightMoveDuration: 100
                highlight: Rectangle {
                    color: palette.highlight
                }

                ScrollBar.vertical: ScrollBar {
                    policy: ScrollBar.AlwaysOn
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: false
            Layout.preferredHeight: 36

            Button {
                id: _btnAddSong

                Layout.fillWidth: true
                Layout.minimumWidth: implicitWidth

                text: qsTr("ADD SONG")
                enabled: !_root.currentPlaylistCorrupted && UiCore.currentPlaylist !== null
                opacity: _root.currentPlaylistCorrupted ? 0.45 : 1

                onClicked: {
                    var playlist = UiCore.currentPlaylist;
                    if (playlist === null)
                        return;
                    var insertPosition = Math.max(0, _listView.currentIndex + 1);
                    if (playlist.insertRows(insertPosition, 1))
                        _listView.currentIndex = insertPosition;
                }

                Shortcut {
                    id: _shortcutAddSong

                    sequence: "Ctrl+S"

                    onActivated: {
                        if (_btnAddSong.enabled)
                            _btnAddSong.clicked();
                    }

                    Component.onCompleted: {
                        AppGlobals.addSongShortcut = _shortcutAddSong.nativeText;
                    }
                }
            }

            Button {
                id: _btnDeleteSong

                Layout.fillWidth: true
                Layout.minimumWidth: implicitWidth

                text: qsTr("DELETE SONG")

                enabled: !_root.currentPlaylistCorrupted && _root.hasSelectedSong

                onClicked: {
                    _removeSongConfirmationDialog.open();
                }

                Shortcut {
                    id: _shortcutDeleteSong

                    sequence: "Ctrl+D"

                    onActivated: {
                        if (_btnDeleteSong.enabled)
                            _btnDeleteSong.clicked();
                    }

                    Component.onCompleted: {
                        AppGlobals.deleteSongShortcut = _shortcutDeleteSong.nativeText;
                    }
                }
            }

            Button {
                Layout.fillWidth: true
                Layout.minimumWidth: implicitWidth

                text: qsTr("CHECK")
                Layout.rightMargin: AppGlobals.defaultEdgeInset

                enabled: UiCore.currentPlaylist !== null

                onClicked: {
                    UiCore.checkPlaylist(UiCore.currentPlaylist.playlistPath);
                }
            }
        }

        CheckBox {
            id: _cbPlayNext
            Layout.fillHeight: false
            Layout.preferredHeight: 30

            text: qsTr("Play next")
            enabled: !_root.currentPlaylistCorrupted && _root.hasSelectedSong
            opacity: _root.currentPlaylistCorrupted ? 0.45 : 1

            onClicked: _root.updatePlayNext(_cbPlayNext.checked)

            Binding {
                target: _cbPlayNext
                property: "checked"
                value: _root.hasSelectedSong ? UiCore.currentPlaylist.data(UiCore.currentPlaylist.index(_listView.currentIndex, 0), PlaylistModel.PlayNextRole) : false
                restoreMode: Binding.RestoreBinding
            }

            Shortcut {
                id: _shortcutPlayNext

                sequence: "Ctrl+N"

                onActivated: {
                    if (!_cbPlayNext.enabled || !_root.hasSelectedSong)
                        return;
                    var playlist = UiCore.currentPlaylist;
                    var songIndex = playlist.index(_listView.currentIndex, 0);
                    _root.updatePlayNext(!playlist.data(songIndex, PlaylistModel.PlayNextRole));
                }

                Component.onCompleted: {
                    AppGlobals.togglePlayNextShortcut = _shortcutPlayNext.nativeText;
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: false
            Layout.preferredHeight: 36

            Label {
                text: "T1"
            }

            TextField {
                id: _t1PathFiled

                readOnly: true
                Layout.fillWidth: true
                Layout.minimumWidth: 48

                text: _listView.currentItem ? _listView.currentItem.trackT1Path : ""
                color: _listView.currentItem && _listView.currentItem.trackT1Missing ? "red" : palette.text
            }

            Button {
                id: _btnSetLinkT1

                text: qsTr("Set link")
                Layout.rightMargin: AppGlobals.defaultEdgeInset

                enabled: !_root.currentPlaylistCorrupted && _root.hasSelectedSong && UiCore.sdContentModel.canSetTrack
                opacity: _root.currentPlaylistCorrupted ? 0.45 : 1

                onClicked: {
                    if (!_root.hasSelectedSong)
                        return;
                    var indx = UiCore.currentPlaylist.index(_listView.currentIndex, 0);
                    UiCore.currentPlaylist.setLink(indx, 0, UiCore.sdContentModel.selectedPath);
                }

                Shortcut {
                    id: _shortcutSetLink1

                    sequence: "1"

                    onActivated: {
                        if (_btnSetLinkT1.enabled)
                            _btnSetLinkT1.clicked();
                    }

                    Component.onCompleted: {
                        AppGlobals.setLink1Shortcut = _shortcutSetLink1.nativeText;
                    }
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: false
            Layout.preferredHeight: 36

            Label {
                text: "T2"
            }

            TextField {
                id: _t2PathFiled

                readOnly: true
                Layout.fillWidth: true
                Layout.minimumWidth: 48

                text: _listView.currentItem ? _listView.currentItem.trackT2Path : ""
                color: _listView.currentItem && _listView.currentItem.trackT2Missing ? "red" : palette.text
            }

            Button {
                text: qsTr("Clear")
                enabled: !_root.currentPlaylistCorrupted && _root.hasSelectedSong
                opacity: _root.currentPlaylistCorrupted ? 0.45 : 1
                onClicked: {
                    if (!_root.hasSelectedSong)
                        return;
                    var indx = UiCore.currentPlaylist.index(_listView.currentIndex, 0);
                    UiCore.currentPlaylist.setLink(indx, 1, "");
                }
            }

            Button {
                id: _btnSetLinkT2

                text: qsTr("Set link")
                Layout.rightMargin: AppGlobals.defaultEdgeInset

                enabled: !_root.currentPlaylistCorrupted && _root.hasSelectedSong && UiCore.sdContentModel.canSetTrack
                opacity: _root.currentPlaylistCorrupted ? 0.45 : 1
                onClicked: {
                    if (!_root.hasSelectedSong)
                        return;
                    var indx = UiCore.currentPlaylist.index(_listView.currentIndex, 0);
                    UiCore.currentPlaylist.setLink(indx, 1, UiCore.sdContentModel.selectedPath);
                }

                Shortcut {
                    id: _shortcutSetLink2

                    sequence: "2"

                    onActivated: {
                        if (_btnSetLinkT2.enabled)
                            _btnSetLinkT2.clicked();
                    }

                    Component.onCompleted: {
                        AppGlobals.setLink2Shortcut = _shortcutSetLink2.nativeText;
                    }
                }
            }
        }

        PlayerPanel {
            controlsEnabled: !_root.currentPlaylistCorrupted && _root.hasSelectedSong
            opacity: _root.currentPlaylistCorrupted ? 0.45 : 1

            label: qsTr("EGO player")
            trackLabel: SoundCore.egoSongPlaying

            Layout.fillWidth: true
            Layout.minimumHeight: 80
            Layout.preferredHeight: 80
            Layout.maximumHeight: 80
            Layout.rightMargin: AppGlobals.defaultEdgeInset

            value: SoundCore.egoTrackPosition
            duration: SoundCore.egoTrackDuration
            playbackActive: SoundCore.egoPlaybackActive

            onPlayPause: {
                if (_root.currentPlaylistCorrupted || UiCore.currentPlaylist === null)
                    return;
                var indx = UiCore.currentPlaylist.index(_listView.currentIndex, 0);
                SoundCore.PlayPause(SoundPlayer.PlayEgo, indx);
            }

            onStop: {
                SoundCore.stop();
            }

            onMoved: {
                SoundCore.setPosition(SoundPlayer.PlayEgo, duration * position);
            }
        }
    }

    PlaylistManagerDialog {
        id: _playlistManager
        parent: Overlay.overlay
        anchors.centerIn: Overlay.overlay
    }

    Connections {
        target: UiCore

        function onCurrentPlaylistChanged() {
            _listView.currentIndex = -1;
            if (UiCore.currentPlaylist !== null && UiCore.currentPlaylist.corrupted)
                _root.damagedPlaylistDetected(qsTr("Damaged playlist"), qsTr("This playlist contains invalid or unreadable .ego files or incorrect .ego numbering. Editing and playback are disabled until the playlist files are fixed."));
        }
    }

    QmlDialogs.MessageDialog {
        id: _removeSongConfirmationDialog

        title: qsTr("Remove song?")

        text: qsTr("Do you really want to delete song?")

        buttons: QmlDialogs.MessageDialog.Ok | QmlDialogs.MessageDialog.Cancel

        onAccepted: {
            var removedRow = _listView.currentIndex;
            if (UiCore.currentPlaylist.removeRows(removedRow, 1))
                _listView.currentIndex = Math.min(removedRow, UiCore.currentPlaylist.rowCount() - 1);
        }
    }
}
