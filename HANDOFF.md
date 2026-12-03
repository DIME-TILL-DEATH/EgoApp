# Engineering handoff

> Краткий checkpoint текущей работы. Долговременные правила — в `AGENTS.md`, архитектурные контракты — в `docs/`.

**Updated:** 2026-12-03  
**Integration:** `dev`  
**Active branch:** `feature/stage-2-playlist-manager` (Stage 2 implementation in PR #32)  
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

## Approved work plan

The owner approved the ordered stages in [`docs/ROADMAP.md`](docs/ROADMAP.md). Stages 0 and 1 are complete. **Current: Stage 2 — hierarchical playlist selection and management.** Do not add a separate dependency matrix or reorder stages.

At the end of each stage:
- record exact automated test/build/CI evidence and limitations;
- prepare only the minimal owner manual checklist for subjective UI behavior or hardware/OS behavior not covered by automation;
- distinguish owner-pending checks from checks actually completed.

## Stage 2 implementation checkpoint

The previous draft on `feature/stage-2-hierarchical-playlists` was abandoned at the owner's request and its PR was closed without merging. The replacement design uses a dedicated modal `PlaylistManagerDialog.qml`, a hierarchical tree model exposed by UiCore, and explicit pending selection. The modal overlay is configured in `Main.qml` as `#E6000000` (approximately 90% opaque black); outside clicks do not close the dialog. The tree model exposes the standard `display` role plus playlist path/index/name roles; clicked rows are highlighted. The adjacent Select button activates the pending playlist. Creation opens a separate name-entry dialog; no selection means `PLAYLIST/` root, and creation itself does not activate the new playlist. Delete is enabled only for a selected node and confirms recursive subtree deletion. `PlaylistModel` exposes `playlistPath` and `playlistName` as QML properties so the main editor can show the active playlist path. Regression coverage checks the model display role, QML identity properties, hierarchy, same-name playlists in separate branches, path-name rejection, inactive-after-create behavior, and active-subtree deletion. English/Russian UI translations and `docs/architecture/PLAYLISTS.md` are updated. PR #32: https://github.com/DIME-TILL-DEATH/EgoApp/pull/32. Owner-side macOS Qt 6.7.3 testing exposed additional QML issues in the playlist manager: redeclaration of built-in TreeViewDelegate properties, missing delegate row initialization, use of a nonexistent `TreeView.currentIndex`, and nested-dialog implicit-size/layout loops. The delegate now reads `model.display`, relies on inherited delegate properties, and uses an `ItemSelectionModel` for current/selected state. Dialog content uses fixed geometry without Qt Quick Layouts; nested dialogs have explicit widths and bounded content sizing. These corrections require a fresh CI run and another owner-side macOS startup/UI check. Owner confirmed that the playlist manager starts and opens without the previously reported QML/layout errors. The owner-requested visual refinements are implemented in the feature branch: stronger blue tree-row styling, full-width rows, bordered active/pending playlist paths, explicit Clear selection and Cancel actions, and explicit overlay parenting for the manager dialog. The latest owner-requested polish increases the modal overlay opacity to 90%, balances the bottom actions between left and right groups, and gives player panels the same rounded highlight border as playlist path fields. CI and owner verification of these latest refinements remain pending.

## Constraints

- Qt Multimedia is the primary audio path; SoX is legacy. Do not modify third-party SoX implementation.
- Preserve user data and the existing numbered `.ego` format.
- Workspace-rooted media paths in `.ego` retain their leading slash as a workspace-root marker, never host-root semantics.
- New behavior follows TDD; update applicable documentation in the same logical change.
- Create short-lived topic branches from `dev` for implementation and use PRs targeting `dev`; use squash merge. Do not merge without explicit owner approval.
- Windows x64 minimum: Windows 10 1809; ARM64 target remains experimental. Linux baseline: Ubuntu 22.04.
