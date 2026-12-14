# Engineering handoff

> Concise project checkpoint. Permanent engineering rules live in `AGENTS.md`; approved remaining work lives in `docs/ROADMAP.md`.

**Updated:** 2026-12-14  
**Integration branch:** `dev`  
**Active topic branch:** `fix/eager-playlist-validation` (workspace playlist diagnostics and visual warning state)  
**Latest integration:** [PR #59 — Application tour and changelog](https://github.com/DIME-TILL-DEATH/EgoApp/pull/59), squash-merged after all required CI jobs passed.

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

## Active work

Restore eager read-only validation of every playlist when a workspace is activated. Aggregate structural and media-link diagnostics immediately, mark affected playlist models as having issues, and expose that state to the playlist-manager tree as a red label. Regression tests cover workspace switching, missing/invalid media paths, immediate issue notification, and the model role. The initial manual check exposed a UI ordering defect: workspace activation raised the main window after the diagnostics window was shown. The result window is now deferred and explicitly raised; the playlist-manager delegate supplies an explicit red text label. Regression fixtures use valid two-line `.ego` records so they exercise media-link validation rather than only parser errors. Implementation is on `fix/eager-playlist-validation`; CI evidence is pending.

## Next action

Run the PR CI matrix, resolve any failures, then refresh this handoff with the verified result.
