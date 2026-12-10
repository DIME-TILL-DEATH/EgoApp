# Engineering handoff

> Concise project checkpoint. Permanent engineering rules live in `AGENTS.md`; subsystem contracts live in `docs/`.

**Updated:** 2026-12-10  
**Integration branch:** `dev`  
**Active topic branch:** `fix/external-playlist-directory-refresh`  
**Active PR:** [#53](https://github.com/DIME-TILL-DEATH/EgoApp/pull/53), CI run 48509305351 failed; fixing create-without-selection regression

## Current state

- Playlist refactor is complete and squash-merged via [PR #52](https://github.com/DIME-TILL-DEATH/EgoApp/pull/52) into `dev`.
- Active work: event-driven discovery of externally created playlist directories. Existing PlaylistModel instances and the active playlist selection must remain stable when new directories are discovered.
- MIDI Settings Window is complete and squash-merged via [PR #51](https://github.com/DIME-TILL-DEATH/EgoApp/pull/51) into `dev`.
- Squash merge commit: `47952324ddabc5ad3419f5174d0882f06e028c37` (`feat: add MIDI settings window (#51)`).
- The feature adds a top-level MIDI menu and dedicated `MidiSettingsWindow`; it reads/writes firmware `ctrl.ego` (32 bytes) and `midi_map.ego` (256 bytes) in the active workspace root.
- The controller validates exact file layouts and defined values, preserves reserved bytes, rejects symlinks/malformed files, uses in-memory zero defaults for missing files, and saves each file independently through sibling `QSaveFile` transactions. The pair is not cross-file atomic.
- The UI has one Save action, song selector 1–99, reactive mapping controls, reload-on-open behavior, Save / Discard / Cancel close confirmation, and a permanently visible centered firmware compatibility notice for EgoGIG 1.04.01+.
- Regression coverage includes binary layout/persistence and QML interaction/reload/unsaved-close behavior. The QML integration test resolves the dynamic Repeater delegate through `itemAt(0)`.
- The last full CI run before merge, [48351684483](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/48351684483), passed: Ubuntu 22.04, Windows x64, Windows ARM64, and macOS 15 each passed all 20 tests; Linux and Windows Release builds and repository formatting passed.
- The deprecated implicit QML `index` handler warning was fixed and regression-tested. macOS `TSMSendMessageToUIServer` diagnostics were assessed as Cocoa/Text Services Manager messages without evidence of an application-level MIDI failure; do not mask them globally.
- Roadmap item 1 (MIDI settings window) has been completed and removed from `docs/ROADMAP.md`; remaining approved work is renumbered there.

## Validation

- PR #53 initial CI run [48494815349](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/48494815349): formatting and both Release builds passed. All four test matrices failed in `playlistReloadClearsBorrowedSelectionBeforePublishingWorkspaceChange()`; the new service and integration discovery tests passed. Root cause: app-owned creation had been changed from full reload to additive discovery, extending the lifetime of prior PlaylistModel instances. Commit `8d53cf63` restored full reload for app-owned creation while keeping external watcher discovery additive.
- PR #53 follow-up CI run [48509305351](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/48509305351): formatting passed; all four platform test matrices failed only in `UiCoreTests::playlistManagerBuildsHierarchyAndCreatesNamesWithinSelectedFolder()` at the assertion that no playlist is active after creation. Root cause: `UiCore::createPlaylist()` called `setCurrentPlaylistIndex(-1)`, whose API clamps to the first available playlist. The follow-up fix removes this implicit selection and strengthens the test to assert the index remains -1; docs now state that activation requires the explicit Select action. Awaiting the next CI run.

- PR #52: CI run [48416599860](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/48416599860) passed Ubuntu 22.04, Windows Server 2022, Windows 11 ARM64, macOS 15, and repository formatting. The optional Release build matrix job was skipped by workflow configuration.
- PR #51: all four platform test matrices passed 20/20 tests; formatting and both Release build jobs passed in CI run `48351684483`.
- Squash merge verified: PR #51 is closed with `merged=true`; merge commit `47952324ddabc5ad3419f5174d0882f06e028c37`.

## Project invariants

- Preserve user data and the existing numbered `.ego` format.
- `.ego` media paths are rooted at the selected workspace; a leading slash is a workspace-root marker, never a host-filesystem root.
- Qt Multimedia is the primary audio path; SoX is legacy. Do not modify third-party SoX implementation.
- `WavHeader` is a SoX-independent shared library used by both the main application and legacy converter.
- New behavior follows TDD. Keep tests and affected documentation in the same coherent change.
- Use short-lived topic branches from `dev`, PRs targeting `dev`, and squash merge by default.
- Windows x64 minimum: Windows 10 1809; Windows ARM64 remains experimental. Linux baseline: Ubuntu 22.04.
- CMake minimum: 3.25 for all supported Qt configurations.

## Next action

Validate the create-without-selection regression fix in PR #53 and rerun the full CI matrix; do not merge without explicit owner approval. Settings abstraction and adapter organization remains roadmap item 2. External-tool and localization source layout remains unchanged for now.
