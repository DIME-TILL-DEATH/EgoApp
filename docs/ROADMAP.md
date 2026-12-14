# Roadmap

This document contains approved future work only. It is intentionally ordered to reduce dependencies and keep each change independently reviewable; the order is a working sequence, not a priority ranking.

## Completed roadmap work

### 1 Onboarding and release communication

**Status:** Completed and integrated via [PR #59](https://github.com/DIME-TILL-DEATH/EgoApp/pull/59).

- Added the localized first-run application tour and version-aware changelog dialog, including persisted completion/acknowledgement state and Help-menu replay.
- Clarified playlist playback versus SD-library preview volume in separate tour steps; player panels show player and current-work labels on separate lines.
- SD browser displays device-supported WAV tracks and their same-basename MIDI sidecars; MP3 remains an import-only source format converted to WAV.
- Added full-tree drag-and-drop to SONGS while preserving directory-specific delegate drops; corrected folder imports from URLs with trailing separators.
- Restored centralized workspace/playlist issue notifications and extracted the bounded, scrollable changelog dialog.
- Regression coverage includes onboarding content/state, media filtering/import behavior, and related model/UI contracts.
- CI passed on macOS 15 Intel / Qt 6.7.3, Windows 11 ARM64 / Qt 6.12.1, Windows Server 2022 / Qt 6.12.1, Ubuntu 22.04 / Qt 6.12.1, both Ubuntu and Windows Release builds, and repository formatting in [PR workflow run #49273407419](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/49273407419).

### 2 Settings abstraction and adapter organization

**Status:** Completed and integrated into `dev` via [PR #61](https://github.com/DIME-TILL-DEATH/EgoApp/pull/61) (squash commit `f40d3cfa76b5e42b4db6f087e44b4a71ab27e301`). All 7 PR CI jobs passed.

**Goal:** Isolate application settings persistence from workspace and UI composition without changing stored keys, values, or startup behavior.

- Extracted the `UiCoreSettingsStore` contract and `QtSettingsStore` QSettings adapter into `MainApplication/settings/`.
- Kept workspace path/bookmark transaction and rollback policy in `WorkspaceCoordinator`; language preference policy remains in `LocalizationService`.
- Preserved Qt's default QSettings organization/application identity and platform storage location, existing keys, QVariant types, startup behavior, and injectable fakes.
- Added adapter tests for missing-key defaults, typed persistence, removal, and sync failure.
- Added `settingsstore_tests` to the explicitly enumerated cross-platform CI test targets.
- Updated [architecture documentation](ARCHITECTURE.md) with the module boundary and responsibility split.

**Validation:** [PR #61 workflow run #49318267355](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/49318267355) completed successfully: Windows 11 ARM64 / Qt 6.12.1, macOS 15 Intel / Qt 6.7.3, Windows Server 2022 / Qt 6.12.1, Ubuntu 22.04 / Qt 6.12.1, Ubuntu Release build, Windows Release build, and repository formatting (7/7 jobs).

## Completed roadmap work

### 3 Playlist filesystem watcher and incremental discovery

**Status:** Completed and integrated into `dev` via [PR #62](https://github.com/DIME-TILL-DEATH/EgoApp/pull/62) (squash commit `6b648da044e92e0db9126028adc70d97dc3d7c0c`). All 7 PR CI jobs passed.

**Goal:** Reduce SD-card I/O caused by filesystem notifications while preserving external playlist/media change detection and model identity.

- Extract the duplicated media/playlist directory watching, debounce, watch-set reconciliation, and fallback retry policy into a shared `DirectoryTreeWatcher`.
- Debounce filesystem notifications at 500 ms.
- Retry incomplete watcher registration with bounded exponential backoff (2, 4, 8, 16, then 30 seconds).
- Separate playlist-directory discovery from parsing numbered `.ego` files. A notification must not load existing playlists' song records merely to compare directory identifiers.
- Reconcile additions/removals/renames while preserving models for unchanged playlist paths; load song records only for newly discovered playlists.
- Cover watcher coalescing, watch registration retry, directory reconciliation, and no-reload behavior for unchanged playlists with regression tests.
- Updated playlist/workspace architecture documentation and HANDOFF with verified behavior and CI evidence.

**Acceptance criteria:** Existing playlist `.ego` files are not read during a directory-only refresh; new playlists are loaded once; removed/renamed paths are reconciled; media changes do not cause playlist record reads; filesystem watcher fallback remains bounded and does not poll continuously.

**Validation:** [PR #62 workflow run #49398021268](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/49398021268) completed successfully across all 7 jobs, including macOS/Windows/Ubuntu tests, Windows ARM64 validation, Release builds, and formatting.

## Approved implementation work

### Main-window layout polish

**Status:** In progress on `feature/main-window-layout-polish`.

- Group the Workspace label and selector in one compact full-width row.
- Reserve sufficient width for the localized playlist-management button; keep the playlist path field flexible.
- Keep SD-library filter controls inside their own toolbar area without encroaching on the playlist editor.
- Place the playlist/SD-browser SplitView in a RowLayout with an explicit combined minimum width.
- Give the playlist song list the flexible vertical space; keep playlist actions and track-link rows compact.
- Give player panels and transport buttons explicit minimum sizes so they remain visible at minimum window height.
- Use the same theme accent for both player frames; active playback (including pause) uses a 3 px frame and inactive players use a 1 px frame. Keep the panel root enabled and expose `controlsEnabled` to gate only the transport buttons and seek slider. The EGO controls are disabled when no song is selected or the playlist is corrupted. Inset player content so title labels clear the frame.
- Keep playback behavior unchanged.

### 1 Workspace startup discovery and rollback cleanup

**Status:** Approved; not started.

- Extract the repeated saved-workspace rollback sequence into `resetSavedWorkspace()`.
- Use the existing asynchronous discovery path for startup discovery, preserving result validation, cancellation, and selection behavior.

### 3 MIDI settings file boundary

**Status:** Approved; low priority; not started.

- Extract binary parsing, serialization, validation, and Program Change value conversion into a pure `MidiSettingsFile` component.
- Preserve reserved bytes and the independent atomic-save behavior of `ctrl.ego` and `midi_map.ego`.

### 4 Dependency-constructor consolidation

**Status:** Approved; low priority; not started.

- Consolidate test/production dependency injection around the existing dependency structures where this reduces overloads without obscuring ownership or lifetime contracts.
