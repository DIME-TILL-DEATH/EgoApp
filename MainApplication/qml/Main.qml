import QtCore
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs

import QtQml

ApplicationWindow {
    id: _mainWindow

    width: 800
    height: 400

    minimumWidth: 600
    maximumWidth: 2000
    minimumHeight: 400
    maximumHeight: 1000

    visible: true

    // Modal dialogs dim the application window with an almost opaque black overlay.
    Overlay.modal: Rectangle {
        color: "#E6000000"
    }
    Component.onCompleted: UiCore.initialize()
    title: "EgoGig" + " v." + Qt.application.version

    Settings{
        property alias width: _mainWindow.width
        property alias height: _mainWindow.height

        property alias workspacePath: _folderDialog.currentFolder
    }


    header: MainMenu{

    }

    GridLayout{
        id: _contentLayout
        anchors.fill: parent
        anchors.margins: 5
        function isWithin(item, ancestor) {
            while (item) { if (item === ancestor) return true; item = item.parent }
            return false
        }
        Keys.priority: Keys.BeforeItem
        Keys.onPressed: function(event) {
            var focused = _mainWindow.activeFocusItem
            var inPlaylist = isWithin(focused, _playlistEditor.navigationFocusItem)
            var inTree = isWithin(focused, _sdContentEditor.navigationFocusItem)
            if (!inPlaylist && !inTree) return
            if (inPlaylist) _navigationController.activatePlaylist()
            else _navigationController.activateAudioTree()
            if (_navigationController.handleKey(event.key)) event.accepted = true
        }
        columns: 5

        Label{
            text: qsTr("Workspace:")
            Layout.columnSpan: 2
            horizontalAlignment: Label.AlignHCenter
        }

        Button{
            Layout.columnSpan: 3
            Layout.fillWidth: true

            text: UiCore.workspacePath

            onClicked: _folderDialog.open()

            FolderDialog{
                id: _folderDialog

                // currentFolder: UiCore.workspacePath

                onAccepted: UiCore.setWorkspace(_folderDialog.selectedFolder)
            }
        }

        VolumeControl{
            Layout.preferredWidth: parent.width / 9 / 2
            Layout.fillHeight: true

            value: SoundCore.track1Volume
            muted: SoundCore.track1Muted
            leftEnabled: SoundCore.track1LEnabled
            rightEnabled: SoundCore.track1REnabled

            label: "T1"

            onSliderValueChanged: (newValue) => {
                                    SoundCore.track1Volume = newValue
                                }

            onTrackMuteChanged: {
                SoundCore.track1Muted = !SoundCore.track1Muted
            }

            onLeftMuteChanged: (newValue) => {
                                   SoundCore.track1LEnabled = newValue
                               }

            onRightMuteChanged: (newValue) => {
                                   SoundCore.track1REnabled = newValue
                               }
        }

        VolumeControl{
            Layout.preferredWidth: parent.width / 9 / 2
            Layout.fillHeight: true

            value: SoundCore.track2Volume
            muted: SoundCore.track2Muted
            leftEnabled: SoundCore.track2LEnabled
            rightEnabled: SoundCore.track2REnabled

            label: "T2"

            onSliderValueChanged: (newValue) => {
                                    SoundCore.track2Volume = newValue
                                }

            onTrackMuteChanged: {
                SoundCore.track2Muted = !SoundCore.track2Muted
            }

            onLeftMuteChanged: (newValue) => {
                                   SoundCore.track2LEnabled = newValue
                               }

            onRightMuteChanged: (newValue) => {
                                   SoundCore.track2REnabled = newValue
                               }
        }

        PlaylistEditor{
            id: _playlistEditor

            Layout.fillWidth: true
            Layout.fillHeight: true
        }

        SdContentEditor{
            id: _sdContentEditor
            Layout.fillWidth: true
            Layout.fillHeight: true
        }

        VolumeControl{
            Layout.preferredWidth: parent.width / 9 / 2
            Layout.fillHeight: true

            value: SoundCore.sdTrackVolume
            muted: SoundCore.sdTrackMuted
            leftEnabled: SoundCore.sdTrackLEnabled
            rightEnabled: SoundCore.sdTrackREnabled

            label: "WAV"

            onSliderValueChanged: (newValue) => {
                                    SoundCore.sdTrackVolume = newValue
                                }

            onTrackMuteChanged: {
                SoundCore.sdTrackMuted = !SoundCore.sdTrackMuted
            }

            onLeftMuteChanged: (newValue) => {
                                   SoundCore.sdTrackLEnabled = newValue
                               }

            onRightMuteChanged: (newValue) => {
                                   SoundCore.sdTrackREnabled = newValue
                               }
        }
    }

    EditorNavigationController {
        id: _navigationController
        playlistTarget: _playlistEditor
        audioTreeTarget: _sdContentEditor
    }
    Connections {
        target: _playlistEditor
        function onNavigationRequested() { _navigationController.activatePlaylist() }
    }
    Connections {
        target: _sdContentEditor
        function onNavigationRequested() { _navigationController.activateAudioTree() }
    }
    Popup{
        id: _wait

        width: parent.width
        height: parent.height

        modal: true

        background: Rectangle{
            opacity: 0.6

            color: palette.alternateBase
        }

        Column{
            anchors.fill: parent
            BusyIndicator{
                running: true

                anchors.horizontalCenter: parent.horizontalCenter

                width: parent.width /4
                height: width
            }

            Label{
                id: _textString
                width: parent.width

                property int filesLeft: 0

                font.bold: true

                horizontalAlignment: Label.AlignHCenter

                text: qsTr("Converting and uploading. Files left: ") + filesLeft
            }

            ProgressBar{
                id: _progressBar

                anchors.horizontalCenter: parent.horizontalCenter

                width: parent.width / 3
            }
        }

        anchors.centerIn: parent
        closePolicy: Popup.NoAutoClose

        Connections{
            target: UiCore.sdContentModel

            function onDecodingStarted(filesLeft){
                _textString.filesLeft = filesLeft;
                _progressBar.value = 0;
                _wait.open()
            }

            function onDecodingUpdated(processed, fileDuration){
                _progressBar.to = fileDuration;
                _progressBar.value += processed;
            }

            function onDecodingFinished(){
                _wait.close()
            }
        }
    }

    MessageDialog{
        id: _errorDialog

        title: qsTr("Error!")
    }

    CheckResultWindow{
        id: _checkResultWindow

        width: _mainWindow.width * 0.6
        height: _mainWindow.height * 0.5

        color: _mainWindow.color
    }

    Connections{
        target: UiCore

        function onErrorOccured(description){
            _errorDialog.informativeText = description
            _errorDialog.open();
        }
    }

    Connections{
        target: SoundCore

        function onErrorOccured(description){
            _errorDialog.informativeText = description
            _errorDialog.open();
        }
    }
}
