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
- For a destination filename collision, show only a Yes/No confirmation (`Overwrite?`). The user explicitly confirms each overwrite; no apply-to-all option. A declined overwrite skips that item. Never overwrite without confirmation.
- If two items in the same batch target the same name, treat the later item as a collision and apply the same confirmation policy.
- Library bottom controls: `Add folder`, `Rename`, and `Delete`. Add folder creates beneath the current folder. Rename is available for one selected item; renaming a folder changes only that folder's name, not its contents. Delete supports selected files/folders after confirmation; deleting a folder removes its subtree. Playlist copies are unaffected.
- Automatic naming is controlled by a checkbox above the bottom controls. When enabled for Playlist → Library, use the first non-empty track path's filename, otherwise the second; remove the `.wav` extension. If neither track is linked, use `noname`. When disabled, ask for a filename for each song in a batch.
- Validate the resulting name and preserve existing data on every failed operation. The existing backend's no-overwrite contract must be extended only through an explicit, safely implemented overwrite path; do not weaken the default collision protection.

#### Architecture and implementation phases

1. Inspect current playback source identity, state ownership, SoundCore/SoundPlayer lifecycle, track volume routing, and EditorNavigationController behavior. Determine whether the audio backend already supports a third source cleanly; add it without duplicating playback engines or breaking the two existing sources.
2. Add failing C++ tests for library repository/model/controller operations: directory tree, .ego-only filtering, multi-selection transfer ordering, insertion-after-selected semantics, automatic filename derivation, conflict/overwrite safety, rename/delete, partial batch outcomes, and source preservation. Implement the smallest suitable QML-facing `LibraryManager` controller/model while keeping filesystem policy in C++ and reusing `SongLibrary`.
3. Add failing tests for the third playback source and independent track volume state/routing, including source switching, pause/resume, stop, decoder lifetime, and focus/keyboard routing. Implement only the missing backend capabilities.
4. Integrate the MEDIA/SONGS host and manager components into the main split view. Preserve media manager state and existing MEDIA behavior.
5. Implement the Library tree, selection, copy arrows, dialogs, bottom actions, automatic naming, and error-only batch report. Keep playlist single-selection unchanged.
6. Add the Library player and connect its explicit playback controls to the shared playback focus model. For multi-selection, play the first selected library record.
7. Update subsystem/architecture documentation, localization resources, onboarding references where appropriate, and HANDOFF. Run formatting and the full CI matrix before opening the PR.

### Four final polish tasks (after Library UI is complete)

1. Update the application introduction/tour with a step explaining LibraryManager and saving finished songs for future reuse.
2. Correct the wording of the dialog shown when fonts are unavailable on the target device.
3. Review all user-facing text for spelling, grammar, and punctuation in every supported language.
4. Perform a repository-wide final source-formatting pass. Update `.clang-format` and relevant QML/style rules to require a blank line between method implementations and between peer QML objects. In header files, group methods and members by logical responsibility while keeping them within their existing `public`, `protected`, or `private` sections (do not repeatedly alternate access sections). Within method implementations, keep logically connected operations together without blank lines; add blank lines between distinct groups of steps. Run formatters and CI after the rule change.
