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

## Remaining approved work

There are currently no remaining approved implementation items. Add the next feature or refactor here only after its scope and acceptance criteria have been agreed.
