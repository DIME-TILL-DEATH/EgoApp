import QtCore

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs as QmlDialogs

Item {
    id: _root
    property alias navigationFocusItem: _treeView
    property var navigationController: null
    signal navigationRequested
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
    VolumeControl {
        anchors.right: parent.right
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
        anchors.fill: parent
        anchors.rightMargin: 48

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: false
            Layout.preferredHeight: 30

            spacing: 5

            Label {
                text: qsTr("Filter:")
                Layout.leftMargin: AppGlobals.editorEdgeInset

                Layout.preferredHeight: parent.height

                verticalAlignment: Label.AlignVCenter
            }

            TextField {
                Layout.fillWidth: true
                Layout.minimumWidth: 70

                onTextEdited: {
                    UiCore.sdContentModel.filterString = text;
                }
            }

            Button {
                text: qsTr("Expand all")

                Layout.minimumWidth: 120
                Layout.preferredWidth: 120

                onClicked: {
                    _treeView.expandRecursively(0);
                }
            }

            Button {
                text: qsTr("Collapse all")

                Layout.minimumWidth: 120
                Layout.preferredWidth: 120

                onClicked: {
                    _treeView.collapseRecursively(0);
                }
            }
        }

        TreeView {
            id: _treeView

            DropArea {
                id: _backgroundDropArea
                anchors.fill: parent
                z: -1
                onDropped: drop => UiCore.sdContentModel.addContent({}, drop.urls)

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
            Layout.preferredWidth: parent.width
            Layout.fillHeight: true
            Layout.verticalStretchFactor: 3

            clip: true
            boundsBehavior: Flickable.StopAtBounds
            rootIndex: UiCore.sdContentModel.rootIndex

            model: UiCore.workspaceSelectionRequired ? null : UiCore.sdContentModel.sdProxyModel

            onModelChanged: {
                if (model && rootIndex.valid)
                    expandToIndex(rootIndex);
            }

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

            columnWidthProvider: function(column) {
                switch (column) {
                case 0: return Math.max(240, width - 360);
                case 1: return 80;
                case 2: return 100;
                case 3: return 180;
                default: return 0;
                }
            }

            delegate: ManagerTreeViewDelegate {
                id: _delegate
                text: {
                    switch (_delegate.column) {
                    case 0: return fileNameText;
                    case 1: return fileSizeText;
                    case 2: return fileTypeText;
                    case 3: return fileModifiedText;
                    default: return "";
                    }
                }
                directory: fileIsDirectory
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
                    if (_treeView.model && UiCore.sdContentModel.rootIndex.valid)
                        _treeView.expandToIndex(UiCore.sdContentModel.rootIndex);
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

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: false
            Layout.preferredHeight: 36

            Button {
                text: qsTr("ADD FOLDER")
                Layout.leftMargin: AppGlobals.editorEdgeInset

                Layout.fillWidth: true

                onClicked: _folderNameDialog.open()
            }

            Button {
                text: qsTr("ADD WAV")

                Layout.fillWidth: true

                onClicked: _wavFileDialog.open()
            }

            Button {
                text: qsTr("ADD MIDI")

                Layout.fillWidth: true

                onClicked: _midiFileDialog.open()
            }

            Button {
                text: qsTr("DELETE")

                Layout.fillWidth: true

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
            Layout.leftMargin: AppGlobals.editorEdgeInset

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

    Dialog {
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

        title: qsTr("Names may not display correctly")
        buttons: QmlDialogs.MessageDialog.Ok
    }

    Connections {
        target: UiCore.sdContentModel

        function onDisplayCompatibilityWarnings(filePaths) {
            _displayCompatibilityWarningDialog.text = qsTr("These files were copied, but the device may not display their names correctly:\n%1\n\nNames containing Cyrillic will display only on firmware newer than 1.05.xx (planned, not yet available). Other unsupported characters may also display incorrectly.").arg(filePaths.join("\n"));
            _displayCompatibilityWarningDialog.open();
        }
    }

    QmlDialogs.MessageDialog {
        id: _removeConfirmationDialog

        title: qsTr("Remove item?")

        text: qsTr("Delete object: %1?").arg(UiCore.sdContentModel.fileNameAt(_itemSelectionModel.currentIndex))

        buttons: QmlDialogs.MessageDialog.Ok | QmlDialogs.MessageDialog.Cancel

        onAccepted: {
            UiCore.sdContentModel.deleteObject(_itemSelectionModel.currentIndex);
        }
    }
}
