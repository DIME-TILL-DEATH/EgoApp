# Engineering handoff

> Concise project checkpoint. Permanent engineering rules live in `AGENTS.md`; approved remaining work lives in `docs/ROADMAP.md`.

**Updated:** 2026-12-14  
**Integration branch:** `dev`  
**Active topic branch:** none  
**Latest integration:** [PR #61 — Extract application settings store module](https://github.com/DIME-TILL-DEATH/EgoApp/pull/61), squash-merged to `dev` (`f40d3cfa76b5e42b4db6f087e44b4a71ab27e301`).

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

PR #60 restored eager, read-only validation of all playlists when a workspace is activated. Structural and media-link issues are aggregated immediately, affected playlist models expose `hasIssues`, and the playlist manager renders those names in red. Regression coverage verifies workspace switching, invalid/missing links, issue notification, and the model role. The squash merge is integrated into `dev`.

PR #61 (squash-merge commit `f40d3cfa76b5e42b4db6f087e44b4a71ab27e301`) extracted the application settings persistence boundary into `MainApplication/settings/`:
- `UiCoreSettingsStore` is now a dedicated application-wide persistence port; `QtSettingsStore` is its production QSettings adapter.
- Workspace path/bookmark transaction and rollback policy stays in `WorkspaceCoordinator`; language preference policy stays in `LocalizationService`.
- The default adapter preserves Qt's organization/application identity and platform storage behavior. Existing keys and stored QVariant types are unchanged.
- Adapter regression tests cover missing-key defaults, typed persistence, removal, and sync failure.
- The explicit cross-platform CI build target list now includes `settingsstore_tests`.

Validation: PR #61 workflow [run #49318267355](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/49318267355) completed successfully with all 7 jobs: Windows 11 ARM64 / Qt 6.12.1, macOS 15 Intel / Qt 6.7.3, Windows Server 2022 / Qt 6.12.1, Ubuntu 22.04 / Qt 6.12.1, Ubuntu Release build, Windows Release build, and repository formatting.

## Active work

No active implementation task. PR #61 is integrated into `dev`; its documentation and CI evidence are recorded above.

## Next action

Review and agree on the next feature or refactor scope before adding it to the roadmap. The currently approved roadmap items are complete; do not invent or start a new feature without an approved scope.
