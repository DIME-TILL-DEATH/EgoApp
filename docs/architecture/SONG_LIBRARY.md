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

The Library and SD Content Manager share the QML `ManagerTreeViewDelegate`. It fills the tree column width, alternates row backgrounds, and distinguishes directories with bold text and the palette link color. Both source models expose explicit Qt Model/View roles using collision-resistant names: `managerItemName`, `managerItemSizeText`, `managerItemTypeText`, `managerItemModifiedText`, and `managerItemIsDirectory`. These names deliberately avoid overriding FINAL properties inherited by `TreeViewDelegate`. The delegate reads those model roles declaratively and chooses the text by column; no view calls a C++ method to obtain presentation text. The Library model has one column and supplies its entry name (unused metadata roles are empty); MEDIA retains four independent columns for filename, size, file type, and modified date. Drag-and-drop and Library multi-selection remain owned by the individual views. Playlist and Library transfers use distinct drag keys and source metadata so the existing in-playlist reorder gesture remains isolated: Library → Playlist carries the selected Library song paths and displays an insertion stripe at the target row (or append position); Playlist → Library carries the dragged playlist record and uses the same filename suggestion, manual naming, and explicit overwrite-confirmation flow as the arrow action. Dropping a playlist record on a Library folder targets that folder; dropping it on a song targets the song's containing folder. Playlist source records and Library source files remain copy-only.



The Library proxy sorts directories before files and sorts names case-insensitively within each group, with a case-sensitive tie-breaker for deterministic ordering. The named roles are forwarded by `QSortFilterProxyModel` and consumed declaratively by the shared delegate.
