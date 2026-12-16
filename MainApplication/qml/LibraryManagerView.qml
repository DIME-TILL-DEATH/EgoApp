import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs

Item {
    id: _root

    property var navigationController: null
    property alias navigationFocusItem: _treeView
    property int anchorRow: -1
    property string pendingPlaylistPath: ""
    property int pendingFileNum: -1
    property string pendingFileName: ""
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
        return _selectionModel.selectedIndexes().length;
    }

    signal navigationRequested

    function focusNavigationList() {
        _treeView.forceActiveFocus(Qt.TabFocusReason);
    }

    function selectedSongPaths() {
        var result = [];
        var model = UiCore.libraryManager.contentModel;
        function collect(parentIndex) {
            var count = parentIndex ? model.rowCount(parentIndex) : model.rowCount();
            for (var row = 0; row < count; ++row) {
                var index = parentIndex ? model.index(row, 0, parentIndex) : model.index(row, 0);
                if (model.data(index, LibraryContentModel.IsDirectoryRole)) {
                    collect(index);
                } else if (_selectionModel.isSelected(index)) {
                    result.push(model.data(index, LibraryContentModel.RelativePathRole));
                }
            }
        }
        collect(null);
        return result;
    }

    function currentDirectory() {
        var index = _selectionModel.currentIndex;
        if (!index.valid)
            return "";
        var path = UiCore.libraryManager.contentModel.data(index, LibraryContentModel.RelativePathRole);
        if (UiCore.libraryManager.contentModel.data(index, LibraryContentModel.IsDirectoryRole))
            return path;
        var separator = path.lastIndexOf("/");
        return separator < 0 ? "" : path.substring(0, separator);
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

    function copyToPlaylist(playlistPath, insertionPosition) {
        var paths = selectedSongPaths();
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

    function copyFromPlaylist(playlistPath, fileNum) {
        if (!playlistPath || fileNum < 0)
            return;
        pendingPlaylistPath = playlistPath;
        pendingFileNum = fileNum;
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
        if (UiCore.libraryManager.songExists(currentDirectory(), name))
            _overwriteDialog.open();
        else
            performPlaylistCopy(false);
    }

    function performPlaylistCopy(replaceExisting) {
        if (!UiCore.libraryManager.copyPlaylistSongToLibrary(pendingPlaylistPath, pendingFileNum,
                                                               currentDirectory(), pendingFileName, replaceExisting))
            return;
        _treeView.forceActiveFocus();
    }

    function selectedTopLevelPaths() {
        var selected = [];
        var model = UiCore.libraryManager.contentModel;
        function collect(parentIndex) {
            var count = parentIndex ? model.rowCount(parentIndex) : model.rowCount();
            for (var row = 0; row < count; ++row) {
                var index = parentIndex ? model.index(row, 0, parentIndex) : model.index(row, 0);
                var path = model.data(index, LibraryContentModel.RelativePathRole);
                if (_selectionModel.isSelected(index))
                    selected.push(path);
                if (model.data(index, LibraryContentModel.IsDirectoryRole))
                    collect(index);
            }
        }
        collect(null);

        var result = [];
        for (var i = 0; i < selected.length; ++i) {
            var nested = false;
            for (var j = 0; j < selected.length; ++j) {
                if (i !== j && selected[i].indexOf(selected[j] + "/") === 0) {
                    nested = true;
                    break;
                }
            }
            if (!nested)
                result.push(selected[i]);
        }
        return result;
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 5

        TreeView {
            id: _treeView
            objectName: "libraryTreeView"
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            model: UiCore.workspaceSelectionRequired ? null : UiCore.libraryManager.contentModel
            selectionModel: ItemSelectionModel {
                id: _selectionModel
            }

            delegate: TreeViewDelegate {
                id: _delegate
                implicitHeight: 24
                text: name

                Rectangle {
                    anchors.fill: parent
                    color: "transparent"
                    border.width: visible ? 1 : 0
                    border.color: palette.highlightedText
                    visible: _treeView.activeFocus && _delegate.current
                    z: 2
                }

                MouseArea {
                    x: _delegate.depth * 20 + 24
                    width: Math.max(0, parent.width - x)
                    height: parent.height
                    acceptedButtons: Qt.LeftButton
                    onClicked: mouse => {
                        var index = _treeView.index(_delegate.row, _delegate.column);
                        if (!index.valid)
                            return;
                        var modifiers = mouse.modifiers;
                        if (modifiers & Qt.ShiftModifier) {
                            if (_root.anchorRow < 0)
                                _root.anchorRow = _delegate.row;
                            _selectionModel.clearSelection();
                            var first = Math.min(_root.anchorRow, _delegate.row);
                            var last = Math.max(_root.anchorRow, _delegate.row);
                            for (var row = first; row <= last; ++row) {
                                var rangeIndex = _treeView.index(row, 0);
                                if (rangeIndex.valid)
                                    _selectionModel.select(rangeIndex, ItemSelectionModel.Select | ItemSelectionModel.Rows);
                            }
                            _selectionModel.setCurrentIndex(index, ItemSelectionModel.NoUpdate);
                        } else if (modifiers & Qt.ControlModifier) {
                            _selectionModel.select(index, ItemSelectionModel.Toggle | ItemSelectionModel.Rows);
                            _selectionModel.setCurrentIndex(index, ItemSelectionModel.NoUpdate);
                            _root.anchorRow = _delegate.row;
                        } else {
                            _selectionModel.setCurrentIndex(index, ItemSelectionModel.ClearAndSelect);
                            _root.anchorRow = _delegate.row;
                        }
                        _treeView.forceActiveFocus();
                        _root.navigationRequested();
                    }
                }
            }

            onActiveFocusChanged: if (activeFocus)
                _root.navigationRequested()

            Keys.priority: Keys.BeforeItem
            Keys.onPressed: function(event) {
                if (event.key === Qt.Key_A && (event.modifiers & Qt.ControlModifier)) {
                    _selectionModel.clearSelection();
                    var model = UiCore.libraryManager.contentModel;
                    function selectAllEntries(parentIndex) {
                        var count = parentIndex ? model.rowCount(parentIndex) : model.rowCount();
                        for (var row = 0; row < count; ++row) {
                            var index = parentIndex ? model.index(row, 0, parentIndex) : model.index(row, 0);
                            _selectionModel.select(index, ItemSelectionModel.Select | ItemSelectionModel.Rows);
                            if (model.data(index, LibraryContentModel.IsDirectoryRole))
                                selectAllEntries(index);
                        }
                    }
                    selectAllEntries(null);
                    event.accepted = true;
                    return;
                }
                if (!_root.navigationController)
                    return;
                _root.navigationController.activateAudioTree();
                if (_root.navigationController.handleKey(event.key))
                    event.accepted = true;
            }

            ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

            Connections {
                target: UiCore.libraryManager.contentModel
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
                onClicked: _folderNameDialog.open()
            }
            Button {
                text: qsTr("RENAME")
                Layout.fillWidth: true
                enabled: selectedItemCount === 1
                onClicked: {
                    var index = _selectionModel.currentIndex;
                    if (index.valid) {
                        _renameField.text = UiCore.libraryManager.contentModel.data(index, LibraryContentModel.NameRole);
                        _renameDialog.open();
                    }
                }
            }
            Button {
                text: qsTr("DELETE")
                Layout.fillWidth: true
                enabled: selectedEntryCount > 0
                onClicked: _deleteDialog.open()
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.minimumHeight: 92
            Layout.preferredHeight: Math.max(92, parent.height / 9)
            spacing: 3

            VolumeControl {
                Layout.preferredWidth: 44
                Layout.fillHeight: true
                label: "T1"
                value: SoundCore.libraryTrack1Volume
                muted: SoundCore.libraryTrack1Muted
                leftEnabled: SoundCore.libraryTrack1LEnabled
                rightEnabled: SoundCore.libraryTrack1REnabled
                onSliderValueChanged: value => SoundCore.libraryTrack1Volume = value
                onTrackMuteChanged: SoundCore.libraryTrack1Muted = !SoundCore.libraryTrack1Muted
                onLeftMuteChanged: value => SoundCore.libraryTrack1LEnabled = value
                onRightMuteChanged: value => SoundCore.libraryTrack1REnabled = value
            }

            VolumeControl {
                Layout.preferredWidth: 44
                Layout.fillHeight: true
                label: "T2"
                value: SoundCore.libraryTrack2Volume
                muted: SoundCore.libraryTrack2Muted
                leftEnabled: SoundCore.libraryTrack2LEnabled
                rightEnabled: SoundCore.libraryTrack2REnabled
                onSliderValueChanged: value => SoundCore.libraryTrack2Volume = value
                onTrackMuteChanged: SoundCore.libraryTrack2Muted = !SoundCore.libraryTrack2Muted
                onLeftMuteChanged: value => SoundCore.libraryTrack2LEnabled = value
                onRightMuteChanged: value => SoundCore.libraryTrack2REnabled = value
            }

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

    Dialog {
        id: _folderNameDialog
        title: qsTr("Enter folder name")
        standardButtons: Dialog.Ok | Dialog.Cancel
        contentItem: TextField { id: _folderField; text: "New folder" }
        onAccepted: UiCore.libraryManager.createFolder(_root.currentDirectory(), _folderField.text)
    }

    Dialog {
        id: _renameDialog
        title: qsTr("Rename Library item")
        standardButtons: Dialog.Ok | Dialog.Cancel
        contentItem: TextField { id: _renameField }
        onAccepted: {
            var index = _selectionModel.currentIndex;
            if (index.valid) {
                var path = UiCore.libraryManager.contentModel.data(index, LibraryContentModel.RelativePathRole);
                UiCore.libraryManager.renameEntry(path, _renameField.text);
            }
        }
    }

    Dialog {
        id: _fileNameDialog
        title: qsTr("Enter song filename")
        standardButtons: Dialog.Ok | Dialog.Cancel
        contentItem: TextField { id: _fileNameField; text: pendingFileName }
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
