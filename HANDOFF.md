# Engineering handoff

> Краткий checkpoint текущей работы. Долговременные правила — в `AGENTS.md`, архитектурные контракты — в `docs/`.

**Updated:** 2026-12-03  
**Integration:** `dev`  
**Active branch:** `feature/stage-1-local-correctness` (Stage 1 implementation; PR targets `dev`)  
**Code baseline:** [`b308c82`](https://github.com/DIME-TILL-DEATH/EgoApp/commit/b308c82f38998a0b46c38755ea371242abb35fb4)

## Состояние

- Stage 1 implementation is on `feature/stage-1-local-correctness` and PR #29 is open against `dev`. CI run `47127665527` failed on all four Debug platforms because the deletion-failure test relied on removing a non-empty directory failing; the filesystem model successfully removed it on CI. The test now injects a deterministic remove failure through a private test seam. CI rerun for commit `d48caf0` is pending. Local Qt builds/tests were not run in this environment.
- Confirmed and addressed: literal case-insensitive SD-tree prefix filtering; WAV destination collision protection; MIDI dialog folder persistence alias; duplicate playback error dialogs caused by both editor panels being instantiated; missing Qt application version metadata; and loss of the `autoselect` language preference.
- Deletion safety and ordinary filesystem failure were already classified separately in `deleteObject()`; added regression coverage for a non-empty directory removal failure. No production change was needed for that item.
- The automatic language preference is now retained as `autoselect`, resolved at startup and whenever the System default option is applied. Existing installations whose old code already persisted a concrete language code cannot be distinguished from an intentional explicit choice.

- PR #28 (`fix: Windows release staging, app icon, and converter lifecycle`) is closed and merged into `dev` at `8698fd6`; its CI run `47102505683` passed. At the Stage 0 checkpoint there were no open PRs or leftover topic branches; Stage 1 now uses the active topic branch shown above.
- Linux Release artifacts (`EgoGIG.tar.gz` and `EgoGIG.deb`) are staged in the repository-level `deploy_linux/` directory, independently of the CMake build directory. CI checks this location.
- Windows ARM64 remains experimental: CI native compilation/tests/installer compilation only. No physical ARM64 device validation is available or planned; do not claim runtime support.
- Media watcher add/remove behavior was previously verified; do not request the deletion-button check again.
- Stage 0 baseline verification is complete. At verification time, `dev` was at `36763f270df474848b1bd273ff51638232923590`; `master` was at `56f1c5cdc315d9848c7f778c3d822d729d230c60` (`version 1.1.13`). The branches have diverged: `dev` contains 46 commits not in `master`, while `master` has one commit not in `dev`; this release-branch history is not being reconciled as part of Stage 0.
- The latest `dev` push CI run `47123714255` completed with conclusion `cancelled` (all four matrix jobs were cancelled); its Release packaging job was skipped by the workflow trigger. This run therefore does not verify Linux Release packaging. The previous PR #28 CI run `47102505683` passed.

## Approved work plan

The owner approved the ordered stages in [`docs/ROADMAP.md`](docs/ROADMAP.md). Stage 0 is complete. Stage 1 implementation is under review in its topic branch; after CI and owner review, the next stage is **Stage 2 — hierarchical playlist selection and management**. Do not add a separate dependency matrix or reorder stages.

At the end of each stage:
- record exact automated test/build/CI evidence and limitations;
- prepare only the minimal owner manual checklist for subjective UI behavior or hardware/OS behavior not covered by automation;
- distinguish owner-pending checks from checks actually completed.

## Constraints

- Qt Multimedia is the primary audio path; SoX is legacy. Do not modify third-party SoX implementation.
- Preserve user data and the existing numbered `.ego` format.
- Workspace-rooted media paths in `.ego` retain their leading slash as a workspace-root marker, never host-root semantics.
- New behavior follows TDD; update applicable documentation in the same logical change.
- Create short-lived topic branches from `dev` for implementation and use PRs targeting `dev`; do not merge without explicit owner approval.
- Windows x64 minimum: Windows 10 1809; ARM64 target remains experimental. Linux baseline: Ubuntu 22.04.

## Stage 1 owner-side checks

- [ ] On Windows and Linux Release builds, confirm the window title and About dialog show version `1.1.14`.
- [ ] Select Interface → Language → System default, change the OS language between Russian and English, restart, and confirm the UI follows the new locale. Re-select System default after changing locale while the app remains open to confirm it re-resolves.
- [ ] Trigger one playback error while both editor panels are present; confirm only one error dialog appears.
- [ ] Open the MIDI picker twice and confirm its last folder is remembered independently of the WAV picker.

