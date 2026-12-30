import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs

Item {
    id: _root

    readonly property real minimumEditorWidth: Math.ceil(_track1VolumeControl.implicitWidth + _track2VolumeControl.implicitWidth + 2 * AppGlobals.defaultEdgeInset + _libraryContent.Layout.minimumWidth)

    property var navigationController: null
    property int playlistSelectedRow: -1
    property bool playlistHasSelectedSong: false
    property int playlistSelectedFileNum: -1
    property bool playlistCorrupted: false
    property alias navigationFocusItem: _treeView
    property int anchorRow: -1
    property string pendingPlaylistPath: ""
    property int pendingFileNum: -1
    property string pendingFileName: ""
    property string pendingLibraryDirectory: ""
    property bool libraryDragActive: false
    property int selectionRevision: 0
    readonly property int selectedSongCount: {
        selectionRevision;
        return selectedSongPaths().length;
    }
    readonly property int selectedEntryCount: {
        selectionRevision;
        return selectedTopLevelPaths().length;
    }
    readonly property int selectedItemCount: {
        selectionRevision;
        return _selectionModel.selectedIndexes.length;
    }

    signal navigationRequested

    function focusNavigationList() {
        _treeView.forceActiveFocus(Qt.TabFocusReason);
    }

    function selectedSongPaths() {
        return UiCore.libraryManager.proxyModel.selectedSongPaths(_selectionModel.selectedIndexes);
    }

    function currentDirectory() {
        return UiCore.libraryManager.proxyModel.directoryForIndex(_selectionModel.currentIndex);
    }

    function moveSelection(delta) {
        if (_treeView.rows <= 0)
            return;
        var row = _selectionModel.currentIndex.valid ? _treeView.rowAtIndex(_selectionModel.currentIndex) : -1;
        var nextRow = row < 0 ? (delta < 0 ? _treeView.rows - 1 : 0) : Math.max(0, Math.min(_treeView.rows - 1, row + delta));
        var index = _treeView.index(nextRow, 0);
        if (index.valid) {
            _selectionModel.setCurrentIndex(index, ItemSelectionModel.ClearAndSelect);
            anchorRow = nextRow;
            _treeView.forceActiveFocus();
        }
    }

    function applySelection(index, row, modifiers) {
        if (modifiers & Qt.ShiftModifier) {
            selectRange(row);
            _selectionModel.setCurrentIndex(index, ItemSelectionModel.NoUpdate);
            return;
        }
        if (modifiers & Qt.ControlModifier) {
            _selectionModel.select(index, ItemSelectionModel.Toggle | ItemSelectionModel.Rows);
            _selectionModel.setCurrentIndex(index, ItemSelectionModel.NoUpdate);
            anchorRow = row;
            return;
        }
        _selectionModel.setCurrentIndex(index, ItemSelectionModel.ClearAndSelect);
        anchorRow = row;
    }

    function selectRange(row) {
        if (anchorRow < 0)
            anchorRow = row;
        _selectionModel.clearSelection();
        var first = Math.min(anchorRow, row);
        var last = Math.max(anchorRow, row);
        for (var currentRow = first; currentRow <= last; ++currentRow) {
            var rangeIndex = _treeView.index(currentRow, 0);
            if (rangeIndex.valid)
                _selectionModel.select(rangeIndex, ItemSelectionModel.Select | ItemSelectionModel.Rows);
        }
    }

    function togglePlayback() {
        var paths = selectedSongPaths();
        if (paths.length === 0)
            return;
        playLibrarySong(paths[0]);
    }

    function playLibrarySong(relativePath) {
        var info = UiCore.libraryManager.playbackInfo(relativePath);
        if (Object.keys(info).length === 0)
            return;
        SoundCore.playPauseLibrary(info.track1Path, info.track2Path, info.songName, relativePath);
    }

    function copyToPlaylist(playlistPath, insertionPosition, draggedSongPaths) {
        var paths = draggedSongPaths && draggedSongPaths.length > 0 ? draggedSongPaths : selectedSongPaths();
        if (paths.length === 0 || !playlistPath)
            return;
        var result = UiCore.libraryManager.copySongsToPlaylist(paths, playlistPath, insertionPosition);
        var errors = result.errors || [];
        if (errors.length > 0) {
            _transferErrorsDialog.title = qsTr("Some songs were not copied");
            _transferErrorsDialog.text = errors.join("\n");
            _transferErrorsDialog.open();
        }
    }

    function copyFromPlaylist(playlistPath, fileNum, libraryDirectory) {
        if (!playlistPath || fileNum < 0)
            return;
        pendingPlaylistPath = playlistPath;
        pendingFileNum = fileNum;
        pendingLibraryDirectory = libraryDirectory === undefined ? currentDirectory() : libraryDirectory;
        pendingFileName = _automaticName.checked ? UiCore.libraryManager.suggestedFileName(playlistPath, fileNum) : "";
        if (_automaticName.checked)
            preparePlaylistCopy();
        else
            _fileNameDialog.open();
    }

    function preparePlaylistCopy() {
        var name = pendingFileName.trim();
        if (!name)
            return;
        if (!name.toLowerCase().endsWith(".ego"))
            name += ".ego";
        pendingFileName = name;
        if (UiCore.libraryManager.songExists(pendingLibraryDirectory, name))
            _overwriteDialog.open();
        else
            performPlaylistCopy(false);
    }

    function performPlaylistCopy(replaceExisting) {
        if (!UiCore.libraryManager.copyPlaylistSongToLibrary(pendingPlaylistPath, pendingFileNum, pendingLibraryDirectory, pendingFileName, replaceExisting))
            return;
        _treeView.forceActiveFocus();
    }

    function selectedTopLevelPaths() {
        return UiCore.libraryManager.proxyModel.selectedTopLevelPaths(_selectionModel.selectedIndexes);
    }

    TrackVolumeControl {
        id: _track1VolumeControl
        anchors.right: _track2VolumeControl.left
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        trackNumber: 1
        dualMono: SoundCore.libraryTrack1DualMono
        monoLeftVolume: SoundCore.libraryTrack1MonoLeftVolume
        monoRightVolume: SoundCore.libraryTrack1MonoRightVolume
        monoLeftMuted: SoundCore.libraryTrack1MonoLeftMuted
        monoRightMuted: SoundCore.libraryTrack1MonoRightMuted
        onMixModeRequested: value => SoundCore.libraryTrack1DualMono = value
        onMonoLeftVolumeRequested: value => SoundCore.libraryTrack1MonoLeftVolume = value
        onMonoRightVolumeRequested: value => SoundCore.libraryTrack1MonoRightVolume = value
        onMonoLeftMuteRequested: SoundCore.libraryTrack1MonoLeftMuted = !SoundCore.libraryTrack1MonoLeftMuted
        onMonoRightMuteRequested: SoundCore.libraryTrack1MonoRightMuted = !SoundCore.libraryTrack1MonoRightMuted
        value: SoundCore.libraryTrack1Volume
        muted: SoundCore.libraryTrack1Muted
        leftEnabled: SoundCore.libraryTrack1LEnabled
        rightEnabled: SoundCore.libraryTrack1REnabled
        onSliderValueChanged: value => SoundCore.libraryTrack1Volume = value
        onTrackMuteChanged: SoundCore.libraryTrack1Muted = !SoundCore.libraryTrack1Muted
        onLeftMuteChanged: value => SoundCore.libraryTrack1LEnabled = value
        onRightMuteChanged: value => SoundCore.libraryTrack1REnabled = value
    }

    TrackVolumeControl {
        id: _track2VolumeControl
        anchors.right: parent.right
        anchors.rightMargin: AppGlobals.defaultEdgeInset
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        trackNumber: 2
        dualMono: SoundCore.libraryTrack2DualMono
        monoLeftVolume: SoundCore.libraryTrack2MonoLeftVolume
        monoRightVolume: SoundCore.libraryTrack2MonoRightVolume
        monoLeftMuted: SoundCore.libraryTrack2MonoLeftMuted
        monoRightMuted: SoundCore.libraryTrack2MonoRightMuted
        onMixModeRequested: value => SoundCore.libraryTrack2DualMono = value
        onMonoLeftVolumeRequested: value => SoundCore.libraryTrack2MonoLeftVolume = value
        onMonoRightVolumeRequested: value => SoundCore.libraryTrack2MonoRightVolume = value
        onMonoLeftMuteRequested: SoundCore.libraryTrack2MonoLeftMuted = !SoundCore.libraryTrack2MonoLeftMuted
        onMonoRightMuteRequested: SoundCore.libraryTrack2MonoRightMuted = !SoundCore.libraryTrack2MonoRightMuted
        value: SoundCore.libraryTrack2Volume
        muted: SoundCore.libraryTrack2Muted
        leftEnabled: SoundCore.libraryTrack2LEnabled
        rightEnabled: SoundCore.libraryTrack2REnabled
        onSliderValueChanged: value => SoundCore.libraryTrack2Volume = value
        onTrackMuteChanged: SoundCore.libraryTrack2Muted = !SoundCore.libraryTrack2Muted
        onLeftMuteChanged: value => SoundCore.libraryTrack2LEnabled = value
        onRightMuteChanged: value => SoundCore.libraryTrack2REnabled = value
    }

    RowLayout {
        id: _libraryContent
        clip: true
        anchors.left: parent.left
        anchors.right: _track1VolumeControl.left
        anchors.rightMargin: AppGlobals.defaultEdgeInset
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        spacing: AppGlobals.defaultEdgeInset

        ColumnLayout {
            Layout.minimumWidth: 44
            Layout.preferredWidth: 44
            Layout.maximumWidth: 44
            Layout.fillHeight: true
            spacing: 8

            Button {
                text: "←"
                Layout.fillWidth: true
                enabled: selectedSongCount > 0 && UiCore.currentPlaylist !== null && !UiCore.currentPlaylist.corrupted
                ToolTip.visible: hovered
                ToolTip.text: qsTr("Copy selected Library songs to Playlist")
                onClicked: copyToPlaylist(UiCore.currentPlaylist.playlistPath, _root.playlistSelectedRow >= 0 ? _root.playlistSelectedRow + 1 : UiCore.currentPlaylist.rowCount())
            }
            Button {
                text: "→"
                Layout.fillWidth: true
                enabled: _root.playlistHasSelectedSong && !_root.playlistCorrupted
                ToolTip.visible: hovered
                ToolTip.text: qsTr("Copy selected Playlist song to Library")
                onClicked: copyFromPlaylist(UiCore.currentPlaylist.playlistPath, _root.playlistSelectedFileNum)
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 5

            RowLayout {
                Layout.fillWidth: true
                Layout.preferredHeight: 30
                TextField {
                    Layout.fillWidth: true
                    Layout.minimumWidth: 70
                    placeholderText: qsTr("Filter")
                    onTextEdited: UiCore.libraryManager.proxyModel.filterString = text
                }
                Button {
                    text: qsTr("Expand all")
                    onClicked: _treeView.expandRecursively(0)
                }
                Button {
                    text: qsTr("Collapse all")
                    onClicked: _treeView.collapseRecursively(0)
                }
            }

            Item {
                id: _treeViewContainer
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.minimumHeight: 100
                Layout.preferredHeight: 200

                TreeView {
                    id: _treeView
                    objectName: "libraryTreeView"
                    anchors.fill: parent
                    anchors.rightMargin: _verticalScrollBar.width + AppGlobals.defaultEdgeInset
                    clip: true
                    // All visible rows have a known height; avoid estimating the scroll range.
                    contentHeight: rows * AppGlobals.managerTreeRowHeight + Math.max(0, rows - 1) * rowSpacing
                    rowHeightProvider: function (row) {
                        return AppGlobals.managerTreeRowHeight;
                    }
                    onWidthChanged: forceLayout()
                    columnWidthProvider: function (column) {
                        return width;
                    }
                    boundsBehavior: Flickable.StopAtBounds
                    model: UiCore.workspaceSelectionRequired ? null : UiCore.libraryManager.proxyModel
                    selectionModel: ItemSelectionModel {
                        id: _selectionModel
                    }

                    DropArea {
                        anchors.fill: parent
                        keys: ["ego-playlist-song"]
                        z: -1
                        onDropped: function (drag) {
                            if (drag.source && drag.source.isPlaylistDrag === true)
                                _root.copyFromPlaylist(drag.source.sourcePlaylistPath, drag.source.sourceFileNum, _root.currentDirectory());
                        }
                    }

                    delegate: ManagerTreeViewDelegate {
                        id: _delegate
                        treeActiveFocus: _treeView.activeFocus

                        DropArea {
                            anchors.fill: parent
                            keys: ["ego-playlist-song"]
                            z: 4

                            Rectangle {
                                anchors.fill: parent
                                color: "transparent"
                                border.width: parent.containsDrag ? 2 : 0
                                border.color: palette.highlight
                            }

                            onDropped: function (drag) {
                                if (!drag.source || drag.source.isPlaylistDrag !== true)
                                    return;
                                var index = _treeView.index(_delegate.row, _delegate.column);
                                var directory = UiCore.libraryManager.proxyModel.directoryForIndex(index);
                                _root.copyFromPlaylist(drag.source.sourcePlaylistPath, drag.source.sourceFileNum, directory);
                            }
                        }

                        MouseArea {
                            id: _libraryDragArea
                            x: _delegate.depth * 20 + 24
                            width: Math.max(0, parent.width - x)
                            height: parent.height
                            acceptedButtons: Qt.LeftButton
                            drag.target: _delegate.managerItemIsDirectory ? null : _libraryDragProxy
                            drag.threshold: 8

                            onPressed: mouse => {
                                var point = mapToItem(_root, mouse.x, mouse.y);
                                _libraryDragProxy.x = point.x - 110;
                                _libraryDragProxy.y = point.y - _libraryDragProxy.height / 2;
                                _libraryDragProxy.visible = false;
                                _libraryDragProxy.songPaths = [];
                                _libraryDragProxy.dragInitialized = false;
                                _libraryDragProxy.dragModifiers = mouse.modifiers;
                            }

                            onPositionChanged: mouse => {
                                if (!drag.active || _libraryDragProxy.dragInitialized)
                                    return;
                                var index = _treeView.index(_delegate.row, _delegate.column);
                                if (!index.valid)
                                    return;
                                if (!_selectionModel.isSelected(index) || (_libraryDragProxy.dragModifiers & Qt.ShiftModifier))
                                    _root.applySelection(index, _delegate.row, _libraryDragProxy.dragModifiers);
                                _libraryDragProxy.songPaths = _root.selectedSongPaths();
                                _libraryDragProxy.dragInitialized = true;
                                _root.libraryDragActive = _libraryDragProxy.songPaths.length > 0;
                                _libraryDragProxy.visible = _root.libraryDragActive;
                            }

                            onReleased: {
                                if (_libraryDragProxy.dragInitialized)
                                    _libraryDragProxy.Drag.drop();
                                _root.libraryDragActive = false;
                                _libraryDragProxy.visible = false;
                                _libraryDragProxy.dragInitialized = false;
                            }

                            onCanceled: {
                                _root.libraryDragActive = false;
                                _libraryDragProxy.visible = false;
                                _libraryDragProxy.dragInitialized = false;
                            }

                            onClicked: mouse => {
                                var index = _treeView.index(_delegate.row, _delegate.column);
                                if (!index.valid)
                                    return;
                                _root.applySelection(index, _delegate.row, mouse.modifiers);
                                _treeView.forceActiveFocus();
                                _root.navigationRequested();
                            }
                        }
                    }

                    onActiveFocusChanged: if (activeFocus)
                        _root.navigationRequested()

                    Keys.priority: Keys.BeforeItem
                    Keys.onPressed: function (event) {
                        if (event.key === Qt.Key_A && (event.modifiers & Qt.ControlModifier)) {
                            _selectionModel.clearSelection();
                            UiCore.libraryManager.proxyModel.allIndexes().forEach(function (index) {
                                _selectionModel.select(index, ItemSelectionModel.Select | ItemSelectionModel.Rows);
                            });
                            event.accepted = true;
                            return;
                        }
                        if (!_root.navigationController)
                            return;
                        _root.navigationController.activateAudioTree();
                        if (_root.navigationController.handleKey(event.key))
                            event.accepted = true;
                    }

                    ScrollBar.vertical: ManagerTreeScrollBar {
                        id: _verticalScrollBar
                        parent: _treeViewContainer
                        treeView: _treeView
                    }

                    Connections {
                        target: UiCore.libraryManager.proxyModel
                        function onModelReset() {
                            _selectionModel.clearSelection();
                            _root.anchorRow = -1;
                            _root.selectionRevision += 1;
                        }
                    }

                    Connections {
                        target: _selectionModel
                        function onSelectionChanged() {
                            _root.selectionRevision += 1;
                        }
                        function onCurrentChanged() {
                            _root.selectionRevision += 1;
                        }
                    }
                }
            }

            CheckBox {
                id: _automaticName
                text: qsTr("Automatically assign name")
                checked: true
                Layout.preferredHeight: 28
            }

            RowLayout {
                Layout.fillWidth: true
                Layout.preferredHeight: 36

                Button {
                    text: qsTr("ADD FOLDER")
                    Layout.fillWidth: true
                    Layout.minimumWidth: implicitWidth
                    onClicked: _folderNameDialog.open()
                }
                Button {
                    text: qsTr("RENAME")
                    Layout.fillWidth: true
                    Layout.minimumWidth: implicitWidth
                    enabled: selectedItemCount === 1
                    onClicked: {
                        var index = _selectionModel.currentIndex;
                        if (index.valid) {
                            _renameField.text = index.data(LibraryManager.NameRole);
                            _renameDialog.open();
                        }
                    }
                }
                Button {
                    text: qsTr("DELETE")
                    Layout.fillWidth: true
                    Layout.minimumWidth: implicitWidth
                    enabled: selectedEntryCount > 0
                    onClicked: _deleteDialog.open()
                }
            }

            RowLayout {
                Layout.fillWidth: true
                Layout.minimumHeight: 80
                Layout.preferredHeight: 80
                Layout.maximumHeight: 80
                spacing: 3

                PlayerPanel {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    label: qsTr("LIBRARY player")
                    trackLabel: SoundCore.librarySongPlaying
                    value: SoundCore.libraryTrackPosition
                    duration: SoundCore.libraryTrackDuration
                    playbackActive: SoundCore.libraryPlaybackActive
                    controlsEnabled: selectedSongCount > 0
                    onPlayPause: _root.togglePlayback()
                    onStop: SoundCore.stop()
                    onMoved: SoundCore.setPosition(SoundPlayer.PlayLibrary, duration * position)
                }
            }
        }
    }

    Item {
        id: _libraryDragProxy
        x: 0
        y: 0
        z: 100
        width: 220
        height: 30
        visible: false
        property bool isLibraryDrag: true
        property var songPaths: []
        property bool dragInitialized: false
        property int dragModifiers: Qt.NoModifier

        Drag.active: _root.libraryDragActive && songPaths.length > 0
        Drag.source: _libraryDragProxy
        Drag.keys: ["ego-library-song"]
        Drag.hotSpot.x: 12
        Drag.hotSpot.y: height / 2

        Rectangle {
            anchors.fill: parent
            radius: 4
            color: _treeView.palette.highlight
            opacity: 0.94
            border.color: _treeView.palette.highlightedText
            Label {
                anchors.fill: parent
                anchors.leftMargin: 12
                verticalAlignment: Text.AlignVCenter
                color: _treeView.palette.highlightedText
                elide: Text.ElideRight
                text: _libraryDragProxy.songPaths.length > 1 ? _libraryDragProxy.songPaths[0].split("/").pop() + " +" + (_libraryDragProxy.songPaths.length - 1) : (_libraryDragProxy.songPaths.length === 1 ? _libraryDragProxy.songPaths[0].split("/").pop() : "")
            }
        }
    }

    AppDialog {
        id: _folderNameDialog
        width: 300
        title: qsTr("Enter folder name")
        standardButtons: Dialog.Ok | Dialog.Cancel
        contentItem: TextField {
            id: _folderField
            text: "New folder"
        }
        onAccepted: UiCore.libraryManager.createFolder(_root.currentDirectory(), _folderField.text)
    }

    AppDialog {
        id: _renameDialog
        width: 300
        title: qsTr("Rename Library item")
        standardButtons: Dialog.Ok | Dialog.Cancel
        contentItem: TextField {
            id: _renameField
        }
        onAccepted: {
            var index = _selectionModel.currentIndex;
            if (index.valid) {
                var path = index.data(LibraryManager.RelativePathRole);
                UiCore.libraryManager.renameEntry(path, _renameField.text);
            }
        }
    }

    AppDialog {
        id: _fileNameDialog
        width: 300
        title: qsTr("Enter song filename")
        standardButtons: Dialog.Ok | Dialog.Cancel
        contentItem: TextField {
            id: _fileNameField
            text: pendingFileName
        }
        onAccepted: {
            pendingFileName = _fileNameField.text;
            preparePlaylistCopy();
        }
    }

    MessageDialog {
        id: _overwriteDialog
        title: qsTr("Overwrite?")
        text: qsTr("A song with this name already exists. Replace it?")
        buttons: MessageDialog.Yes | MessageDialog.No
        onAccepted: performPlaylistCopy(true)
    }

    MessageDialog {
        id: _deleteDialog
        title: qsTr("Delete Library items?")
        text: qsTr("Delete the selected files and folders? Folder contents will also be deleted.")
        buttons: MessageDialog.Yes | MessageDialog.No
        onAccepted: {
            var result = UiCore.libraryManager.deleteEntries(selectedTopLevelPaths());
            var errors = result.errors || [];
            if (errors.length > 0) {
                _transferErrorsDialog.title = qsTr("Some items could not be deleted");
                _transferErrorsDialog.text = errors.join("\n");
                _transferErrorsDialog.open();
            }
        }
    }

    MessageDialog {
        id: _transferErrorsDialog
        title: qsTr("Operation completed with errors")
        buttons: MessageDialog.Ok
    }
}
