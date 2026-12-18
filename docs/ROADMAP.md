# Roadmap

This document lists approved work that has not yet been implemented. Completed work is intentionally not repeated here; its implementation and review history remain available in Git commits and pull requests.

## Approved upcoming work

### Library manager UI and playback integration

Build the reusable-song-library UI on top of the merged backend (PR #70). Keep the existing playlist editor's single-row selection semantics unchanged: it is tied to the currently edited/played song and must not gain multi-selection. Multi-selection belongs only to the Library manager.

#### UI structure

- Rename `SDContentEditor` to `MediaManager` where practical; it manages SD media content rather than editing a document.
- Replace the current Filter / Expand all / Collapse all toolbar with a `MEDIA | SONGS` mode switch.
- Use a lightweight persistent manager host with the MEDIA and SONGS manager components. Do not use a Loader solely to switch between two inexpensive components. Preserve each manager's folder, filter, and selection state while switching modes.
- MEDIA continues to expose the existing SD content model and actions.
- SONGS hosts a `LibraryManager` for `LIBRARY/`, displaying directories and only `.ego` files. File delegates display the filename only. Directory rows expand/collapse through their disclosure indicator.
- Put copy controls between the playlist and manager panes: Playlist → Library and Library → Playlist. Provide explanatory tooltips and context-sensitive enabled states.
- Add a Library player panel, visually consistent with the playlist EGO player, labelled `LIBRARY player`. It plays the complete selected library song and has independent track 1 and track 2 volume controls.
- Preserve the existing playback focus/activation rules and keyboard transport behavior when introducing the third playback source. Selecting a row must not itself start playback. When multiple library songs are selected, playback targets the first selected song.

#### Library operations and selection

- Library supports extended selection: click, Ctrl-click, Shift-range, and Ctrl+A. Playlist selection remains single-row.
- Playlist → Library copies the selected playlist record into the currently open library folder. The source playlist record remains unchanged.
- Library → Playlist copies selected library records into the active playlist, preserving their order and inserting immediately after the selected playlist row. If no playlist row is selected, append to the end. The source library files remain unchanged.
- Group transfers are processed independently. Successful items remain copied if another item fails; show a summary dialog only when one or more errors occur.
- Playlist selection remains single-row, so Playlist → Library is a single-record operation. If its derived or manually entered filename already exists, show only a Yes/No confirmation (`Overwrite?`). A declined overwrite cancels/skips that copy. Never overwrite without confirmation. Implement replacement safely so the existing destination survives any failure before the new validated record is ready.
- Library → Playlist may copy multiple selected records. Process each independently, preserve their visible/model order, retain successful insertions if another item fails, and show a summary dialog only when errors occurred. Playlist destination numbering is allocated by the existing playlist insertion rules; it is not a user-named filename collision flow.
- **Completed:** add drag'n'drop in both directions. Library → Playlist carries the selected Library songs, inserts them at the hovered playlist row (or appends), and shows a live insertion stripe. Playlist → Library copies the dragged playlist record into the folder under the pointer (or the containing folder when dropped on a file), reusing automatic/manual naming, overwrite confirmation, and the existing safe copy API. The arrow buttons remain explicit, accessible alternatives. The existing in-playlist reorder behavior is retained as a separate drag-key path.
- Library bottom controls: `Add folder`, `Rename`, and `Delete`. Add folder creates beneath the current folder. Rename is available for one selected item; renaming a folder changes the directory's own name/path while leaving its contained items and contents unchanged. Delete supports selected files/folders after confirmation; deleting a folder removes its subtree. Playlist copies are unaffected.
- Automatic naming is controlled by a checkbox above the bottom controls. When enabled for Playlist → Library, use the first non-empty track path's filename, otherwise the second; remove the `.wav` extension. If neither track is linked, use `noname`. When disabled, ask for a filename for that single selected playlist song.
- Validate the resulting name and preserve existing data on every failed operation. The existing backend's no-overwrite contract must be extended only through an explicit, safely implemented overwrite path; do not weaken the default collision protection.

#### Architecture and implementation phases

1. Playback audit completed against `dev`: `SoundPlayer::State` currently has only `Idle`, `PlaySd`, and `PlayEgo`; `SoundCore` tracks playlist-EGO and SD-WAV identities only; volume/mute/channel settings distinguish EGO's two tracks from SD's single track; and `EditorNavigationController` routes only playlist and SD-tree contexts. The decoder/mixer pipeline itself already handles two concurrent tracks generically, so do not create a second player/decoder engine. Add a distinct `PlayLibrary` playback identity and independently persisted Library track-1/track-2 gain, channel-enable, and mute state; extend SoundCore target identity, metadata, progress, pause/resume, stop, and source-switch handling. Add a third navigation context for Library while preserving explicit-play-only semantics.
2. `LibraryContentModel` builds the nested directory / `.ego` tree, filters other extensions, exposes stable roles, and refreshes without partially replacing the current tree on enumeration failure. `SongLibrary` now has tested safe rename/delete operations for individual records and folders; rename refuses collisions and invalid song extensions, while recursive folder deletion rejects symbolic links and special files. The backend now has a separate confirmed-overwrite API using `QSaveFile`, an ordered partial-success Library-to-Playlist batch API, and automatic filename derivation (track 1, then track 2, strip `.wav`, otherwise `noname`). Regression tests cover successful replacement, invalid-source preservation, batch order/partial failure, and filename fallback. The default no-overwrite API remains unchanged. The QML-facing `LibraryManager` controller is exposed through `UiCore`. The persistent `MediaManager` host now keeps both MEDIA and SONGS managers instantiated in a `StackLayout`, preserving their independent view state. The Library tree supports click, Ctrl-click, Shift-range, and Ctrl+A selection; folder creation, single-item rename, grouped deletion, automatic/manual Playlist → Library naming, explicit Yes/No overwrite, ordered partial-success Library → Playlist copy, and error-only batch reports are wired to the C++ facade. The Library player uses the shared two-stream engine, explicit play/pause, seek/stop, and independent persisted track-1/track-2 volume, channel, and mute controls. The playlist remains single-select. Cross-view Library/Playlist drag-and-drop is implemented with separate drag keys and reuses the existing transfer APIs.
3. Add failing tests for `PlayLibrary` and its independent two-track volume/channel/mute state, including source switching between playlist EGO, Library EGO, and SD WAV; pause/resume, stop, decoder lifetime, progress/metadata routing, and focus/keyboard routing. Implement only the missing backend capabilities, reusing the existing two-stream mixer.
4. **Completed:** integrate the persistent MEDIA/SONGS host and manager components into the main split view. Both managers remain instantiated and retain their state while switching; existing MEDIA behavior is retained.
5. **Completed:** implement the Library tree, extended selection, copy arrows, dialogs, bottom actions, automatic naming, overwrite confirmation, and error-only batch report. Playlist single-selection remains unchanged.
6. **Completed:** add the Library player and two independent track volume controls, reusing `PlayerPanel` and `VolumeControl`. Playback uses the shared engine and explicit commands; multi-selection plays the first selected song in visible order. Selection itself never starts playback.
7. Update subsystem/architecture documentation, localization resources, and HANDOFF. Run the repository formatter locally as part of the final source pass and run the cross-platform build/test CI matrix before opening the PR. GitHub Actions no longer has a blocking formatting job; formatting remains a documented local convention.

### Final polish and follow-up tasks (after Library UI is complete)

0. Review all user-facing text for spelling, grammar, and punctuation in every supported language.
1. Perform a repository-wide final source-formatting pass. Update `.clang-format` and relevant QML/style rules to require a blank line between method implementations and between peer QML objects. In header files, group methods and members by logical responsibility while keeping them within their existing `public`, `protected`, or `private` sections (do not repeatedly alternate access sections). Within method implementations, keep logically connected operations together without blank lines; add blank lines between distinct groups of steps. Run formatters and CI after the rule change.

### MVC boundary review and cleanup (after user testing)

After the application has been tested by users and their feedback has been reviewed, return to the model/view/controller boundaries and address the issues identified during the read-only MVC audit. This work is deliberately deferred until after user testing so that the architecture changes can be informed by observed usage rather than speculative restructuring.

Audit findings to revisit:

- **SdContentModel:** separate filesystem/model responsibilities from import, create/delete orchestration, and view-selection state. In particular, reconsider `selectedPath`, `canSetTrack`, and `currentSelectionChanged()`; selection-derived UI state should not be stored in the source model. Keep the model responsible for filesystem entries and their roles, and place operations in the existing application services/managers where appropriate.
- **LibraryContentProxyModel:** remove responsibilities unrelated to filtering/sorting. Revisit `selectedSongPaths()`, `selectedTopLevelPaths()`, `directoryForIndex()`, and `allIndexes()`; selection aggregation and Ctrl+A belong in the view/controller layer, while item attributes such as paths should be exposed through model roles where appropriate.
- **LibraryContentModel:** verify the boundary between tree presentation and `SongLibrary` filesystem/domain operations. Keep model enumeration responsibilities narrow and avoid introducing extra layers without a concrete need.
- **SD path access:** check whether `SDContentManagerView.qml` can obtain paths through an existing `QFileSystemModel` role or a dedicated model role instead of the `pathForIndex()` helper. Preserve the current QML-owned folder expansion state; expansion/collapse is view state and should not be moved into the source model.
- **PlaylistModel:** consider whether filesystem existence checks performed while evaluating roles should be cached and refreshed through model notifications. Treat this as a performance/design follow-up, not a reason for a broad rewrite.

Use the existing architecture as the guide: models expose data and stable roles; proxy models filter and sort; views/controllers own selection, expansion, and navigation state; application services/managers coordinate filesystem and domain commands. Do not remove `Q_INVOKABLE` mechanically—retain appropriate QML-facing commands on a controller/service facade.

Follow TDD for any behavior changes. Add tests for backend invariants, state transitions, model/view contracts, and interactions between collaborating objects; do not add tests that assert exact UI wording or translations. Update the relevant architecture and subsystem documentation as the boundaries are changed.
