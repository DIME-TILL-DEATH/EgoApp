# Playlist contracts

## Model/View behavior

### Filesystem role-query performance

- Ordinary device playlists contain at most 99 records.
- SD cards that cannot sustain the device's required continuous audio-stream read rate are unsuitable for use with the device. Optimizing metadata polling cannot compensate for inadequate sequential read throughput.

- PlaylistModel is a flat list; `rowCount(parent)` returns zero for a valid parent index.
- `moveSong(from, to)` accepts final row indexes and translates them to Qt `moveRows()` destination-child semantics.
- Emit `dataChanged()` with the exact roles affected by a song update.
- Validate row/count boundaries without overflow.
- Every mutation entry point rejects a corrupted playlist before preparing changes; persistence retains a final defensive guard.
- `setLink()` and `setPlayNext()` return success and reject indexes belonging to another model. A failed source-model move restores the QML drag proxy's visual order. Cross-view Library drops use a separate drag key and are handled before the unchanged in-playlist reorder path; the playlist reorder payload and visual-model move semantics remain unchanged.

## Active playlist duration

- The editor displays the count of loaded song records and the total duration of the active playlist. Each song contributes the longer of its two linked PCM WAV tracks; an unlinked track contributes zero. Repeated references count for each song, and Play Next does not affect the total.
- PlaylistService requests durations from PlaylistDurationController, which runs one asynchronous duration worker at a time, using an immutable snapshot of songs and workspace path. Superseded jobs are cancelled between files and their totals are ignored. The model exposes calculating, ready, and unavailable states; a corrupt playlist, song without any linked tracks, or unreadable/unsupported WAV prevents a complete total. An empty valid playlist has zero duration.
- PlaylistDuration aggregates track durations through MediaFileInfoProvider, which uses WavHeader without decoding audio. The workspace-memory cache uses resolved file paths, sizes and modification times, and deduplicates reads within a calculation. No cache or duration is written to SD or to .ego records.
- Selection and successful song insertion/removal or track reassignment request calculation; reordering and Play Next changes do not. Song count notifies independently via songCountChanged after successful insertion/removal; track reassignment emits only durationInputsChanged for duration inputs. Explicit CHECK for the active playlist and media-change notifications invalidate the cache; switching workspace clears it. Directory watching does not guarantee detection of in-place changes with unchanged file metadata; CHECK forces rereading. CHECK diagnostics still inspect persisted records, while the duration reflects the active model's songs.
- Playlist validation and model missing-file roles use the same MediaFileInfoProvider inspection API; inspection alone never opens WAV data. Metadata snapshots are scoped to a single operation; independent validation and asynchronous calculation revalidate the filesystem separately. The provider passes already inspected metadata into duration lookup. Duration failure does not alter corruption, issue, or playback state.

## Nested playlist directories

A playlist's stable identifier is its path relative to `PLAYLIST/`, not its basename. For example, `Collections/Rock` and `Live/Rock` are distinct playlists. Every directory below `PLAYLIST/` is exposed as a playlist; a directory may contain its own numbered .ego files and child directories. Existing top-level identifiers remain unchanged.

Repository operations reject traversal and symbolic-link components and verify canonical containment before recursively deleting a playlist directory. Removing a parent removes its subtree. Nesting does not change .ego file locations, names, contents, or serialization.

## Playlist manager UI

Playlist management is presented in the dedicated modal `PlaylistManagerDialog.qml`. The modal blocks interaction with the main window; `Main.qml` supplies the application-wide modal overlay color (`#E6000000`, approximately 90% opaque black). The dialog does not close when the user clicks outside it; Escape or an explicit action closes it.

The tree view exposes the standard `display` role as well as playlist path/index/name and `playlistHasIssues` roles. Workspace activation validates every discovered playlist read-only, including stored media paths and missing files; any playlist with structural or link-validation errors is marked as having issues and its name is rendered red in the manager. The workspace-level issue dialog lists diagnostics immediately after activation, without requiring the user to open each playlist. `TreeViewDelegate` inherits a final `display` property from `AbstractButton`, so the delegate reads the model role explicitly as `model.display` and does not redeclare built-in delegate properties such as `hasChildren`. An `ItemSelectionModel` tracks the current row; a single click highlights it with a strong blue background and updates the pending selection without activating the playlist. A double-click activates that playlist immediately and closes the manager. The explicit `Select` button performs the same activation for keyboard and button-driven workflows. All tree rows use the same full-width column; unselected rows retain a subtle blue tint and the current row uses a stronger blue. Clearing the selection uses the selection model rather than a nonexistent `TreeView.currentIndex` property. The dialog uses fixed content geometry instead of nested Qt Quick Layouts to avoid implicit-size feedback loops. The adjacent `Select` button is enabled only for a selected playlist and commits the selection to UiCore; `Cancel` closes the manager without changing the active playlist. The pending path in the dialog and active path in the editor are displayed inside bordered fields. Player panels use the same rounded, highlight-colored one-pixel border for a consistent visual language. The bottom action row groups Create/Delete on the left and Clear selection/Cancel on the right.

Creation opens a separate name-entry dialog. The selected tree node determines the parent folder; with no node selected, creation targets the `PLAYLIST/` root. The name field accepts a single folder name only; `UiCore::createPlaylist(parentPath, name)` composes the repository-relative identifier in C++. Creating a playlist does not activate it; activation requires a double-click on its tree row or the explicit `Select` action. Deletion is enabled only for a selected node and removes its directory subtree after confirmation. If the active playlist is in the removed subtree, selection falls back to the first remaining playlist; otherwise the active playlist is preserved.

## Playlist editor keyboard navigation

The song list owns keyboard navigation only while it has active focus. It starts with no selected row and requests initial focus after it is attached to a visible window; clicking a song returns focus to the list. Up/Down move the current song without requiring a prior mouse selection: Down from no selection selects the first song, while Up selects the last. Navigation stops at the first and last rows rather than wrapping. The list consumes these keys only while it owns focus; other focused controls retain their normal arrow-key behavior. Switching the active playlist clears the current song selection. The behavior is covered by a Qt Quick key-event test using the production list-view component.

## .ego format and persistence

- Preserve the existing numbered two-line .ego format, including the optional `>` marker. Do not introduce a migration as part of playlist refactoring.
- `Song::fileNum` is the persistent numbered-record identity, not a row index. Loading may retain gaps; edits address the existing number, while insert/delete may renumber only the affected suffix. Moving a row changes which song occupies a number but does not change the numbering scheme.
- `PlaylistStorage` is an instance-owned collaborator of `PlaylistRepository` and `PlaylistModel`; its read/write operations are instance methods rather than a static utility API.
- `PlaylistModel::m_corrupted` is the single source of truth for the read-only state. It remains limited to structural/load errors so missing media does not unexpectedly disable editing. A separate `hasIssues` state covers all structural and media-link diagnostics for the playlist-manager warning role. Device-display compatibility is not a playlist issue and is never checked during startup, playlist selection, or the explicit CHECK action; display warnings are limited to media-import workflows. The same read-only diagnostics are collected for every playlist at workspace activation; validation does not modify playlist files.
- Individual record updates use same-directory `QSaveFile`.
- Multi-file updates follow separate named storage steps for planning, backup, apply, and restore. Affected records are backed up before replacement/removal. On detected failure, storage attempts restoration; if restoration cannot be confirmed, retain the backup and report its path.
- This is rollback after detected filesystem errors, not crash/power-loss atomicity.
- Loading validates numeric filenames, duplicates/out-of-range numbers, UTF-8 content, record structure, and read errors. Read-error playlists are read-only to avoid overwriting records that could not be loaded.
- Structural .ego/filename/numbering errors mark a playlist corrupted. Missing media is a separate validation state and does not mark the playlist corrupted.

### Loading and row insertion responsibilities

- `PlaylistStorage::loadSongs()` is the orchestration layer: it enumerates candidate files, validates numeric names and duplicate record numbers, orders valid records, reads each file with before/after metadata checks, and parses the existing two-line format.
- File enumeration, numeric filename parsing, guarded file reads, and song-content parsing are isolated helpers. They preserve the original diagnostic text and continue collecting independent record errors rather than aborting the whole load.
- `PlaylistModel::insertRows()` validates the Qt model request, asks a pure temporary-list builder to plan all inserted rows and numbering changes, persists the resulting affected range, and only then emits the row-insertion notifications and replaces model state.
- The insertion planner never mutates the live model. If numbering overflows while inserting multiple rows, it discards the temporary candidate; no persistence is attempted and the existing model/files remain unchanged.

## Explicit playlist check and issue state

The explicit CHECK action reloads the selected playlist's records from disk and reruns the same read-only diagnostics used during workspace activation. When the result changes, PlaylistService updates the existing PlaylistModel hasIssues state and emits playlistIssuesChanged; PlaylistModel::hasIssuesChanged notifies direct property bindings, while UiCore refreshes the playlist-tree issue role. This clears the warning in the manager as soon as the underlying problem has been repaired, without replacing the active model or changing its selection. A check that produces the same result emits no redundant state notification. Structural/load corruption remains a separate read-only state and is not cleared by a successful media-link check.

checkPlaylist() does not rewrite .ego files or mutate song assignments. A failed playlist reload returns a diagnostic and leaves the current model issue state unchanged.

## External playlist directory discovery

Playlist directory enumeration is a metadata-only operation: `PlaylistRepository::listPlaylistDirectories()` returns relative directory identifiers without opening numbered `.ego` records. A filesystem notification therefore does not parse every playlist. `PlaylistService` retains models for unchanged identifiers and calls `loadPlaylist()` only for newly discovered identifiers; disappeared identifiers are removed, and a rename is reconciled as removal plus addition. Full playlist loading remains reserved for workspace preparation and explicit reloads.

`PlaylistService` watches the workspace root, `PLAYLIST/`, and every non-symlink directory below it with a dedicated `QFileSystemWatcher`. Directory events are debounced before repository discovery runs on the service thread. Each successful discovery reconciles the complete set of playlist paths: newly discovered models are appended, while models whose directories no longer exist are removed. This handles external creation, deletion, and rename (a rename removes the old identifier and discovers the new one) without replacing models for unchanged paths, so unrelated active playlists, song indexes, and selections remain stable. The shared `DirectoryTreeWatcher` reconciles the watcher set after every event so newly created nested directories are watched and removed paths are dropped. Notifications are coalesced with a 500 ms debounce. When the platform refuses one or more watch registrations, a bounded exponential retry is scheduled at 2, 4, 8, 16, then 30 seconds; successful registration resets the backoff. The fallback runs only while registrations remain incomplete, not as continuous polling. The service emits `playlistsChanged` when additions or removals are found; UiCore rebuilds the playlist tree while retaining the active model identity where it still exists. If the active playlist itself was removed or renamed, UiCore selects the first remaining playlist (or clears selection when none remain). App-owned playlist creation and deletion retain their established full-reload semantics, replacing the service-owned models. Creating a playlist does not implicitly select it; the manager activates a playlist only after a double-click on its row or the explicit `Select` action.

## Media paths stored in .ego

The workspace is the root of target SD-card content. A stored path such as `/SONGS/Artist/Track.wav` resolves to `<workspace>/SONGS/Artist/Track.wav`. The leading slash is a workspace-root marker, never a host OS root and never relative to the playlist directory. Legacy paths without the marker are also workspace-rooted.

Validate components before joining: reject traversal, empty/repeated/trailing components, backslashes, drive syntax, control characters, and unsupported symlink components. Keep forward-slash serialization. Playlist identifiers remain relative to `PLAYLIST/` and are not media paths.

PlaylistService validation and PlaylistModel media roles use the shared `MediaPath::resolveWorkspacePath()`; do not add independent path-joining logic.

## Playback path contract

A song may link track 1 only, track 2 only, or both; at least one path must be linked. Resolve every non-empty path from the workspace root and require an existing regular file. SoundPlayer opens only linked streams; the longer decoded duration determines playback duration, and the shorter/absent stream contributes silence after it ends.

## QML safety

Song-editing controls require an active playlist and valid selected row. Failed persistence restores the control from model state. PlaylistModel moves one song per operation; grouped row moves are rejected.

## Reusable song library

The workspace-level reusable `.ego` store is specified in [SONG_LIBRARY.md](SONG_LIBRARY.md). It is distinct from `PLAYLIST/`; both transfer directions copy records and preserve their sources.
