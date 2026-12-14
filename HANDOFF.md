# Engineering handoff

> Concise project checkpoint. Permanent engineering rules live in `AGENTS.md`; approved remaining work lives in `docs/ROADMAP.md`.

**Updated:** 2026-12-15  
**Integration branch:** `dev`  
**Active topic branch:** `feature/main-window-layout-polish`  
**Latest integration:** [PR #62 — Reduce SD-card reads during playlist filesystem notifications](https://github.com/DIME-TILL-DEATH/EgoApp/pull/62), squash-merged to `dev` (`6b648da044e92e0db9126028adc70d97dc3d7c0c`).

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

## Latest integration: PlaylistService watcher optimization

PR #62 was squash-merged to `dev` as `6b648da044e92e0db9126028adc70d97dc3d7c0c`.
- Extracted shared `DirectoryTreeWatcher` for SONGS and PLAYLIST trees, with 500 ms debounce and bounded exponential retry (2–30 seconds) when watch registration is incomplete.
- Added metadata-only playlist directory enumeration. Filesystem refreshes no longer reopen existing numbered `.ego` records; only newly discovered playlist paths are loaded, while unchanged models retain identity.
- Added regression coverage for watcher event coalescing and directory enumeration without parsing malformed `.ego` records.
- Updated playlist/workspace architecture documentation and roadmap.

Validation: [PR workflow run #49398021268](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/49398021268) passed all 7 jobs: Ubuntu Qt tests, macOS Intel Qt tests, Windows Qt tests, Windows ARM64 tests/build, Ubuntu Release build, Windows Release build, and repository formatting.

## Active work

**Main-window layout polish** is in progress on `feature/main-window-layout-polish`:
- Move workspace selection into its own compact full-width row so its label is adjacent to the selector.
- Reserve enough width for the localized playlist-management action, keep an 8 px trailing inset between its right edge and the SplitView divider, and let the playlist path field use the remaining toolbar space. The CHECK and both Set link actions also keep an 8 px trailing inset from the editor divider. The SD-browser Filter label and Add folder action each have an 8 px leading inset.
- Keep the SD filter flexible while expand/collapse actions retain stable widths.
- Place both editors in a horizontal RowLayout containing narrow side volume controls and an adjustable playlist/SD-browser SplitView; reserve 736 px for the editors and set a 960 px main-window minimum width.
- Fix playlist toolbar, play-next, and track-link rows to compact heights so only the song list expands; fix the SD action row similarly.
- Keep player panels at least 88 px tall and play/pause/stop buttons at least 36 × 36 px so the transport remains visible at minimum window height.
- Both player panels use their own enabled-state-independent theme accent; active playback (including pause) uses a 3 px frame and inactive players use a 1 px frame. `PlayerPanel` remains enabled for consistent styling; its `controlsEnabled` property gates the transport buttons and seek slider. The EGO controls are disabled when no song is selected or the playlist is corrupted. Panel content is inset by 7 px so title labels clear the frame.
- Reduce side volume-control width by 25% versus the original width/18 allocation. Documentation is updated. PR #63 is open; the latest layout/player styling update is being prepared for CI. Manual rendering on macOS remains unverified.

The EGO player no longer disables its root item when playback is unavailable: only its transport and seek controls are disabled. The temporary `ApplicationWindow.window.palette` workaround has been removed; both players use the same local theme palette behavior. The playlist-management button now reserves a trailing inset from the SplitView divider. The CHECK and both Set link buttons reserve the same trailing inset; the SD-browser Filter label and Add folder button reserve a leading inset. All these insets, plus the EGO/WAV player alignment insets, use the shared `AppGlobals.editorEdgeInset` value (8 px).

Next action: inspect CI for the latest PR #63 commits and confirm the rendered layout at minimum window dimensions before squash merge.
