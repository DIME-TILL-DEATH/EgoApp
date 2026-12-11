# Engineering handoff

> Concise project checkpoint. Permanent engineering rules live in `AGENTS.md`; subsystem contracts live in `docs/`.

**Updated:** 2026-12-11  
**Integration branch:** `dev`  
**Active topic branch:** `feat/native-platform-menu`  
**Active PR:** [#57](https://github.com/DIME-TILL-DEATH/EgoApp/pull/57)

## Current state

- Native application menu integration is being implemented on `feat/native-platform-menu`. The current Qt 6.7.3 macOS baseline predates native support in Qt Quick Controls `MenuBar`, so the implementation uses `Qt.labs.platform.MenuBar` with `QApplication` for its Widgets fallback. The UI remains QML. Automated validation and platform behavior are pending CI/runtime checks.
- Playlist refactor (roadmap item 3) is complete and squash-merged via [PR #52](https://github.com/DIME-TILL-DEATH/EgoApp/pull/52) into `dev`.
- MIDI Settings Window is complete and squash-merged via [PR #51](https://github.com/DIME-TILL-DEATH/EgoApp/pull/51) into `dev`.
- Squash merge commit: `47952324ddabc5ad3419f5174d0882f06e028c37` (`feat: add MIDI settings window (#51)`).
- The MIDI feature adds a top-level MIDI menu and dedicated `MidiSettingsWindow`; it reads/writes firmware `ctrl.ego` (32 bytes) and `midi_map.ego` (256 bytes) in the active workspace root.
- The MIDI controller validates exact file layouts and defined values, preserves reserved bytes, rejects symlinks/malformed files, uses in-memory zero defaults for missing files, and saves each file independently through sibling `QSaveFile` transactions. The pair is not cross-file atomic.
- The MIDI UI has one Save action, song selector 1–99, reactive mapping controls, reload-on-open behavior, Save / Discard / Cancel close confirmation, and a permanently visible centered firmware compatibility notice for EgoGIG 1.04.01+.
- MIDI regression coverage includes binary layout/persistence and QML interaction/reload/unsaved-close behavior. The QML integration test resolves the dynamic Repeater delegate through `itemAt(0)`.
- External playlist-directory discovery is complete and merged via [PR #53](https://github.com/DIME-TILL-DEATH/EgoApp/pull/53) into `dev`.
- External playlist directory discovery and rename/deletion reconciliation are complete and merged via [PR #54](https://github.com/DIME-TILL-DEATH/EgoApp/pull/54), commit [7310535](https://github.com/DIME-TILL-DEATH/EgoApp/commit/731053598e64e068a36fe3759dcd33b154a99632). Successful scans reconcile the full path set while retaining models for unchanged paths.
- App-owned playlist creation/deletion retain their established full-reload lifecycle. Creating a playlist does not implicitly select it; activation requires a double-click on its row or the explicit Select action.
- Regression coverage includes root/nested/deep directory discovery, external rename of active and inactive playlists, removal of stale identifiers, and preservation of unrelated active model/index state.
- PR #53 follow-up fixes restored full reload for app-owned creation and ensured playlist creation does not implicitly activate a playlist. The PR is closed and merged; its earlier failing CI runs were followed by the fixes.
- PR #54 CI run [48553969951](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/48553969951) passed macOS 15 Intel, Ubuntu 22.04, Windows Server 2022, Windows 11 ARM64, and repository formatting. The optional Release build matrix job was skipped by workflow configuration.
- PR #51 CI run [48351684483](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/48351684483) passed all four platform test matrices (20/20 tests each), formatting, and both Release build jobs.
- Playlist-manager double-click activation is complete and merged via [PR #55](https://github.com/DIME-TILL-DEATH/EgoApp/pull/55). Single-click remains a pending selection; double-click and the Select button share the same activation path. The QML integration regression resolves the virtualized TreeView delegate through `TreeView.itemAtIndex()`.
- The current feature is built-in WAV import phase progress: one real decode progress bar and switches its status text to file saving during synchronous WAV header finalization/flush/atomic commit. The extra save progress bar and worker-thread/QObject-affinity machinery were removed because QSaveFile exposes no meaningful save percentage. A slow filesystem commit may briefly block the UI. PR #56 is under CI validation.
- A separate macOS packaging utility is being added on `chore/macos-universal-app-check`: `scripts/check_macos_universal_app.py` recursively checks Mach-O images and embedded static archives in an `.app` bundle for both `arm64` and `x86_64` slices. Unit tests use mocked macOS tools and run in CI; checking a real packaged bundle remains a manual macOS validation step.

## Validation

- PR #53 initial CI run [48494815349](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/48494815349): formatting and both Release builds passed; all four test matrices exposed a regression in `playlistReloadClearsBorrowedSelectionBeforePublishingWorkspaceChange()`. Commit `8d53cf63` restored full reload for app-owned creation while keeping external watcher discovery additive.
- PR #53 follow-up CI run [48509305351](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/48509305351): formatting passed; all four platform test matrices exposed the create-without-selection regression. The fix removed the implicit selection change and strengthened the test to assert the current index remains -1.
- PR #54 CI run [48553969951](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/48553969951): macOS 15 Intel, Ubuntu 22.04, Windows Server 2022, Windows 11 ARM64, and formatting passed; optional Release build matrix skipped.
- PR #53 was subsequently merged as [`8a20c6f`](https://github.com/DIME-TILL-DEATH/EgoApp/commit/8a20c6f2dd91a24d8635fc9f12d06a71f1f2abbf). Its merge commit contained unresolved conflict markers in this handoff; those markers have been removed and the status reconciled here.
- PR #52: CI run [48416599860](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/48416599860) passed Ubuntu 22.04, Windows Server 2022, Windows 11 ARM64, macOS 15, and repository formatting. The optional Release build matrix job was skipped by workflow configuration.
- PR #51: all four platform test matrices passed 20/20 tests; formatting and both Release build jobs passed in CI run [48351684483](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/48351684483).

- PR #55 CI run [48576406507](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/48576406507) passed after the QML integration test was changed to retrieve the virtualized delegate through `TreeView.itemAtIndex()`.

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

Validate the native-menu PR across the platform test matrices, formatting, and Release builds; distinguish CI coverage from manual runtime verification on macOS and Linux desktop environments. Do not merge until the owner explicitly asks.
