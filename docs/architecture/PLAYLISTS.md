# Playlist contracts

## Model/View behavior

- PlaylistModel is a flat list; `rowCount(parent)` returns zero for a valid parent index.
- `moveSong(from, to)` accepts final row indexes and translates them to Qt `moveRows()` destination-child semantics.
- Emit `dataChanged()` with the exact roles affected by a song update.
- Validate row/count boundaries without overflow.
- Every mutation entry point rejects a corrupted playlist before preparing changes; persistence retains a final defensive guard.
- `setLink()` and `setPlayNext()` return success and reject indexes belonging to another model. A failed source-model move restores the QML drag proxy's visual order.

## Nested playlist directories

A playlist's stable identifier is its path relative to `PLAYLIST/`, not its basename. For example, `Collections/Rock` and `Live/Rock` are distinct playlists. Every directory below `PLAYLIST/` is exposed as a playlist; a directory may contain its own numbered .ego files and child directories. Existing top-level identifiers remain unchanged.

Repository operations reject traversal and symbolic-link components and verify canonical containment before recursively deleting a playlist directory. Removing a parent removes its subtree. Nesting does not change .ego file locations, names, contents, or serialization.

## Playlist management UI

Playlist selection and management are provided by the standalone `PlaylistManagerDialog.qml` component, opened modally from the playlist editor. The modal dialog blocks interaction with the main window and uses the Qt Quick Controls modal overlay to dim it.

The dialog renders the repository's pre-order playlist paths as an expandable hierarchy. Each directory is both a playlist and a possible parent folder for child playlists. Selecting a node establishes the parent folder for creation; with no node selected, creation targets the `PLAYLIST/` root. The creation field accepts one playlist name only (no path separators); UiCore validates that name and verifies that the selected parent still exists before creating the relative path. Selecting a playlist and creating/deleting it are separate actions in the dialog.

Deleting a selected node removes its directory subtree, including nested playlists. The confirmation explains descendant deletion and warns when the active playlist is within the removed subtree. The numbered `.ego` storage format and playlist identifiers are unchanged.

## .ego format and persistence

- Preserve the existing numbered two-line .ego format, including the optional `>` marker. Do not introduce a migration as part of playlist refactoring.
- Individual record updates use same-directory `QSaveFile`.
- Multi-file updates back up affected records before replacement/removal. On detected failure, storage attempts restoration; if restoration cannot be confirmed, retain the backup and report its path.
- This is rollback after detected filesystem errors, not crash/power-loss atomicity.
- Loading validates numeric filenames, duplicates/out-of-range numbers, UTF-8 content, record structure, and read errors. Read-error playlists are read-only to avoid overwriting records that could not be loaded.
- Structural .ego/filename/numbering errors mark a playlist corrupted. Missing media is a separate validation state and does not mark the playlist corrupted.

## Media paths stored in .ego

The workspace is the root of target SD-card content. A stored path such as `/SONGS/Artist/Track.wav` resolves to `<workspace>/SONGS/Artist/Track.wav`. The leading slash is a workspace-root marker, never a host OS root and never relative to the playlist directory. Legacy paths without the marker are also workspace-rooted.

Validate components before joining: reject traversal, empty/repeated/trailing components, backslashes, drive syntax, control characters, and unsupported symlink components. Keep forward-slash serialization. Playlist identifiers remain relative to `PLAYLIST/` and are not media paths.

PlaylistService validation and PlaylistModel media roles use the shared `MediaPath::resolveWorkspacePath()`; do not add independent path-joining logic.

## Playback path contract

A song may link track 1 only, track 2 only, or both; at least one path must be linked. Resolve every non-empty path from the workspace root and require an existing regular file. SoundPlayer opens only linked streams; the longer decoded duration determines playback duration, and the shorter/absent stream contributes silence after it ends.

## QML safety

Song-editing controls require an active playlist and valid selected row. Failed persistence restores the control from model state. PlaylistModel moves one song per operation; grouped row moves are rejected.
