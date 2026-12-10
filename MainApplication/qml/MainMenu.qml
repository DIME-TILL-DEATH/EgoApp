import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs

MenuBar {
    id: mainMenu

    signal findEgoGigSdCardRequested
    signal midiSettingsRequested

    Menu {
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
        title: qsTr("MIDI")
        MenuItem {
            objectName: "midiSettingsAction"
            text: qsTr("MIDI settings…")
            enabled: !UiCore.workspaceSelectionRequired
            onTriggered: mainMenu.midiSettingsRequested()
        }
    }

    Menu {
        title: qsTr("Interface")

        MenuItem {
            text: qsTr("Show hotkeys")

            onTriggered: _hotKeysDialog.open()
        }

        Menu {
            id: languageMenu
            title: qsTr("Language")

            ActionGroup {
                id: languageGroup
            }

            Action {
                id: menuSystem

                text: qsTr("System default")
                checkable: true
                checked: UiCore.appLanguagePreference === "autoselect"
                ActionGroup.group: languageGroup

                onTriggered: UiCore.setLanguage("autoselect")
            }

            Action {
                id: menuEn

                text: "English"
                checkable: true
                checked: UiCore.appLanguagePreference === "en"
                ActionGroup.group: languageGroup

                onTriggered: UiCore.setLanguage("en")
            }
            Action {
                id: menuRu

                text: "Русский"
                checkable: true
                checked: UiCore.appLanguagePreference === "ru"
                ActionGroup.group: languageGroup

                onTriggered: UiCore.setLanguage("ru")
            }
        }
    }

    Menu {
        title: qsTr("Tools")

        MenuItem {
            text: qsTr("Legacy WAV converter")

            onTriggered: {
                UiCore.runWavConverter();
            }
        }
    }

    Menu {
        title: qsTr("Help")

        MenuItem {
            text: qsTr("AMT web site")

            onTriggered: {
                if (Qt.locale().name.split("_")[0] === "ru")
                    Qt.openUrlExternally("http://www.amtelectronics.ru/");
                else
                    Qt.openUrlExternally("https://media.amtelectronics.com/");
            }
        }

        MenuItem {
            text: qsTr("EgoGig web page")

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
