# Engineering handoff

> Concise project checkpoint. Permanent engineering rules live in `AGENTS.md`; approved remaining work lives in `docs/ROADMAP.md`.

**Updated:** 2026-12-14  
**Integration branch:** `dev`  
**Active topic branch:** none  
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

## Next action

Continue with the next approved item in `docs/ROADMAP.md`; create a fresh topic branch from `dev` and follow TDD and the remote PR/CI workflow in `AGENTS.md`.
