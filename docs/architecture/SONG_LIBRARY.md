# Reusable song library

The workspace-level `LIBRARY/` directory stores reusable copies of existing generated `.ego` song records. It is separate from `PLAYLIST/`; records keep the existing two-line UTF-8 serialization and workspace-rooted media paths.

## Backend contract

- Library folders are relative to `LIBRARY/`; nested folders are supported.
- Library filenames are user-defined and must end in `.ego`. They are not playlist record numbers.
- Playlist to library copies the selected numbered record into the chosen library folder. The source playlist file is never removed or changed; legacy numeric filenames with leading zeroes are resolved by their parsed record number and copied byte-for-byte.
- Library to playlist copies a validated library record at the requested row. The destination filename is selected using the playlist's existing insertion numbering rules; the library file is never removed or renamed.
- Both source and destination paths are checked for traversal, symbolic-link components, and control characters. Library paths cannot escape the workspace.
- Existing library filenames are never overwritten by the default copy operation. Explicit Library rename refuses destination collisions. Library entries can be renamed within their parent directory; song filenames must retain the `.ego` extension, and renaming a folder preserves its subtree. Deleting a selected `.ego` file removes only that record; deleting a folder removes its subtree after rejecting symbolic links and special files. Invalid source records and invalid playlists are rejected before writes.
- Playlist insertion uses the existing transactional `PlaylistStorage::saveChanges()` operation, including backup and rollback of the affected numbered suffix.
- A successful copy is followed by a read-back validation.
- `LibraryContentModel` exposes the directory / `.ego` hierarchy to Qt Model/View consumers. The QML-facing `LibraryManager` facade is owned by `UiCore`, exposes that model, delegates folder/rename/delete and transfer operations to `SongLibrary`, returns ordered partial-success results for multi-record Library → Playlist copies and grouped deletes, and refreshes the model once after successful batch deletions. Successful Library → Playlist batches emit `playlistModified`; `UiCore` reloads playlist models while preserving the active playlist path. The persistent MEDIA/SONGS host and Library delegates/actions are implemented in PR #72. `LibraryContentModel` exposes the standard Qt `display` role for `TreeViewDelegate` and provides model-side helpers for selected song paths, top-level deletion paths, and the current destination directory; QML does not recursively traverse the model to reconstruct filesystem paths.

This is an ordinary filesystem transaction, not crash/power-loss atomicity. A failed operation never intentionally deletes its source.


## Tree presentation

The Library and SD Content Manager share the QML `ManagerTreeViewDelegate`. It fills the tree column width, alternates row backgrounds, and distinguishes directories with bold text and the palette link color. Each tree supplies its own directory role (`isDirectory` for Library and `fileIsDir` for the SD filesystem model); drag-and-drop and Library multi-selection remain owned by the individual views.


The shared tree delegate obtains SD entry labels and directory metadata through `SdContentModel::displayNameAt()` and `isDirectoryAt()`. Both helpers accept proxy indexes and map them to the filesystem source model, avoiding assumptions about QML role names.
