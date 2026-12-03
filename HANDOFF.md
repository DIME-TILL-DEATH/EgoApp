# Engineering handoff

> Краткий checkpoint текущей работы. Долговременные правила — в `AGENTS.md`, архитектурные контракты — в `docs/`.

**Updated:** 2026-12-03  
**Integration:** `dev`  
**Active branch:** `feature/stage-2-hierarchical-playlists` (Stage 2 implementation in progress; based on `dev` after Stage 1 merge)  
**Stage 1 PR:** [#29](https://github.com/DIME-TILL-DEATH/EgoApp/pull/29), squash-merge into `dev`  
**Stage 1 PR head before merge:** `fd6297b39231d561fa5abd5b3ffeaedc9d20d4bd`  
**Squash merge commit on `dev`:** [`8147914`](https://github.com/DIME-TILL-DEATH/EgoApp/commit/81479145151c51f58b9ebeca8e3b2ab17e3f9784)

## Состояние

- **Stage 2 — Hierarchical playlist selection and management: in progress.** Topic branch `feature/stage-2-hierarchical-playlists` was created from `dev`. The repository/service already discover, create, and recursively remove nested playlist paths; existing repository tests cover nested discovery/removal. This stage changes the QML selector to display indentation and parent context, accepts relative nested paths (prefilled from the selected playlist), warns about descendant deletion and active-playlist removal, and adds UiCore/repository regression coverage for duplicate basenames in separate folders, deleting the active nested subtree, and actionable invalid/missing-path errors. Repository deletion now distinguishes invalid paths, symlink rejection, missing directories, containment violations, and filesystem removal failures. English/Russian translation sources and `docs/architecture/PLAYLISTS.md` are updated. The new tests and QML have not yet been run in a local Qt build; CI evidence is pending. Do not mark Stage 2 complete until CI passes and the owner completes the visual/manual checklist.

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

The owner approved the ordered stages in [`docs/ROADMAP.md`](docs/ROADMAP.md). Stages 0 and 1 are complete. **Stage 2 — hierarchical playlist selection and management is in progress** on `feature/stage-2-hierarchical-playlists`. Do not add a separate dependency matrix or reorder stages.

At the end of each stage:
- record exact automated test/build/CI evidence and limitations;
- prepare only the minimal owner manual checklist for subjective UI behavior or hardware/OS behavior not covered by automation;
- distinguish owner-pending checks from checks actually completed.

## Constraints

- Qt Multimedia is the primary audio path; SoX is legacy. Do not modify third-party SoX implementation.
- Preserve user data and the existing numbered `.ego` format.
- Workspace-rooted media paths in `.ego` retain their leading slash as a workspace-root marker, never host-root semantics.
- New behavior follows TDD; update applicable documentation in the same logical change.
- Create short-lived topic branches from `dev` for implementation and use PRs targeting `dev`; use squash merge. Do not merge without explicit owner approval.
- Windows x64 minimum: Windows 10 1809; ARM64 target remains experimental. Linux baseline: Ubuntu 22.04.
