pragma Translator: "MainMenu"

import QtQuick
import QtQuick.Dialogs
import Qt.labs.platform as Platform

Platform.MenuBar {
    id: mainMenu
    objectName: "nativeMainMenu"

    signal findEgoGigSdCardRequested
    signal midiSettingsRequested
    signal startTourRequested
    signal showChangelogRequested

    Platform.Menu {
        objectName: "fileMenu"
        title: qsTr("File")

        Platform.MenuItem {
            objectName: "findEgoGigSdCardAction"
            text: qsTr("Find EgoGIG4 SD card…")
            enabled: !UiCore.workspaceDiscoveryInProgress
            onTriggered: mainMenu.findEgoGigSdCardRequested()
        }

        Platform.MenuSeparator {}
        Platform.MenuItem {
            text: qsTr("Quit")
            onTriggered: {
                Qt.quit();
            }
        }
    }

    Platform.Menu {
        objectName: "midiMenu"
        title: qsTr("MIDI")
        Platform.MenuItem {
            objectName: "midiSettingsAction"
            text: qsTr("MIDI settings…")
            enabled: !UiCore.workspaceSelectionRequired
            onTriggered: mainMenu.midiSettingsRequested()
        }
    }

    Platform.Menu {
        objectName: "interfaceMenu"
        title: qsTr("Interface")

        Platform.MenuItem {
            text: qsTr("Show hotkeys")

            onTriggered: _hotKeysDialog.open()
        }

        Platform.Menu {
            id: languageMenu
            title: qsTr("Language")

            Platform.MenuItem {
                text: qsTr("System default")
                checkable: true
                checked: UiCore.appLanguagePreference === "autoselect"
                onTriggered: UiCore.setLanguage("autoselect")
            }

            Platform.MenuItem {
                text: "English"
                checkable: true
                checked: UiCore.appLanguagePreference === "en"
                onTriggered: UiCore.setLanguage("en")
            }

            Platform.MenuItem {
                text: "Русский"
                checkable: true
                checked: UiCore.appLanguagePreference === "ru"
                onTriggered: UiCore.setLanguage("ru")
            }

            Platform.MenuItem {
                text: "Italiano"
                checkable: true
                checked: UiCore.appLanguagePreference === "it"
                onTriggered: UiCore.setLanguage("it")
            }

            Platform.MenuItem {
                text: "Deutsch"
                checkable: true
                checked: UiCore.appLanguagePreference === "de"
                onTriggered: UiCore.setLanguage("de")
            }
        }
    }

    Platform.Menu {
        objectName: "toolsMenu"
        title: qsTr("Tools")

        Platform.MenuItem {
            text: qsTr("Legacy WAV converter")

            onTriggered: {
                UiCore.runWavConverter();
            }
        }
    }

    Platform.Menu {
        objectName: "helpMenu"
        title: qsTr("Help")

        Platform.MenuItem {
            objectName: "startTourAction"
            text: qsTr("Start application tour")
            onTriggered: mainMenu.startTourRequested()
        }

        Platform.MenuItem {
            objectName: "showChangelogAction"
            text: qsTr("What’s new")
            onTriggered: mainMenu.showChangelogRequested()
        }

        Platform.MenuSeparator {}

        Platform.MenuItem {
            text: qsTr("AMT website")

            onTriggered: {
                if (Qt.locale().name.split("_")[0] === "ru")
                    Qt.openUrlExternally("http://www.amtelectronics.ru/");
                else
                    Qt.openUrlExternally("https://media.amtelectronics.com/");
            }
        }

        Platform.MenuItem {
            text: qsTr("EgoGIG website")

            onTriggered: {
                if (Qt.locale().name.split("_")[0] === "ru")
                    Qt.openUrlExternally("https://media.amtelectronics.ru/amt-egogig-eg-4/");
                else
                    Qt.openUrlExternally("https://media.amtelectronics.com/amt-egogig-eg-4/");
            }
        }

        Platform.MenuItem {
            id: menuDeviceManual

            property string strManualBaseName: "EgoGIG_manual"

            text: qsTr("Device manual")

            onTriggered: {
                UiCore.openManualExternally(strManualBaseName);
            }
        }
        Platform.MenuSeparator {}
        Platform.MenuItem {
            text: qsTr("About...")
            onTriggered: aboutDialog.open()
        }
    }

    MessageDialog {
        id: _hotKeysDialog

        title: qsTr("Hotkeys")

        text: qsTr("Add song: %1\nDelete song: %2\nSet track1 link: %3\nSet track2 link: %4\nToggle play next: %5\nTab: switch navigation context\nUp/Down: navigate the active list\nSpace: play/pause selected item").arg(AppGlobals.addSongShortcut).arg(AppGlobals.deleteSongShortcut).arg(AppGlobals.setLink1Shortcut).arg(AppGlobals.setLink2Shortcut).arg(AppGlobals.togglePlayNextShortcut)
    }

    MessageDialog {
        id: aboutDialog

        title: qsTr("About...")
        text: qsTr("AMT EgoGIG")
        informativeText: qsTr("Desktop application\nVersion: %1\n© %2").arg(Qt.application.version).arg(new Date().getFullYear())
    }
}
