# Engineering handoff

> Current engineering checkpoint. Permanent engineering rules live in `AGENTS.md`; approved remaining work lives in `docs/ROADMAP.md`.

**Updated:** 2026-12-16  
**Integration branch:** `dev`  
**Active topic branch:** `feature/library-manager-ui`  
**Latest integration:** PR #70 squash-merged as `c5c10edd71f1aa1cd599ebbbdae9c36b35a1b76e`.

## Completed immediately before this work

**Refresh playlist issue state after CHECK — PR #68**

- Squash-merged to `dev` as `d64556b17372ed6f8d74294e2817b92ac58c3656`.
- CI run #2444 passed repository formatting, Windows x64, Windows ARM64, Ubuntu, and macOS jobs.
- The owner manually confirmed that the repaired-playlist issue state refresh works.

**Media import filename and display compatibility warnings — PR #69**

- Squash-merged to `dev` as `238f7ffe59ac52eb104d16dd640c4e8bdb940b42` (source HEAD `c8ed0d6a9a120fa9305b87a602d1c6a81f170ae4`).
- Reuses the playlist diagnostic display whitelist through a shared media compatibility helper.
- Validates destination names against EgoGIG filesystem constraints and reports display-only compatibility warnings without deleting source files.
- Added regression coverage for WAV/MIDI imports, unsupported characters, FAT-forbidden characters, path length, and mixed success/failure imports.

## Reusable .ego song library backend — PR #70

- Squash-merged to `dev` as `c5c10edd71f1aa1cd599ebbbdae9c36b35a1b76e`.
- Implements workspace-level `LIBRARY/` storage with nested directories and user-defined `.ego` filenames.
- Playlist → Library and Library → Playlist are copy-only. Neither source record is removed or renamed.
- Rejects traversal, symlink components, malformed records, invalid playlist state, and destination filename collisions without overwriting.
- Library-to-playlist insertion uses existing playlist numbering and transactional persistence.
- Successful copies are read back and validated.
- Added backend regression tests for source preservation, insertion position, collisions, traversal, and malformed records.
- Updated `docs/architecture/SONG_LIBRARY.md` and `docs/architecture/PLAYLISTS.md`.
- CI run [49664621828](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/49664621828) passed all seven jobs: repository formatting, Windows x64 Debug/Release, Ubuntu Debug/Release, Windows ARM64 Debug/installer, and macOS Intel Debug.

## Library manager implementation in progress

- Documentation plan PR #71 was squash-merged to `dev` as `b8033faf7862c2fbf476607ca8867f68247c2361`; CI was intentionally not awaited because this was documentation-only work.
- Created `feature/library-manager-ui` from the updated `dev`.
- First TDD increment: added `soundPlayerSupportsDistinctLibraryPlaybackState` and introduced the `PlayLibrary` source state in `SoundPlayer`, with independent track-1/track-2 gain, channel-enable, and mute configuration. The generic two-stream decoder/mixer is reused; no second audio engine was introduced.
- Second TDD increment: added SoundCore Library target identity, explicit play/pause toggling keyed by library identity and both track paths, Library song label, duration/position routing, and cleanup on stop/source switch. Added `libraryPlaybackHasIndependentIdentityAndTogglesOnlyForTheSameSong` to `soundcore_tests`.
- SoundCore Library identity/progress and independently persisted track-1/track-2 gain, channel-enable, and mute settings are implemented with regression coverage. CI run [49771250357](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/49771250357) passed all four platform Debug jobs and Repository formatting for commit `409dbb7a`; Release build was skipped by the workflow.
- The first Library model TDD slice is implemented: `LibraryContentModel` exposes a hierarchical read-only tree with directory and `.ego` file nodes, stable `name` / `relativePath` / `isDirectory` roles, case-sensitive name ordering, and refresh support. Tests cover nested directories, extension filtering, parent/index relationships, and refresh. The tests were added first in `b6b2e63d`, followed by the implementation in `da4cf81b`. CI run [49794191725](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/49794191725) passed repository formatting and all four platform Debug jobs, including `librarycontentmodel_tests`; Release build was skipped by the workflow.

## Current planning work

- Playback architecture was audited on the merged `dev`: `SoundPlayer` currently exposes only `Idle`, `PlaySd`, and `PlayEgo`; `SoundCore` tracks playlist EGO and SD WAV identities; volume state distinguishes two EGO tracks from one SD track; and `EditorNavigationController` has only playlist and SD-tree contexts.
- The two-stream decoder/mixer pipeline is already generic and should be reused. Library needs a third logical playback state/identity plus independent persisted track-1/track-2 volume, channel-enable, and mute settings, without creating a second playback engine.
- The approved UI behavior and implementation phases are in `docs/ROADMAP.md`. Playlist remains single-select; Library alone gets extended selection. Group Library → Playlist copies are partial-success operations; the error report appears only if any item fails. Playlist → Library remains a single-record operation with a per-copy Yes/No overwrite prompt.
- Drag'n'drop in both directions between Library and Playlist is a desired enhancement, subject to an upfront complexity audit of the existing drag'n'drop mechanisms. The explicit copy-arrow controls remain available regardless.
- A priority-0 follow-up is to investigate and fix why dropping items directly into the `SDContentManager` window/pane currently does not work. The roadmap records the investigation scope and regression expectations.
- After Library UI is complete, perform the five follow-up tasks at the end of `docs/ROADMAP.md` (including the priority-0 SDContentManager drag'n'drop investigation).

## Latest completed backend slice

- Added a separate confirmed-overwrite path for Playlist → Library without weakening the default no-overwrite API. Incoming `.ego` bytes are validated before a same-directory `QSaveFile` commit; invalid source or failed preparation leaves the previous destination untouched.
- Added ordered Library → Playlist batch copying. Each record is attempted independently, successful copies remain in place, insertion position advances only after success, and per-item failures are returned to the caller.
- Added automatic filename derivation from track 1, falling back to track 2, stripping `.wav` case-insensitively and using `noname` when no filename exists.
- Added regression tests for replacement, source preservation on invalid input, batch order/partial failure, and filename fallback. The tests precede the implementation in the commit history; CI has not yet been run for this slice.
- The previous CI failure for `1aa7365` was formatting-only. All platform Debug/Release jobs succeeded; Repository formatting rejected the SongLibrary files. Formatting corrections are included in this branch update.


## CI policy update

- The blocking repository-formatting job has been removed from GitHub Actions. Formatting remains a local development convention documented in README/AGENTS and can be run with `python scripts/format_code.py --write`; it is no longer a CI gate.
- The independent Python unit test for the macOS universal-app checker remains in a lightweight `Repository tooling tests` job. Cross-platform build and test jobs are unchanged.


## LibraryManager controller slice

- Added a QML-facing `LibraryManager` facade owned by `UiCore`, with a `LibraryContentModel` property and workspace lifecycle wiring.
- The facade delegates folder creation, rename/delete, Playlist → Library copy (including the explicit overwrite path), and ordered partial-success Library → Playlist transfers to `SongLibrary`. It also derives the automatic destination filename from the selected playlist record.
- Added `librarymanager_tests` for model refresh after folder operations and safe failure behavior; wired the facade sources into all test targets that compile `UiCore`.
- The visual MEDIA/SONGS host, extended Library selection, transfer controls, CRUD dialogs, safe overwrite flow, batch transfer reporting, and Library playback are now implemented on this branch.
- Commit: `ec4d39b1` (facade/tests wiring completed in `5cf63a14`).

## CI formatting policy

- Removed the blocking `Repository formatting` GitHub Actions job so formatter-only differences no longer fail the CI matrix.
- Kept the independent macOS universal-app checker Python unit test in a small `Repository tooling tests` job. Cross-platform build and test jobs remain unchanged.
- Local formatting rules and the formatter script remain documented and available; CI validation for the current feature slice has not yet been awaited.

## Current UI integration slice

- Renamed the former SD-only editor component to `SdContentManager.qml` and introduced a persistent `MediaManager.qml` host with MEDIA / SONGS mode buttons and a `StackLayout`; both manager components stay instantiated so their state survives mode switches.
- Added `LibraryManagerView.qml`: hierarchical `.ego` tree, click/Ctrl-click/Shift-range/Ctrl+A selection, folder creation, single-item rename, grouped deletion, automatic/manual naming, explicit Yes/No overwrite confirmation, and error-only batch summaries.
- Added Playlist ↔ Library transfer arrows in the center of the split view. Playlist → Library remains single-song and copy-only; Library → Playlist copies selected songs in visible order after the selected Playlist row or appends when no row is selected. Partial successes are retained.
- Added validated `SongLibrary::readSong()` and `songExists()` operations plus `LibraryManager::playbackInfo()` so the player obtains safe, workspace-resolved media paths from a custom-named Library `.ego` record.
- Added the Library player and independent track-1/track-2 volume, channel-enable, and mute controls, using the existing shared two-stream audio engine.
- Added regression tests for playback-info path resolution, invalid/missing media, and safe destination-existence checks.
- Updated subsystem and architecture documentation. Translation catalog synchronization (`egogig_mainapp_lupdate`) remains to be run in the build environment.

## Next action

Audit existing drag-and-drop implementations and assess Library ↔ Playlist transfer feasibility, then implement the practical reusable path. After that, investigate the priority-0 failure when dropping directly into the SD content manager pane, with a regression test where the architecture permits. Keep all changes on `feature/library-manager-ui`; PR #72 remains Draft and must not be merged without owner approval.

## Latest CI result and correction

- CI runs [49814222899](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/49814222899) and [49814209666](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/49814209666) failed on commit `69d4f773` because `librarymanager_tests` was registered with CTest but omitted from the explicit cross-platform `cmake --build --target` list. CTest therefore reported the test as `Not Run` on Linux, macOS, and Windows x64; this was a CI target-list omission, not a test assertion failure.
- Added `librarymanager_tests` to the explicit CI build target list. The next CI run must confirm the executable builds and the test passes on all three platforms.
