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
- Group transfers should also be available through drag'n'drop in both directions (Library → Playlist and Playlist → Library), if practical. Before committing to the interaction, inspect the existing drag'n'drop implementations and estimate the complexity, especially selection payloads, drop targets/insertion position, overwrite confirmation, and partial-failure reporting. Prefer reusing established mechanisms and shared transfer operations rather than introducing a parallel transfer path. Keep the arrow buttons as explicit, accessible alternatives.
- Library bottom controls: `Add folder`, `Rename`, and `Delete`. Add folder creates beneath the current folder. Rename is available for one selected item; renaming a folder changes the directory's own name/path while leaving its contained items and contents unchanged. Delete supports selected files/folders after confirmation; deleting a folder removes its subtree. Playlist copies are unaffected.
- Automatic naming is controlled by a checkbox above the bottom controls. When enabled for Playlist → Library, use the first non-empty track path's filename, otherwise the second; remove the `.wav` extension. If neither track is linked, use `noname`. When disabled, ask for a filename for that single selected playlist song.
- Validate the resulting name and preserve existing data on every failed operation. The existing backend's no-overwrite contract must be extended only through an explicit, safely implemented overwrite path; do not weaken the default collision protection.

#### Architecture and implementation phases

1. Playback audit completed against `dev`: `SoundPlayer::State` currently has only `Idle`, `PlaySd`, and `PlayEgo`; `SoundCore` tracks playlist-EGO and SD-WAV identities only; volume/mute/channel settings distinguish EGO's two tracks from SD's single track; and `EditorNavigationController` routes only playlist and SD-tree contexts. The decoder/mixer pipeline itself already handles two concurrent tracks generically, so do not create a second player/decoder engine. Add a distinct `PlayLibrary` playback identity and independently persisted Library track-1/track-2 gain, channel-enable, and mute state; extend SoundCore target identity, metadata, progress, pause/resume, stop, and source-switch handling. Add a third navigation context for Library while preserving explicit-play-only semantics.
2. `LibraryContentModel` builds the nested directory / `.ego` tree, filters other extensions, exposes stable roles, and refreshes without partially replacing the current tree on enumeration failure. `SongLibrary` now has tested safe rename/delete operations for individual records and folders; rename refuses collisions and invalid song extensions, while recursive folder deletion rejects symbolic links and special files. The backend now has a separate confirmed-overwrite API using `QSaveFile`, an ordered partial-success Library-to-Playlist batch API, and automatic filename derivation (track 1, then track 2, strip `.wav`, otherwise `noname`). Regression tests cover successful replacement, invalid-source preservation, batch order/partial failure, and filename fallback. The default no-overwrite API remains unchanged. The QML-facing `LibraryManager` controller is implemented and exposed through `UiCore`; it wraps `LibraryContentModel` and the tested `SongLibrary` operations, including partial-success multi-record transfers. Next integrate the persistent MEDIA/SONGS UI host, Library tree selection, copy controls, dialogs, and player, keeping filesystem policy in C++.
3. Add failing tests for `PlayLibrary` and its independent two-track volume/channel/mute state, including source switching between playlist EGO, Library EGO, and SD WAV; pause/resume, stop, decoder lifetime, progress/metadata routing, and focus/keyboard routing. Implement only the missing backend capabilities, reusing the existing two-stream mixer.
4. Integrate the MEDIA/SONGS host and manager components into the main split view. Preserve media manager state and existing MEDIA behavior.
5. Implement the Library tree, selection, copy arrows, dialogs, bottom actions, automatic naming, and error-only batch report. Keep playlist single-selection unchanged.
6. Add the Library player and two independent track volume controls, reusing the existing `PlayerPanel` and `VolumeControl` building blocks where practical. Connect explicit playback controls to the shared playback focus model. For multi-selection, play the first selected library record in visible/model order; selection itself must never start playback.
7. Update subsystem/architecture documentation, localization resources, onboarding references where appropriate, and HANDOFF. Run the repository formatter locally as part of the final source pass and run the cross-platform build/test CI matrix before opening the PR. GitHub Actions no longer has a blocking formatting job; formatting remains a documented local convention.

### Final polish and follow-up tasks (after Library UI is complete)

0. Investigate why drag'n'drop does not work when dropping items directly into the `SDContentManager` window/pane. Trace the existing drag source, accepted MIME/payload types, drop handlers, and target geometry; identify the root cause, add a regression test where the architecture permits, and fix it without breaking existing SD-tree drag'n'drop behavior.
1. Update the application introduction/tour with a step explaining LibraryManager and saving finished songs for future reuse.
2. Correct the wording of the dialog shown when fonts are unavailable on the target device.
3. Review all user-facing text for spelling, grammar, and punctuation in every supported language.
4. Perform a repository-wide final source-formatting pass. Update `.clang-format` and relevant QML/style rules to require a blank line between method implementations and between peer QML objects. In header files, group methods and members by logical responsibility while keeping them within their existing `public`, `protected`, or `private` sections (do not repeatedly alternate access sections). Within method implementations, keep logically connected operations together without blank lines; add blank lines between distinct groups of steps. Run formatters and CI after the rule change.
