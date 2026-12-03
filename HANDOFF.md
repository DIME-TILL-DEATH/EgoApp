# Engineering handoff

> Краткий checkpoint текущей работы. Долговременные правила — в `AGENTS.md`, архитектурные контракты — в `docs/`.

**Updated:** 2026-12-03  
**Integration:** `dev`  
**Active branch:** `feat/stage-3-playlist-keyboard-navigation` (Stage 3 implementation in progress; based on `dev` at `edb81a1`)  
**Stage 1 PR:** [#29](https://github.com/DIME-TILL-DEATH/EgoApp/pull/29), squash-merge into `dev`  
**Stage 1 PR head before merge:** `fd6297b39231d561fa5abd5b3ffeaedc9d20d4bd`  
**Squash merge commit on `dev`:** [`8147914`](https://github.com/DIME-TILL-DEATH/EgoApp/commit/81479145151c51f58b9ebeca8e3b2ab17e3f9784)

## Состояние

- **Stage 1 — Local correctness and configuration fixes: complete.** PR #29 passed automated CI run [47133022723](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/47133022723) on the final PR head. Windows Server 2022, Windows 11 ARM64, Ubuntu 22.04, and macOS 15 Intel jobs all succeeded. The Windows ARM64 job also built the Release installer successfully. The separate generic Release build matrix job was skipped by this push workflow; do not treat it as verified.
- Owner confirmed that all four Stage 1 manual checks passed:
  1. Windows/Linux Release show version `1.1.14` in the window title and About dialog.
  2. System default language follows the changed OS locale after restart and when re-selected at runtime.
  3. A playback error produces exactly one dialog when both editor panels are instantiated.
  4. The MIDI picker remembers its folder independently of the WAV picker.
- Stage 1 changes: case-insensitive literal SD-tree prefix search; WAV import collision protection with a second check at commit; separate deletion safety and filesystem-failure reporting; MIDI dialog folder persistence; single playback-error presentation at application-window level; application version metadata from CMake; persistence and re-resolution of the System default language preference.
- Deletion-failure regression test uses an injected deterministic remove failure. The initial CI failure was caused by assuming removal of a non-empty directory must fail; CI demonstrated that assumption was platform-dependent. Production deletion behavior was not changed by this test fix.
- Local Qt builds/tests were not run in the hosted editing environment. Cross-platform CI is the automated evidence; the owner-side checks above cover the required OS/UI behavior.
- PR #28 (`fix: Windows release staging, app icon, and converter lifecycle`) is closed and merged into `dev` at `8698fd6`; its CI run `47102505683` passed.
- Linux Release artifacts (`EgoGIG.tar.gz` and `EgoGIG.deb`) are staged in the repository-level `deploy_linux/` directory, independently of the CMake build directory. CI checks this location.
- Windows ARM64 remains experimental: CI native compilation/tests/installer compilation only. No physical ARM64 device validation is available or planned; do not claim runtime support.
- Media watcher add/remove behavior was previously verified; do not request the deletion-button check again.
- Stage 0 baseline verification found that `dev` and `master` had diverged. The release-branch history is not being reconciled as part of the current work.

## Current stage

- **Stage 2 — Hierarchical playlist selection and management: complete.** PR #32 was accepted by the owner after manual review of the final interface. The feature provides a modal hierarchical playlist manager, explicit activation, nested creation/deletion, selection clearing/cancellation, and consistent visual styling.
- **Stage 3 — Playlist editor keyboard navigation: in progress.** Owner manual checks passed. CI run [47199318145](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/47199318145) confirmed the new target is now built and run on every platform, but `playlist_keyboard_navigation_tests` fails on Windows x64, Windows ARM64, Ubuntu, and macOS. The common failure is that the list does not own active focus when the test window is shown; the separate-control test also exposed that the key handler must be explicitly disabled while the list lacks active focus. The component now initializes `currentIndex` to `-1`, defers initial focus until it is attached to a visible window, and gates its Keys handlers on `activeFocus`. The test requests window activation before asserting focus. Re-run all CI jobs before treating Stage 3 as complete.
- The subsystem contract and durable implementation details remain in [`docs/architecture/PLAYLISTS.md`](docs/architecture/PLAYLISTS.md).

## Constraints

- Qt Multimedia is the primary audio path; SoX is legacy. Do not modify third-party SoX implementation.
- Preserve user data and the existing numbered `.ego` format.
- Workspace-rooted media paths in `.ego` retain their leading slash as a workspace-root marker, never host-root semantics.
- New behavior follows TDD; update applicable documentation in the same logical change.
- Create short-lived topic branches from `dev` for implementation and use PRs targeting `dev`; use squash merge. Do not merge without explicit owner approval.
- Windows x64 minimum: Windows 10 1809; ARM64 target remains experimental. Linux baseline: Ubuntu 22.04.
