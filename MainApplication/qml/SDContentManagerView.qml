import QtCore

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs as QmlDialogs

Item {
    id: _root
    readonly property real minimumEditorWidth: Math.ceil(_wavVolumeControl.width + 2 * AppGlobals.defaultEdgeInset + _mediaContent.Layout.minimumWidth)
    property alias navigationFocusItem: _treeView
    property alias wavVolumeTarget: _wavVolumeControl
    property var navigationController: null
    signal navigationRequested
    property var expandedFolderPaths: []
    property bool applyingExpansionState: false

    function focusNavigationList() {
        _treeView.forceActiveFocus(Qt.TabFocusReason);
    }
    function moveSelection(delta) {
        if (_treeView.rows <= 0)
            return;
        var row = _itemSelectionModel.currentIndex.valid ? _treeView.rowAtIndex(_itemSelectionModel.currentIndex) : -1;
        var nextRow = row < 0 ? (delta < 0 ? _treeView.rows - 1 : 0) : Math.max(0, Math.min(_treeView.rows - 1, row + delta));
        var nextIndex = _treeView.index(nextRow, 0);
        if (!nextIndex.valid)
            return;
        _itemSelectionModel.setCurrentIndex(nextIndex, ItemSelectionModel.ClearAndSelect);
        _treeView.forceActiveFocus();
    }
    function togglePlayback() {
        if (_itemSelectionModel.currentIndex.valid)
            SoundCore.PlayPause(SoundPlayer.PlaySd, _itemSelectionModel.currentIndex);
    }

    function folderPathAtRow(row) {
        var index = _treeView.index(row, 0);
        if (!index.valid || !index.data(SdContentModel.IsDirectoryRole))
            return "";
        return UiCore.sdContentModel.pathForIndex(index);
    }

    function recordExpandedFolder(row) {
        if (applyingExpansionState || UiCore.sdContentModel.filterString.length > 0)
            return;
        var path = folderPathAtRow(row);
        if (!path || expandedFolderPaths.indexOf(path) >= 0)
            return;
        var paths = expandedFolderPaths.slice();
        paths.push(path);
        expandedFolderPaths = paths;
    }

    function recordCollapsedFolder(row) {
        if (applyingExpansionState || UiCore.sdContentModel.filterString.length > 0)
            return;
        var path = folderPathAtRow(row);
        if (!path)
            return;
        var paths = expandedFolderPaths.slice();
        var position = paths.indexOf(path);
        if (position < 0)
            return;
        paths.splice(position, 1);
        expandedFolderPaths = paths;
    }

    function expandAllFolders() {
        applyingExpansionState = true;
        _treeView.expandRecursively(0);
        var paths = [];
        if (UiCore.sdContentModel.filterString.length === 0) {
            for (var row = 0; row < _treeView.rows; ++row) {
                var path = folderPathAtRow(row);
                if (path)
                    paths.push(path);
            }
        }
        applyingExpansionState = false;
        if (UiCore.sdContentModel.filterString.length === 0)
            expandedFolderPaths = paths;
    }

    function collapseAllFolders() {
        applyingExpansionState = true;
        _treeView.collapseRecursively(0);
        applyingExpansionState = false;
        if (UiCore.sdContentModel.filterString.length === 0)
            expandedFolderPaths = [];
    }

    function expandFilteredTree() {
        if (UiCore.sdContentModel.filterString.length > 0 && _treeView.rows > 0)
            _treeView.expandRecursively(0);
    }

    function restoreExpandedFolders() {
        applyingExpansionState = true;
        _treeView.collapseRecursively(0);
        var paths = expandedFolderPaths.slice();
        paths.sort(function (left, right) {
            return left.split("/").length - right.split("/").length;
        });
        for (var i = 0; i < paths.length; ++i) {
            var targetPath = paths[i];
            for (var row = 0; row < _treeView.rows; ++row) {
                if (folderPathAtRow(row) === targetPath) {
                    _treeView.expand(row);
                    break;
                }
            }
        }
        var restored = [];
        for (var i = 0; i < paths.length; ++i) {
            var found = false;
            for (var row = 0; row < _treeView.rows; ++row) {
                if (folderPathAtRow(row) === paths[i]) {
                    found = true;
                    break;
                }
            }
            if (found)
                restored.push(paths[i]);
        }
        expandedFolderPaths = restored;
        applyingExpansionState = false;
    }
    VolumeControl {
        id: _wavVolumeControl
        anchors.right: parent.right
        anchors.rightMargin: AppGlobals.defaultEdgeInset
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        width: 48
        label: "WAV"
        value: SoundCore.sdTrackVolume
        muted: SoundCore.sdTrackMuted
        leftEnabled: SoundCore.sdTrackLEnabled
        rightEnabled: SoundCore.sdTrackREnabled
        onSliderValueChanged: value => SoundCore.sdTrackVolume = value
        onTrackMuteChanged: SoundCore.sdTrackMuted = !SoundCore.sdTrackMuted
        onLeftMuteChanged: value => SoundCore.sdTrackLEnabled = value
        onRightMuteChanged: value => SoundCore.sdTrackREnabled = value
    }

    ColumnLayout {
        id: _mediaContent
        clip: true
        anchors.left: parent.left
        anchors.right: _wavVolumeControl.left
        anchors.rightMargin: AppGlobals.defaultEdgeInset
        anchors.top: parent.top
        anchors.bottom: parent.bottom

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: false
            Layout.preferredHeight: 30

            spacing: 5

            TextField {
                Layout.fillWidth: true
                Layout.minimumWidth: 70
                Layout.leftMargin: AppGlobals.defaultEdgeInset
                placeholderText: qsTr("Filter")

                onTextEdited: {
                    UiCore.sdContentModel.filterString = text;
                }
            }

            Button {
                text: qsTr("Expand all")

                Layout.minimumWidth: Math.max(implicitWidth, 120)
                Layout.preferredWidth: Layout.minimumWidth

                onClicked: _root.expandAllFolders()
            }

            Button {
                text: qsTr("Collapse all")

                Layout.minimumWidth: Math.max(implicitWidth, 120)
                Layout.preferredWidth: Layout.minimumWidth

                onClicked: _root.collapseAllFolders()
            }
        }

        Item {
            id: _treeViewDropContainer

            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.verticalStretchFactor: 3

            DropArea {
                id: _backgroundDropArea
                anchors.fill: _treeView

                onDropped: drop => UiCore.sdContentModel.addContentToSongs(drop.urls)

                Label {
                    visible: _backgroundDropArea.containsDrag
                    x: _backgroundDropArea.drag.x + 14
                    y: _backgroundDropArea.drag.y + 14
                    z: 10
                    text: qsTr("＋ Add to SONGS")
                    color: palette.highlightedText
                    padding: 8
                    background: Rectangle {
                        radius: 6
                        color: palette.highlight
                    }
                }
            }

            TreeView {
                id: _treeView
                anchors.fill: parent
                anchors.rightMargin: _verticalScrollBar.width + AppGlobals.defaultEdgeInset
                z: 1

                clip: true
                // All visible rows have a known height; avoid estimating the scroll range.
                contentHeight: rows * AppGlobals.managerTreeRowHeight + Math.max(0, rows - 1) * rowSpacing
                rowHeightProvider: function (row) {
                    return AppGlobals.managerTreeRowHeight;
                }
                boundsBehavior: Flickable.StopAtBounds
                rootIndex: UiCore.sdContentModel.rootIndex

                model: UiCore.workspaceSelectionRequired || !UiCore.sdContentModel.rootIndex.valid ? null : UiCore.sdContentModel.sdProxyModel

                onModelChanged: {
                    if (model && rootIndex.valid)
                        expandToIndex(rootIndex);
                }

                onExpanded: row => _root.recordExpandedFolder(row)
                onCollapsed: row => _root.recordCollapsedFolder(row)

                selectionModel: ItemSelectionModel {
                    id: _itemSelectionModel

                    onCurrentChanged: {
                        UiCore.sdContentModel.currentSelectionChanged(currentIndex);
                    }
                }
                onActiveFocusChanged: if (activeFocus)
                    _root.navigationRequested()
                Keys.priority: Keys.BeforeItem
                Keys.onPressed: function (event) {
                    if (!_root.navigationController)
                        return;
                    _root.navigationController.activateAudioTree();
                    if (_root.navigationController.handleKey(event.key))
                        event.accepted = true;
                }

                onWidthChanged: forceLayout()

                ScrollBar.vertical: ManagerTreeScrollBar {
                    id: _verticalScrollBar
                    parent: _treeViewDropContainer
                    treeView: _treeView
                }

                columnWidthProvider: function (column) {
                    switch (column) {
                    case 0:
                        return Math.max(240, width - 360);
                    case 1:
                        return 80;
                    case 2:
                        return 100;
                    case 3:
                        return 180;
                    default:
                        return 0;
                    }
                }

                delegate: ManagerTreeViewDelegate {
                    id: _delegate
                    treeActiveFocus: _treeView.activeFocus

                    TapHandler {
                        onTapped: {
                            _treeView.forceActiveFocus();
                            _root.navigationRequested();
                        }
                    }
                    DropArea {
                        id: _dropArea
                        anchors.fill: parent

                        onDropped: drop => {
                            var currentIndex = _treeView.index(_delegate.row, _delegate.column);
                            UiCore.sdContentModel.addContent(currentIndex, drop.urls);
                        }
                    }

                    MouseArea {
                        anchors.fill: parent

                        acceptedButtons: Qt.RightButton

                        onClicked: mouse => {
                            if (mouse.button === Qt.RightButton) {
                                _contextMenu.x = mouse.x;
                                _contextMenu.y = mouse.y;
                                // _contextMenu.open()
                            }
                        }
                    }

                    Rectangle {
                        visible: _dropArea.containsDrag

                        anchors.fill: parent

                        color: palette.highlight
                    }
                }

                Connections {
                    target: UiCore.sdContentModel

                    function onRootIndexChanged() {
                        _root.expandedFolderPaths = [];
                        if (!_treeView.model || !UiCore.sdContentModel.rootIndex.valid)
                            return;
                        _treeView.expandToIndex(UiCore.sdContentModel.rootIndex);
                        if (UiCore.sdContentModel.filterString.length > 0)
                            _root.expandFilteredTree();
                    }

                    function onFilterStringChanged() {
                        if (UiCore.sdContentModel.filterString.length > 0)
                            Qt.callLater(_root.expandFilteredTree);
                        else
                            _root.restoreExpandedFolders();
                    }

                    function onFilterResultsChanged() {
                        Qt.callLater(_root.expandFilteredTree);
                    }
                }

                Menu {
                    id: _contextMenu

                    MenuItem {
                        text: qsTr("Set track 1 link")

                        onTriggered: {}
                    }

                    MenuItem {
                        text: qsTr("Set track 2 link")
                    }
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: false
            Layout.preferredHeight: 36

            Button {
                text: qsTr("ADD FOLDER")
                Layout.leftMargin: AppGlobals.defaultEdgeInset

                Layout.fillWidth: true
                Layout.minimumWidth: implicitWidth

                onClicked: _folderNameDialog.open()
            }

            Button {
                text: qsTr("ADD WAV")

                Layout.fillWidth: true
                Layout.minimumWidth: implicitWidth

                onClicked: _wavFileDialog.open()
            }

            Button {
                text: qsTr("ADD MIDI")

                Layout.fillWidth: true
                Layout.minimumWidth: implicitWidth

                onClicked: _midiFileDialog.open()
            }

            Button {
                text: qsTr("DELETE")

                Layout.fillWidth: true
                Layout.minimumWidth: implicitWidth

                enabled: _itemSelectionModel.currentIndex.valid

                onClicked: _removeConfirmationDialog.open()
            }
        }

        PlayerPanel {
            label: qsTr("WAV player")
            trackLabel: SoundCore.wavPlaying

            Layout.fillWidth: true
            Layout.minimumHeight: 80
            Layout.preferredHeight: 80
            Layout.maximumHeight: 80
            Layout.leftMargin: AppGlobals.defaultEdgeInset

            value: SoundCore.sdTrackPosition
            duration: SoundCore.sdTrackDuration
            playbackActive: SoundCore.sdPlaybackActive

            onPlayPause: {
                SoundCore.PlayPause(SoundPlayer.PlaySd, _itemSelectionModel.currentIndex);
            }

            onStop: {
                SoundCore.stop();
            }

            onMoved: {
                SoundCore.setPosition(SoundPlayer.PlaySd, duration * position);
            }
        }
    }

    AppDialog {
        id: _folderNameDialog

        title: qsTr("Enter folder name")

        width: 300
        height: 100

        contentItem: TextField {
            id: _folderTextField

            validator: RegularExpressionValidator {
                id: _onlyFileNamesValidator

                regularExpression: /^[a-zA-Z0-9][a-zA-Z0-9_\-\.\s\(\)]*$/
            }

            text: "default"
        }

        standardButtons: Dialog.Ok | Dialog.Cancel

        onAccepted: {
            UiCore.sdContentModel.addFolder(_itemSelectionModel.currentIndex, _folderTextField.text);
        }
    }

    QmlDialogs.FileDialog {
        id: _wavFileDialog

        fileMode: QmlDialogs.FileDialog.OpenFiles

        nameFilters: ["WAV(*.wav)", "MP3(*.mp3)"]

        onAccepted: {
            UiCore.sdContentModel.addContent(_itemSelectionModel.currentIndex, _wavFileDialog.selectedFiles);
        }

        Settings {
            property alias path: _wavFileDialog.currentFolder
        }
    }

    QmlDialogs.FileDialog {
        id: _midiFileDialog

        fileMode: QmlDialogs.FileDialog.OpenFiles

        nameFilters: ["Midi files (*.mid)"]

        onAccepted: {
            UiCore.sdContentModel.addContent(_itemSelectionModel.currentIndex, _midiFileDialog.selectedFiles);
        }

        Settings {
            property alias path: _midiFileDialog.currentFolder
        }
    }

    QmlDialogs.MessageDialog {
        id: _displayCompatibilityWarningDialog

        title: qsTr("Some names may not display correctly")
        buttons: QmlDialogs.MessageDialog.Ok
    }

    Connections {
        target: UiCore.sdContentModel

        function onDisplayCompatibilityWarnings(filePaths) {
            _displayCompatibilityWarningDialog.text = qsTr("These files were copied successfully, but the device may not display some names correctly:\n%1\n\nNames containing Cyrillic may not display correctly on the current firmware. Support is planned for a future firmware release. Other unsupported characters may also display incorrectly.").arg("\n" + filePaths.join("\n"));
            _displayCompatibilityWarningDialog.open();
        }
    }

    QmlDialogs.MessageDialog {
        id: _removeConfirmationDialog

        title: qsTr("Remove item?")

        text: qsTr("Delete object: %1?").arg(_itemSelectionModel.currentIndex.data(SdContentModel.NameRole))

        buttons: QmlDialogs.MessageDialog.Ok | QmlDialogs.MessageDialog.Cancel

        onAccepted: {
            UiCore.sdContentModel.deleteObject(_itemSelectionModel.currentIndex);
        }
    }
}
