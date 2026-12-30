import QtQuick
import QtQuick.Dialogs
import QtQuick.Controls

MenuBar {
    id: mainMenu
    objectName: "mainMenu"

    signal findEgoGigSdCardRequested
    signal midiSettingsRequested
    signal startTourRequested
    signal showChangelogRequested

    Menu {
        objectName: "fileMenu"
        title: qsTr("File")

        MenuItem {
            objectName: "findEgoGigSdCardAction"
            text: qsTr("Find EgoGIG4 SD card…")
            enabled: !UiCore.workspaceDiscoveryInProgress
            onTriggered: mainMenu.findEgoGigSdCardRequested()
        }

        MenuSeparator {}
        MenuItem {
            text: qsTr("Quit")
            onTriggered: {
                Qt.quit();
            }
        }
    }

    Menu {
        objectName: "midiMenu"
        title: qsTr("MIDI")
        MenuItem {
            objectName: "midiSettingsAction"
            text: qsTr("MIDI settings…")
            enabled: !UiCore.workspaceSelectionRequired
            onTriggered: mainMenu.midiSettingsRequested()
        }
    }

    Menu {
        objectName: "interfaceMenu"
        title: qsTr("Interface")

        MenuItem {
            text: qsTr("Show hotkeys")

            onTriggered: _hotKeysDialog.open()
        }

        Menu {
            objectName: "audioMonitoringMenu"
            title: qsTr("Audio monitoring")

            MenuItem {
                text: qsTr("Playlist: T1 — Dual Mono")
                checkable: true
                checked: SoundCore.track1DualMono
                onTriggered: SoundCore.track1DualMono = !SoundCore.track1DualMono
            }

            MenuItem {
                text: qsTr("Playlist: T2 — Dual Mono")
                checkable: true
                checked: SoundCore.track2DualMono
                onTriggered: SoundCore.track2DualMono = !SoundCore.track2DualMono
            }

            MenuSeparator {}

            MenuItem {
                text: qsTr("SONGS: T1 — Dual Mono")
                checkable: true
                checked: SoundCore.libraryTrack1DualMono
                onTriggered: SoundCore.libraryTrack1DualMono = !SoundCore.libraryTrack1DualMono
            }

            MenuItem {
                text: qsTr("SONGS: T2 — Dual Mono")
                checkable: true
                checked: SoundCore.libraryTrack2DualMono
                onTriggered: SoundCore.libraryTrack2DualMono = !SoundCore.libraryTrack2DualMono
            }
        }

        Menu {
            id: languageMenu
            title: qsTr("Language")

            MenuItem {
                text: qsTr("System default")
                checkable: true
                checked: UiCore.appLanguagePreference === "autoselect"
                onTriggered: UiCore.setLanguage("autoselect")
            }

            MenuItem {
                text: "English"
                checkable: true
                checked: UiCore.appLanguagePreference === "en"
                onTriggered: UiCore.setLanguage("en")
            }

            MenuItem {
                text: "Русский"
                checkable: true
                checked: UiCore.appLanguagePreference === "ru"
                onTriggered: UiCore.setLanguage("ru")
            }

            MenuItem {
                text: "Italiano"
                checkable: true
                checked: UiCore.appLanguagePreference === "it"
                onTriggered: UiCore.setLanguage("it")
            }

            MenuItem {
                text: "Deutsch"
                checkable: true
                checked: UiCore.appLanguagePreference === "de"
                onTriggered: UiCore.setLanguage("de")
            }
        }
    }

    Menu {
        objectName: "toolsMenu"
        title: qsTr("Tools")

        MenuItem {
            text: qsTr("Legacy WAV converter")

            onTriggered: {
                UiCore.runWavConverter();
            }
        }
    }

    Menu {
        objectName: "helpMenu"
        title: qsTr("Help")

        MenuItem {
            objectName: "startTourAction"
            text: qsTr("Start application tour")
            onTriggered: mainMenu.startTourRequested()
        }

        MenuItem {
            objectName: "showChangelogAction"
            text: qsTr("What’s new")
            onTriggered: mainMenu.showChangelogRequested()
        }

        MenuSeparator {}

        MenuItem {
            text: qsTr("AMT website")

            onTriggered: {
                if (Qt.locale().name.split("_")[0] === "ru")
                    Qt.openUrlExternally("http://www.amtelectronics.ru/");
                else
                    Qt.openUrlExternally("https://media.amtelectronics.com/");
            }
        }

        MenuItem {
            text: qsTr("EgoGIG website")

            onTriggered: {
                if (Qt.locale().name.split("_")[0] === "ru")
                    Qt.openUrlExternally("https://media.amtelectronics.ru/amt-egogig-eg-4/");
                else
                    Qt.openUrlExternally("https://media.amtelectronics.com/amt-egogig-eg-4/");
            }
        }

        MenuItem {
            id: menuDeviceManual

            property string strManualBaseName: "EgoGIG_manual"

            text: qsTr("Device manual")

            onTriggered: {
                UiCore.openManualExternally(strManualBaseName);
            }
        }
        MenuSeparator {}
        MenuItem {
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
