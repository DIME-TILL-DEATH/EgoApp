"""Regression checks for the manager QML composition and layout contracts."""
from __future__ import annotations

import pathlib
import unittest
import xml.etree.ElementTree as ET


ROOT = pathlib.Path(__file__).resolve().parents[2]
QML = ROOT / "MainApplication" / "qml"
TRANSLATIONS = ROOT / "MainApplication" / "translations" / "EgoGIG_ru.ts"
SOURCE_TRANSLATIONS = ROOT / "MainApplication" / "translations" / "EgoGIG_en.ts"


class ManagerLayoutTests(unittest.TestCase):
    def read(self, name: str) -> str:
        return (QML / name).read_text(encoding="utf-8")

    def test_main_uses_renamed_views_without_global_volume_controls(self) -> None:
        main = self.read("Main.qml")
        self.assertIn("PlaylistManagerView {", main)
        self.assertIn("MediaManager {", main)
        media = self.read("MediaManager.qml")
        self.assertIn("SDContentManagerView {", media)
        self.assertNotIn("PlaylistEditor {", main)
        self.assertNotIn("SdContentManager {", main)
        self.assertNotIn("VolumeControl {", main)

    def test_media_mode_switch_is_a_tab_bar(self) -> None:
        media = self.read("MediaManager.qml")
        self.assertIn("TabBar {", media)
        self.assertIn("Layout.leftMargin: AppGlobals.defaultEdgeInset", media)
        self.assertIn("Layout.rightMargin: AppGlobals.defaultEdgeInset", media)
        self.assertNotIn("leftInset:", media)
        self.assertNotIn("topInset:", media)
        self.assertEqual(media.count("TabButton {"), 2)
        self.assertNotIn("ButtonGroup {", media)

    def test_playlist_volume_controls_are_inside_playlist_view(self) -> None:
        playlist = self.read("PlaylistManagerView.qml")
        self.assertEqual(playlist.count("VolumeControl {"), 2)
        self.assertIn("anchors.leftMargin: 88", playlist)
        self.assertIn("SoundCore.track1Volume", playlist)
        self.assertIn("SoundCore.track2Volume", playlist)

    def test_sd_volume_control_is_inside_sd_view(self) -> None:
        sd = self.read("SDContentManagerView.qml")
        self.assertEqual(sd.count("VolumeControl {"), 1)
        self.assertIn('label: "WAV"', sd)
        self.assertIn("anchors.rightMargin: 48", sd)

    def test_library_volume_controls_do_not_compete_with_player_row(self) -> None:
        library = self.read("LibraryManagerView.qml")
        self.assertEqual(library.count("VolumeControl {"), 2)
        self.assertIn("anchors.rightMargin: 88", library)
        self.assertIn("SoundCore.libraryTrack1Volume", library)
        self.assertIn("SoundCore.libraryTrack2Volume", library)

    def test_player_transport_and_seek_controls_share_one_row(self) -> None:
        player = self.read("PlayerPanel.qml")
        self.assertEqual(player.count("Slider {"), 1)
        self.assertEqual(player.count("Button {"), 2)
        self.assertEqual(player.count("RowLayout {"), 1)
        self.assertIn("implicitHeight: 80", player)
        self.assertIn("anchors.margins: 4", player)
        self.assertLess(player.index("Button {"), player.index("Slider {"))

    def test_player_height_is_fixed_and_consistent_across_views(self) -> None:
        for name in ("PlaylistManagerView.qml", "SDContentManagerView.qml", "LibraryManagerView.qml"):
            with self.subTest(view=name):
                source = self.read(name)
                self.assertIn("Layout.minimumHeight: 80", source)
                self.assertIn("Layout.preferredHeight: 80", source)
                self.assertIn("Layout.maximumHeight: 80", source)
                self.assertNotIn("Math.max(112", source)
                self.assertNotIn("parent.height / 9", source)

    def test_library_tree_uses_display_role_and_has_layout_space(self) -> None:
        library = self.read("LibraryManagerView.qml")
        self.assertNotIn("displayNameAt", library)
        self.assertIn("Layout.minimumHeight: 100", library)
        self.assertIn("_selectionModel.selectedIndexes.length", library)
        self.assertNotIn("_selectionModel.selectedIndexes()", library)
        self.assertIn("UiCore.libraryManager.proxyModel", library)
        self.assertIn("proxyModel.filterString", library)
        self.assertIn("proxyModel.allIndexes()", library)
        self.assertIn("expandRecursively(0)", library)
        self.assertIn("collapseRecursively(0)", library)
        self.assertIn("proxyModel.selectedSongPaths", library)
        self.assertIn("proxyModel.selectedTopLevelPaths", library)

    def test_library_and_sd_trees_share_full_width_styled_delegate(self) -> None:
        delegate = self.read("ManagerTreeViewDelegate.qml")
        for role in ("managerItemName", "managerItemSizeText", "managerItemTypeText", "managerItemModifiedText"):
            self.assertIn(f"required property string {role}", delegate)
        self.assertIn("required property bool managerItemIsDirectory", delegate)
        self.assertIn("readonly property string cellText", delegate)
        self.assertIn("font.bold: managerItemIsDirectory", delegate)
        for reserved_name in ("name", "size", "type", "modified", "isDirectory"):
            self.assertNotIn(f"required property string {reserved_name}", delegate)
            self.assertNotIn(f"required property bool {reserved_name}", delegate)
        self.assertIn("_delegate.palette.link", delegate)
        self.assertIn("_delegate.palette.alternateBase", delegate)
        self.assertIn("_delegate.row % 2", delegate)

        library = self.read("LibraryManagerView.qml")
        sd = self.read("SDContentManagerView.qml")
        for source in (library, sd):
            with self.subTest(tree="library" if source is library else "sd"):
                self.assertIn("delegate: ManagerTreeViewDelegate", source)
                self.assertNotIn("delegate: TreeViewDelegate", source)
        self.assertIn("columnWidthProvider: function(column) { return width; }", library)
        self.assertIn("case 0: return Math.max(240, width - 360)", sd)
        self.assertIn("case 3: return 180", sd)
        self.assertNotIn("displayNameAt", library)
        self.assertNotIn("directory:", library)
        sd_model = self.read("../media/sdcontentmodel.h")
        sd_source = self.read("../media/sdcontentmodel.cpp")
        self.assertIn("IsDirectoryRole", sd_model)
        expected_roles = {
            "NameRole": "managerItemName",
            "SizeRole": "managerItemSizeText",
            "TypeRole": "managerItemTypeText",
            "ModifiedRole": "managerItemModifiedText",
            "IsDirectoryRole": "managerItemIsDirectory",
        }
        for role, name in expected_roles.items():
            self.assertIn(f'roles.insert({role}, "{name}")', sd_source)
        self.assertNotIn("displayTextAt", sd)
        self.assertNotIn("displayNameAt", sd)
        self.assertNotIn("fileNameText", sd)
        library_model = self.read("../playlists/librarycontentmodel.cpp")
        for role_name in expected_roles.values():
            self.assertIn(f'"{role_name}"', library_model)
        self.assertIn("case 1: return 80", sd)
        self.assertIn("case 3: return 180", sd)
        self.assertIn("function applySelection(index, row, modifiers)", library)
        self.assertIn("function selectRange(row)", library)
        self.assertNotIn("} else if (modifiers & Qt.ControlModifier)", library)

    def test_manager_button_labels_have_russian_translations(self) -> None:
        root = ET.parse(TRANSLATIONS).getroot()
        contexts = {
            context.findtext("name"): {
                message.findtext("source"): message.findtext("translation")
                for message in context.findall("message")
            }
            for context in root.findall("context")
        }
        expected = {
            "PlaylistManagerView": {
                "Playlist:", "No playlist selected", "Manage playlists…", "ADD SONG",
                "DELETE SONG", "CHECK", "Play next", "Set link", "Clear", "EGO player",
                "Damaged playlist",
                "This playlist contains invalid or unreadable .ego files or incorrect .ego numbering. Editing and playback are disabled until the playlist files are fixed.",
                "Remove song?", "Do you really want to delete song?",
            },
            "LibraryManagerView": {
                "Some songs were not copied", "Filter", "Expand all",
                "Collapse all", "Automatically assign name", "ADD FOLDER", "RENAME",
                "DELETE", "LIBRARY player", "Enter folder name", "Rename Library item",
                "Enter song filename", "Overwrite?",
                "A song with this name already exists. Replace it?",
                "Delete Library items?",
                "Delete the selected files and folders? Folder contents will also be deleted.",
                "Some items could not be deleted", "Operation completed with errors",
            },
            "SDContentManagerView": {
                "Filter", "Expand all", "Collapse all", "＋ Add to SONGS",
                "Set track 1 link", "Set track 2 link", "ADD FOLDER", "ADD WAV",
                "ADD MIDI", "DELETE", "WAV player", "Enter folder name",
                "Some names may not display correctly",
                "These files were copied successfully, but the device may not display some names correctly:\n%1\n\nCyrillic characters are supported in firmware versions newer than 1.05.00. Other unsupported characters may also be displayed incorrectly.",
                "Remove item?", "Delete object: %1?",
            },
        }
        self.assertEqual(contexts["LibraryManagerView"]["Filter"], "Фильтр")
        source_root = ET.parse(SOURCE_TRANSLATIONS).getroot()
        source_contexts = {
            context.findtext("name"): {
                message.findtext("source"): message.findtext("translation")
                for message in context.findall("message")
            }
            for context in source_root.findall("context")
        }
        self.assertEqual(source_contexts["LibraryManagerView"]["Filter"], "Filter")
        for context, sources in expected.items():
            with self.subTest(context=context):
                self.assertTrue(sources.issubset(contexts.get(context, {}).keys()))
                for source in sources:
                    self.assertTrue(contexts[context][source].strip(), f"Empty translation: {context}/{source}")


    def test_sd_tree_restores_expansion_by_folder_path_after_filtering(self) -> None:
        sd = self.read("SDContentManagerView.qml")
        for token in (
            "expandedFolderPaths",
            "pathForIndex(index)",
            "onExpanded:",
            "onCollapsed:",
            "expandFilteredTree()",
            "restoreExpandedFolders()",
            "function expandAllFolders()",
            "function collapseAllFolders()",
        ):
            self.assertIn(token, sd)
        self.assertIn("UiCore.sdContentModel.filterString.length > 0", sd)


    def test_playlist_library_drag_and_drop_is_additive(self) -> None:
        playlist = self.read("PlaylistManagerView.qml")
        library = self.read("LibraryManagerView.qml")

        # Keep the existing in-playlist drag proxy and reorder operations intact.
        self.assertIn("var from = drag.source.visualIndex;\n                                var to = _thing.visualIndex;\n                                _visualModel.items.move(from, to);", playlist)
        self.assertIn("if (!UiCore.currentPlaylist.moveSong(from, to))\n                                _visualModel.items.move(to, from);", playlist)
        self.assertIn("Drag.keys: [\"ego-playlist-song\"]", playlist)
        self.assertIn("property bool isPlaylistDrag: true", playlist)
        self.assertIn("property int sourceFileNum: fileNum", playlist)
        self.assertIn("property string sourcePlaylistPath:", playlist)

        # Library drags carry the current selected song set and use a separate key.
        self.assertIn("Drag.keys: [\"ego-library-song\"]", library)
        self.assertIn("property bool isLibraryDrag: true", library)
        self.assertIn("property var songPaths:", library)
        self.assertIn("_root.librarySongsDropped(drag.source.songPaths, _root.libraryDropPosition)", playlist)
        self.assertIn("onLibrarySongsDropped(songPaths, insertionPosition)", self.read("Main.qml"))
        self.assertIn("libraryManager.copySongsToPlaylist(paths, playlistPath, insertionPosition)", library)

        # Playlist drops use the existing safe copy/overwrite flow and destination folder.
        self.assertIn("copyFromPlaylist(drag.source.sourcePlaylistPath, drag.source.sourceFileNum, directory)", library)
        self.assertIn("pendingLibraryDirectory", library)
        self.assertIn("directoryForIndex(index)", library)
        self.assertIn("libraryDropPosition", playlist)
        self.assertIn("libraryDropIndicator", playlist)
        self.assertNotIn('" songs"', library)


if __name__ == "__main__":
    unittest.main()
