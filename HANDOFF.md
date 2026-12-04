# Engineering handoff

> Краткий checkpoint текущей работы. Долговременные правила — в `AGENTS.md`, архитектурные контракты — в `docs/`.

**Updated:** 2026-12-04  
**Integration branch:** `dev`  
**Active work:** Stage 4 — MediaImportService extraction on `feature/media-import-service` (based on `dev` at `7b2f442`; draft PR [#34](https://github.com/DIME-TILL-DEATH/EgoApp/pull/34), CI pending).

## Completed stages

- **Stage 1 — Local correctness and configuration fixes:** complete; PR [#29](https://github.com/DIME-TILL-DEATH/EgoApp/pull/29) merged into `dev`.
- **Stage 2 — Hierarchical playlist selection and management:** complete; PR [#32](https://github.com/DIME-TILL-DEATH/EgoApp/pull/32) merged into `dev`; owner accepted the final interface.
- **Stage 3 — Playlist editor keyboard navigation:** complete; PR [#33](https://github.com/DIME-TILL-DEATH/EgoApp/pull/33) squash-merged into `dev` at [`40381cf`](https://github.com/DIME-TILL-DEATH/EgoApp/commit/40381cfda972ccdbf070344999ee2d9107442648). CI run [47210434581](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/47210434581) passed all six jobs, including Qt Quick tests on Ubuntu, macOS, Windows x64, and Windows ARM64. The owner confirmed the required manual keyboard/focus checks.

## Active stage

Stage 4 — MediaImportService extraction. Existing `sdcontentmodel_tests` cover SONGS default creation, import destination selection, MIDI partial writes/read/commit failures, source preservation, WAV output failures, collisions, and mixed-batch partial success. Refactor those tested paths behind the service while keeping decoder lifecycle and QML-facing model state in SdContentModel. Current branch baseline: `7b2f442`.

## Project constraints

- Preserve user data and the existing numbered `.ego` format.
- `.ego` media paths are rooted at the selected workspace; a leading slash is a workspace-root marker, never a host-filesystem root.
- Qt Multimedia is the primary audio path; SoX is legacy. Do not modify third-party SoX implementation.
- New behavior follows TDD; keep applicable documentation in sync.
- Use short-lived topic branches from `dev` and PRs targeting `dev`; squash-merge only with explicit owner approval.
- Windows x64 minimum: Windows 10 1809; ARM64 remains experimental. Linux baseline: Ubuntu 22.04.
