# Engineering handoff

> Concise project checkpoint. Permanent engineering rules live in `AGENTS.md`; approved remaining work lives in `docs/ROADMAP.md`.

**Updated:** 2026-12-14  
**Integration branch:** `dev`  
**Active topic branch:** `refactor/settings-abstraction` (settings persistence boundary and Qt adapter)  
**Latest integration:** [PR #60 — Validate playlists when switching workspace](https://github.com/DIME-TILL-DEATH/EgoApp/pull/60), squash-merged to `dev`.

## Latest completed work

PR #59 completed the application-tour and usability stage:
- Localized first-run application tour and version-aware changelog dialog, with persisted state and Help-menu replay.
- Distinct tour guidance/highlighting for playlist playback volume and SD-library preview volume.
- Player name and current-work labels on separate lines.
- SD browser shows device-supported WAV tracks and same-basename MIDI sidecars; MP3 remains import-only and is converted to WAV.
- Full-tree SD drag-and-drop, with directory-specific delegate drops and SONGS-root fallback.
- Folder import handles source URLs with trailing separators.
- Workspace/playlist issue notifications are centralized; changelog presentation is a dedicated bounded, scrollable QML component.
- Firmware behavior for MIDI sidecars was checked against EgoGIG source commit `0de5fa0ed97411b39cc1c98e40972767b7006a4f` (development `main` snapshot; not a release-tag claim).

Validation: PR workflow [#49273407419](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/49273407419) completed successfully. macOS 15 Intel / Qt 6.7.3, Windows 11 ARM64 / Qt 6.12.1, Windows Server 2022 / Qt 6.12.1, Ubuntu 22.04 / Qt 6.12.1, Ubuntu Release build, Windows Release build, and Repository formatting all concluded `success`.

## Latest completed work

PR #60 restored eager, read-only validation of all playlists when a workspace is activated. Structural and media-link issues are aggregated immediately, affected playlist models expose `hasIssues`, and the playlist manager renders those names in red. Regression coverage verifies workspace switching, invalid/missing links, issue notification, and the model role. The squash merge is integrated into `dev`; the post-merge CI run is a duplicate validation of the merged commit, not a pending feature task.

## Active work

Settings abstraction and adapter organization. The existing `UiCoreSettingsStore` contract and QSettings implementation are being extracted from UiCore composition glue into `MainApplication/settings/`. Workspace path/bookmark persistence and rollback remain in `WorkspaceCoordinator`; language preference policy remains in `LocalizationService`. Preserve Qt's default QSettings organization/application identity, all existing keys, QVariant types, startup behavior, and injectable fakes. Adapter tests cover defaults, typed persistence, removal, and sync failure. The first CI run exposed that the explicit cross-platform test-target list omitted `settingsstore_tests`; the target is now included in that list, while the ARM64 job already builds all default targets.

## Next action

Re-run the PR CI matrix after adding `settingsstore_tests` to the explicit cross-platform build target list; inspect all platform results before declaring the extraction complete.
