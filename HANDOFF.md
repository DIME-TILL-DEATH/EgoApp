# Engineering handoff

> Краткий checkpoint текущей работы. Долговременные правила — в `AGENTS.md`, архитектурные контракты — в `docs/`.

**Updated:** 2026-12-04  
**Integration branch:** `dev`  
**Working branch:** `stage-5-selection-aware-navigation`  
**Branch baseline:** [`5ee42b1`](https://github.com/DIME-TILL-DEATH/EgoApp/commit/5ee42b1c7f554dfcf59a6b4f18842d2ff0cbd7b0)  
**Active work:** Stage 5 (implementation in progress; keyboard-navigation test harness fix pending CI)

## Completed stages

- **Stage 0 — Working baseline:** complete; `dev` and `master` reviewed and the execution plan reconciled.
- **Stage 1 — Local correctness and configuration fixes:** complete; PR [#29](https://github.com/DIME-TILL-DEATH/EgoApp/pull/29) merged into `dev`.
- **Stage 2 — Hierarchical playlist selection and management:** complete; PR [#32](https://github.com/DIME-TILL-DEATH/EgoApp/pull/32) merged into `dev`; owner accepted the final interface.
- **Stage 3 — Playlist editor keyboard navigation:** complete; PR [#33](https://github.com/DIME-TILL-DEATH/EgoApp/pull/33) squash-merged into `dev` at [`40381cf`](https://github.com/DIME-TILL-DEATH/EgoApp/commit/40381cfda972ccdbf070344999ee2d9107442648). CI run [47210434581](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/47210434581) passed all six jobs, including Qt Quick tests on Ubuntu, macOS, Windows x64, and Windows ARM64. The owner confirmed the required manual keyboard/focus checks.
- **Stage 4 — MediaImportService extraction:** complete; PR [#34](https://github.com/DIME-TILL-DEATH/EgoApp/pull/34) squash-merged into `dev` at [`aff4ba2`](https://github.com/DIME-TILL-DEATH/EgoApp/commit/aff4ba22c3e3e0e6af79e9043588859c5adea4d5). CI run [47219345843](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/47219345843) passed the Linux, macOS, Windows x64, and Windows ARM64 build/test jobs. The owner confirmed a representative import to removable media and verified the files are visible in the device workflow.

## Active stage

Stage 5 — selection-aware playback and unified keyboard navigation. The shared navigation controller, selection-triggered playback, Tab/Up/Down/Space routing, Hotkeys updates, and controller regression tests are implemented on the working branch.

CI run [47321350339](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/47321350339) for HEAD `0c27e40` built the application successfully, and all test targets except `playlist_keyboard_navigation_tests` passed. The failing test reports a QML `ReferenceError: navigationController is not defined` in the harness root key handler; consequently playlist navigation is not dispatched and the selection remains at -1. The controller-routing test still failed: the root Rectangle's Keys handler did not receive arrow keys because the focused ListView handles them first. The same placement would make the production GridLayout router unreliable. Key routing is now attached directly to the focused navigation items (playlist ListView and SD TreeView), with both editors receiving the shared controller from Main.qml. The harness mirrors this focus-local routing. CI is pending; manual interaction checks remain pending. Manual interaction checks also remain pending.

## Project constraints

- Preserve user data and the existing numbered `.ego` format.
- `.ego` media paths are rooted at the selected workspace; a leading slash is a workspace-root marker, never a host-filesystem root.
- Qt Multimedia is the primary audio path; SoX is legacy. Do not modify third-party SoX implementation.
- New behavior follows TDD; keep applicable documentation in sync.
- Use short-lived topic branches from `dev` and PRs targeting `dev`; squash-merge only with explicit owner approval.
- Windows x64 minimum: Windows 10 1809; ARM64 remains experimental. Linux baseline: Ubuntu 22.04.
