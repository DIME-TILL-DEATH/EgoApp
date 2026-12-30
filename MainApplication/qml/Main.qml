import QtCore
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs
import QtQuick.Window

import QtQml

ApplicationWindow {
    id: _mainWindow

    property bool startupReady: false
    property var pendingDiagnostics: []
    property bool pendingManualTour: false
    property bool pendingManualChangelog: false
    readonly property bool diagnosticVisible: _errorDialog.visible || _checkResultWindow.visible
    readonly property bool deferDiagnostics: OnboardingPolicy.shouldDeferDiagnostics(startupReady, _applicationTour.active, _changelogDialog.visible, diagnosticVisible)

    onDeferDiagnosticsChanged: {
        if (!deferDiagnostics)
            Qt.callLater(presentNextNotice);
    }

    function enqueueDiagnostic(kind, payload, title = "") {
        pendingDiagnostics.push({
            kind: kind,
            payload: payload,
            title: title
        });
        Qt.callLater(presentNextNotice);
    }

    function presentNextNotice() {
        if (deferDiagnostics)
            return;
        if (pendingManualTour) {
            pendingManualTour = false;
            _applicationTour.startTour();
            return;
        }
        if (pendingManualChangelog) {
            pendingManualChangelog = false;
            _changelogDialog.open();
            return;
        }
        if (pendingDiagnostics.length === 0)
            return;
        const diagnostic = pendingDiagnostics.shift();
        if (diagnostic.kind === "playlist") {
            _checkResultWindow.textResult = diagnostic.payload;
            _checkResultWindow.show();
            _checkResultWindow.raise();
            _checkResultWindow.requestActivate();
        } else {
            _errorDialog.customTitle = diagnostic.title;
            _errorDialog.text = diagnostic.title === "" ? "" : diagnostic.payload;
            _errorDialog.informativeText = diagnostic.title === "" ? diagnostic.payload : "";
            _errorDialog.open();
        }
    }

    width: Math.max(minimumWidth, Math.round(Screen.desktopAvailableWidth * 0.75))
    height: Math.max(minimumHeight, Math.round(Screen.desktopAvailableHeight * 0.75))

    minimumWidth: Math.max(960, Math.ceil(_contentLayout.Layout.minimumWidth + 2 * _contentLayout.anchors.margins))
    minimumHeight: 400

    onMinimumWidthChanged: {
        if (visible && visibility === Window.Windowed && width < minimumWidth)
            width = minimumWidth;
    }

    visible: false

    Component.onCompleted: {
        UiCore.initialize();
        if (width < minimumWidth)
            width = minimumWidth;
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

    function showPendingChangelog() {
        const changelogEligible = OnboardingPolicy.isChangelogEligible(Qt.application.version, _onboardingSettings.lastAcknowledgedVersion);
        if (OnboardingPolicy.shouldDeferChangelog(_applicationTour.active, changelogEligible))
            return;
        if (changelogEligible && !_changelogDialog.visible) {
            if (diagnosticVisible)
                pendingManualChangelog = true;
            else
                _changelogDialog.open();
        }
    }

    function showStartupNotices() {
        if (startupNoticesScheduled || !_mainWindow.visible)
            return;
        startupNoticesScheduled = true;
        if (OnboardingPolicy.shouldAutoShowTour(_onboardingSettings.tourCompleted, _onboardingSettings.dontShowTourAutomatically)) {
            _applicationTour.startTour();
            return;
        }
        showPendingChangelog();
    }

    WorkspaceDiscoveryDialog {
        id: _workspaceDiscoveryDialog

        startupReady: _mainWindow.startupReady && !_applicationTour.active && !_changelogDialog.visible

        onChooseFoundWorkspace: rootPath => UiCore.selectDiscoveredWorkspace(rootPath)
    }

    // Workspace discovery is a separate application-modal window, not a Popup.
    Rectangle {
        anchors.fill: parent
        z: 100
        visible: _workspaceDiscoveryDialog.visible && _workspaceDiscoveryDialog.modal
        enabled: false
        color: AppGlobals.modalScrimColor(_mainWindow.palette.window)
    }

    menuBar: Qt.platform.os === "osx" ? null : _mainMenuLoader.item

    Loader {
        id: _mainMenuLoader
        sourceComponent: Qt.platform.os === "osx" ? macOSMainMenuComponent : quickMainMenuComponent
    }

    Component {
        id: quickMainMenuComponent
        MainMenu {}
    }

    Component {
        id: macOSMainMenuComponent
        MacOSMainMenu {
            window: _mainWindow
        }
    }

    Connections {
        target: _mainMenuLoader.item

        function onFindEgoGigSdCardRequested() {
            _workspaceDiscoveryDialog.openForDiscovery();
        }

        function onMidiSettingsRequested() {
            _midiSettingsWindow.show();
            _midiSettingsWindow.raise();
            _midiSettingsWindow.requestActivate();
        }

        function onStartTourRequested() {
            _mainWindow.pendingManualTour = true;
            _mainWindow.presentNextNotice();
        }

        function onShowChangelogRequested() {
            _mainWindow.pendingManualChangelog = true;
            _mainWindow.presentNextNotice();
        }
    }

    MidiSettingsWindow {
        id: _midiSettingsWindow
    }

    ColumnLayout {
        id: _contentLayout
        anchors.fill: parent
        anchors.margins: 5
        spacing: 5

        RowLayout {
            Layout.fillWidth: true
            Layout.preferredHeight: 30
            spacing: 8

            Label {
                text: qsTr("Workspace:")
                horizontalAlignment: Label.AlignLeft
            }

            Button {
                id: _workspaceButton
                objectName: "workspaceSelectorButton"
                Layout.fillWidth: true
                Layout.preferredHeight: 30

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
        }

        SplitView {
            id: _editorLayout
            orientation: Qt.Horizontal
            Layout.fillWidth: true
            Layout.fillHeight: true
            readonly property real dividerWidth: 5
            Layout.minimumWidth: _playlistManagerView.minimumEditorWidth + _mediaManager.minimumEditorWidth + dividerWidth
            handle: Rectangle {
                implicitWidth: _editorLayout.dividerWidth
                color: SplitHandle.pressed ? palette.highlight : (SplitHandle.hovered ? palette.dark : palette.mid)
            }

            PlaylistManagerView {
                id: _playlistManagerView
                objectName: "playlistManagerView"
                enabled: !UiCore.workspaceSelectionRequired
                SplitView.minimumWidth: _playlistManagerView.minimumEditorWidth
                SplitView.preferredWidth: _mainWindow.width * 0.42
            }

            Connections {
                target: _playlistManagerView
                function onDamagedPlaylistDetected(title, description) {
                    _mainWindow.enqueueDiagnostic("error", description, title);
                }

                function onLibrarySongsDropped(songPaths, insertionPosition) {
                    if (UiCore.currentPlaylist !== null)
                        _mediaManager.libraryManagerView.copyToPlaylist(UiCore.currentPlaylist.playlistPath, insertionPosition, songPaths);
                }
            }

            MediaManager {
                id: _mediaManager
                objectName: "mediaManager"
                enabled: !UiCore.workspaceSelectionRequired
                SplitView.minimumWidth: _mediaManager.minimumEditorWidth
                SplitView.fillWidth: true
                playlistSelectedRow: _playlistManagerView.selectedRow
                playlistHasSelectedSong: _playlistManagerView.hasSelectedSong
                playlistSelectedFileNum: _playlistManagerView.selectedFileNum
                playlistCorrupted: _playlistManagerView.currentPlaylistCorrupted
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
        applicationPalette: _mainWindow.palette
        workspaceTarget: _workspaceButton
        playlistTarget: _playlistManagerView
        sdContentTarget: _mediaManager
        modeTabsTarget: _mediaManager.modeTabsTarget
        playbackTarget: _playlistManagerView.track1VolumeTarget
        playbackTargets: [_playlistManagerView.track1VolumeTarget, _playlistManagerView.track2VolumeTarget]
        onTourCompleted: {
            _onboardingSettings.tourCompleted = OnboardingPolicy.completionAfterSession(_onboardingSettings.tourCompleted, true);
            showPendingChangelog();
        }
        onTourDismissed: {
            _onboardingSettings.tourCompleted = OnboardingPolicy.completionAfterSession(_onboardingSettings.tourCompleted, false);
            showPendingChangelog();
        }
    }

    ChangelogDialog {
        id: _changelogDialog
        objectName: "changelogDialog"
        htmlContent: _onboardingContent.changelogHtml
        onAccepted: _onboardingSettings.lastAcknowledgedVersion = Qt.application.version
    }

    EditorNavigationController {
        id: _navigationController
        playlistTarget: _playlistManagerView
        audioTreeTarget: _mediaManager
    }
    Binding {
        target: _playlistManagerView
        property: "navigationController"
        value: _navigationController
    }
    Binding {
        target: _mediaManager
        property: "navigationController"
        value: _navigationController
    }
    Connections {
        target: _playlistManagerView
        function onNavigationRequested() {
            _navigationController.activatePlaylist();
        }
    }
    Connections {
        target: _mediaManager
        function onNavigationRequested() {
            _navigationController.activateAudioTree();
        }
    }
    Popup {
        id: _wait

        width: parent.width
        height: parent.height

        modal: true
        dim: true

        Overlay.modal: Rectangle {
            color: AppGlobals.modalScrimColor(_mainWindow.palette.window)
        }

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

        property string customTitle: ""

        title: customTitle === "" ? qsTr("Error!") : customTitle
        buttons: MessageDialog.Ok
    }

    CheckResultWindow {
        id: _checkResultWindow
        width: _mainWindow.width * 0.6
        height: _mainWindow.height * 0.5
        color: _mainWindow.color
    }

    Connections {
        target: UiCore

        function onCheckingPlaylistsFinished(result) {
            _mainWindow.enqueueDiagnostic("playlist", result);
        }

        function onPlaylistLoadIssuesFound(issues) {
            _mainWindow.enqueueDiagnostic("playlist", issues);
        }

        function onWorkspaceChanged() {
            if (!UiCore.workspaceSelectionRequired) {
                _mainWindow.show();
                Qt.callLater(showPendingChangelog);
            }
        }

        function onErrorOccurred(description) {
            _mainWindow.enqueueDiagnostic("error", description);
        }
    }

    Connections {
        target: SoundCore

        function onErrorOccurred(description) {
            _mainWindow.enqueueDiagnostic("error", description);
        }
    }
}
