import QtCore
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs

import QtQml

ApplicationWindow {
    id: _mainWindow

    property bool startupReady: false

    width: 800
    height: 400

    minimumWidth: 600
    maximumWidth: 2000
    minimumHeight: 400
    maximumHeight: 1000

    visible: false

    // Modal dialogs dim the application window with an almost opaque black overlay.
    Overlay.modal: Rectangle {
        color: "#E6000000"
    }
    Component.onCompleted: {
        UiCore.initialize();
        firstInstallation = UiCore.workspacePath.length === 0;
        _mainWindow.show();
        showStartupNotices();
        startupReady = true;
    }
    title: "EgoGig" + " v." + Qt.application.version

    Settings {
        property alias width: _mainWindow.width
        property alias height: _mainWindow.height

        property alias workspacePath: _workspaceDiscoveryDialog.folderDialogCurrentFolder
    }

    Settings {
        id: _onboardingSettings
        category: "Onboarding"
        property bool tourCompleted: false
        property bool dontShowTourAutomatically: true
        property string lastAcknowledgedVersion: ""
    }

    property bool startupNoticesScheduled: false
    property bool firstInstallation: true

    function showPendingChangelog() {
        if (UiCore.workspaceSelectionRequired)
            return;
        const changelogEligible = OnboardingPolicy.isChangelogEligible(Qt.application.version, _onboardingSettings.lastAcknowledgedVersion, firstInstallation);
        if (OnboardingPolicy.shouldDeferChangelog(_applicationTour.active || !_onboardingSettings.tourCompleted, changelogEligible))
            return;
        if (changelogEligible)
            _changelogDialog.open();
    }

    function showStartupNotices() {
        if (startupNoticesScheduled || !_mainWindow.visible)
            return;
        startupNoticesScheduled = true;
        if (OnboardingPolicy.shouldAutoShowTour(_onboardingSettings.tourCompleted, _onboardingSettings.dontShowTourAutomatically)) {
            _applicationTour.startTour();
            return;
        }
        if (firstInstallation && _onboardingSettings.lastAcknowledgedVersion.length === 0)
            _onboardingSettings.lastAcknowledgedVersion = Qt.application.version;
        showPendingChangelog();
    }

    WorkspaceDiscoveryDialog {
        id: _workspaceDiscoveryDialog

        startupReady: _mainWindow.startupReady && !_applicationTour.active

        onChooseFoundWorkspace: rootPath => UiCore.selectDiscoveredWorkspace(rootPath)
    }

    MainMenu {
        window: _mainWindow
        onFindEgoGigSdCardRequested: _workspaceDiscoveryDialog.openForDiscovery()
        onMidiSettingsRequested: {
            _midiSettingsWindow.show();
            _midiSettingsWindow.raise();
            _midiSettingsWindow.requestActivate();
        }
        onStartTourRequested: _applicationTour.startTour()
    }

    MidiSettingsWindow {
        id: _midiSettingsWindow
    }

    GridLayout {
        id: _contentLayout
        anchors.fill: parent
        anchors.margins: 5
        columns: 5

        Label {
            text: qsTr("Workspace:")
            Layout.columnSpan: 2
            horizontalAlignment: Label.AlignHCenter
        }

        Button {
            id: _workspaceButton
            objectName: "workspaceSelectorButton"
            Layout.columnSpan: 3
            Layout.fillWidth: true

            text: UiCore.workspaceSelectionRequired ? qsTr("Select workspace...") : UiCore.workspacePath
            onClicked: {
                if (UiCore.workspaceAccessRequiresAuthorization)
                    UiCore.requestWorkspaceSelection();
                else
                    _folderDialog.open();
            }

            FolderDialog {
                id: _folderDialog
                currentFolder: _workspaceDiscoveryDialog.folderDialogCurrentFolder
                onAccepted: UiCore.setWorkspace(_folderDialog.selectedFolder)
            }
        }

        VolumeControl {
            id: _track1VolumeControl
            objectName: "track1VolumeControl"
            Layout.preferredWidth: parent.width / 9 / 2
            Layout.fillHeight: true

            value: SoundCore.track1Volume
            muted: SoundCore.track1Muted
            leftEnabled: SoundCore.track1LEnabled
            rightEnabled: SoundCore.track1REnabled

            label: "T1"

            onSliderValueChanged: newValue => {
                SoundCore.track1Volume = newValue;
            }

            onTrackMuteChanged: {
                SoundCore.track1Muted = !SoundCore.track1Muted;
            }

            onLeftMuteChanged: newValue => {
                SoundCore.track1LEnabled = newValue;
            }

            onRightMuteChanged: newValue => {
                SoundCore.track1REnabled = newValue;
            }
        }

        VolumeControl {
            id: _track2VolumeControl
            objectName: "track2VolumeControl"
            Layout.preferredWidth: parent.width / 9 / 2
            Layout.fillHeight: true

            value: SoundCore.track2Volume
            muted: SoundCore.track2Muted
            leftEnabled: SoundCore.track2LEnabled
            rightEnabled: SoundCore.track2REnabled

            label: "T2"

            onSliderValueChanged: newValue => {
                SoundCore.track2Volume = newValue;
            }

            onTrackMuteChanged: {
                SoundCore.track2Muted = !SoundCore.track2Muted;
            }

            onLeftMuteChanged: newValue => {
                SoundCore.track2LEnabled = newValue;
            }

            onRightMuteChanged: newValue => {
                SoundCore.track2REnabled = newValue;
            }
        }

        PlaylistEditor {
            id: _playlistEditor
            enabled: !UiCore.workspaceSelectionRequired

            Layout.fillWidth: true
            Layout.fillHeight: true
        }

        SdContentEditor {
            id: _sdContentEditor
            enabled: !UiCore.workspaceSelectionRequired
            Layout.fillWidth: true
            Layout.fillHeight: true
        }

        VolumeControl {
            id: _sdTrackVolumeControl
            objectName: "sdTrackVolumeControl"
            Layout.preferredWidth: parent.width / 9 / 2
            Layout.fillHeight: true

            value: SoundCore.sdTrackVolume
            muted: SoundCore.sdTrackMuted
            leftEnabled: SoundCore.sdTrackLEnabled
            rightEnabled: SoundCore.sdTrackREnabled

            label: "WAV"

            onSliderValueChanged: newValue => {
                SoundCore.sdTrackVolume = newValue;
            }

            onTrackMuteChanged: {
                SoundCore.sdTrackMuted = !SoundCore.sdTrackMuted;
            }

            onLeftMuteChanged: newValue => {
                SoundCore.sdTrackLEnabled = newValue;
            }

            onRightMuteChanged: newValue => {
                SoundCore.sdTrackREnabled = newValue;
            }
        }
    }

    OnboardingContent {
        id: _onboardingContent
        languageCode: UiCore.appLanguageCode
    }

    ApplicationTour {
        id: _applicationTour
        anchors.fill: parent
        settings: _onboardingSettings
        content: _onboardingContent
        workspaceTarget: _workspaceButton
        playlistTarget: _playlistEditor
        sdContentTarget: _sdContentEditor
        playbackTarget: _track1VolumeControl
        playbackTargets: [_track1VolumeControl, _track2VolumeControl, _sdTrackVolumeControl]
        onTourCompleted: {
            _onboardingSettings.tourCompleted = OnboardingPolicy.completionAfterSession(_onboardingSettings.tourCompleted, true);
            if (firstInstallation && _onboardingSettings.lastAcknowledgedVersion.length === 0)
                _onboardingSettings.lastAcknowledgedVersion = Qt.application.version;
            showPendingChangelog();
        }
        onTourDismissed: {
            _onboardingSettings.tourCompleted = OnboardingPolicy.completionAfterSession(_onboardingSettings.tourCompleted, false);
        }
    }

    Dialog {
        id: _changelogDialog
        objectName: "changelogDialog"
        title: qsTr("What’s new in EgoGig %1").arg(Qt.application.version)
        modal: true
        anchors.centerIn: Overlay.overlay
        width: Math.min(_mainWindow.width - 40, 560)
        padding: 18
        standardButtons: Dialog.Ok
        background: Rectangle {
            radius: 12
            color: _mainWindow.palette.window
            border.color: _mainWindow.palette.highlight
            border.width: 2
        }
        contentItem: ScrollView {
            clip: true
            implicitWidth: 500
            implicitHeight: Math.min(changelogText.implicitHeight + 20, 360)
            Text {
                id: changelogText
                width: parent.width
                textFormat: Text.RichText
                wrapMode: Text.WordWrap
                color: _mainWindow.palette.windowText
                text: _onboardingContent.changelogHtml
            }
        }
        onAccepted: _onboardingSettings.lastAcknowledgedVersion = Qt.application.version
    }

    EditorNavigationController {
        id: _navigationController
        playlistTarget: _playlistEditor
        audioTreeTarget: _sdContentEditor
    }
    Binding {
        target: _playlistEditor
        property: "navigationController"
        value: _navigationController
    }
    Binding {
        target: _sdContentEditor
        property: "navigationController"
        value: _navigationController
    }
    Connections {
        target: _playlistEditor
        function onNavigationRequested() {
            _navigationController.activatePlaylist();
        }
    }
    Connections {
        target: _sdContentEditor
        function onNavigationRequested() {
            _navigationController.activateAudioTree();
        }
    }
    Popup {
        id: _wait

        width: parent.width
        height: parent.height

        modal: true

        background: Rectangle {
            opacity: 0.6

            color: palette.alternateBase
        }

        Column {
            anchors.fill: parent
            BusyIndicator {
                running: true

                anchors.horizontalCenter: parent.horizontalCenter

                width: parent.width / 4
                height: width
            }

            Label {
                id: _textString
                width: parent.width

                property int filesLeft: 0
                property bool writing: false

                font.bold: true
                horizontalAlignment: Label.AlignHCenter
                text: qsTr("Converting and uploading. Files left: %1").arg(filesLeft)
            }

            Label {
                width: parent.width
                horizontalAlignment: Label.AlignHCenter
                text: _textString.writing ? qsTr("Saving file") : qsTr("Converting audio")
            }

            ProgressBar {
                id: _decodingProgressBar
                anchors.horizontalCenter: parent.horizontalCenter
                width: parent.width / 3
            }
        }

        anchors.centerIn: parent
        closePolicy: Popup.NoAutoClose

        Connections {
            target: UiCore.sdContentModel

            function onDecodingStarted(filesLeft) {
                _textString.filesLeft = filesLeft;
                _textString.writing = false;
                _decodingProgressBar.value = 0;
                _wait.open();
            }

            function onDecodingUpdated(processed, fileDuration) {
                _decodingProgressBar.to = fileDuration;
                _decodingProgressBar.value = Math.min(_decodingProgressBar.to, _decodingProgressBar.value + processed);
            }

            function onWritingStarted() {
                _decodingProgressBar.value = _decodingProgressBar.to;
                _textString.writing = true;
            }

            function onDecodingFinished() {
                _wait.close();
            }
        }
    }

    MessageDialog {
        id: _errorDialog

        title: qsTr("Error!")
    }

    CheckResultWindow {
        id: _checkResultWindow

        width: _mainWindow.width * 0.6
        height: _mainWindow.height * 0.5

        color: _mainWindow.color
    }

    Connections {
        target: UiCore

        function onWorkspaceChanged() {
            if (!UiCore.workspaceSelectionRequired) {
                _mainWindow.show();
                Qt.callLater(showPendingChangelog);
            }
        }

        function onErrorOccurred(description) {
            _errorDialog.informativeText = description;
            _errorDialog.open();
        }
    }

    Connections {
        target: SoundCore

        function onErrorOccurred(description) {
            _errorDialog.informativeText = description;
            _errorDialog.open();
        }
    }
}
