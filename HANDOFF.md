# Engineering handoff

> Краткий checkpoint текущей работы. Долговременные правила — в `AGENTS.md`, архитектурные контракты — в `docs/`.

**Updated:** 2026-12-03  
**Integration:** `dev`  
**Active branch:** `dev` (Stage 0 complete; no implementation topic branch is active)  
**Code baseline:** [`36763f2`](https://github.com/DIME-TILL-DEATH/EgoApp/commit/36763f270df474848b1bd273ff51638232923590)

## Состояние

- PR #28 (`fix: Windows release staging, app icon, and converter lifecycle`) is closed and merged into `dev` at `8698fd6`; its CI run `47102505683` passed. No open PRs or leftover topic branches exist; the only branches are `dev` and `master`.
- Linux Release artifacts (`EgoGIG.tar.gz` and `EgoGIG.deb`) are staged in the repository-level `deploy_linux/` directory, independently of the CMake build directory. CI checks this location.
- Windows ARM64 remains experimental: CI native compilation/tests/installer compilation only. No physical ARM64 device validation is available or planned; do not claim runtime support.
- Media watcher add/remove behavior was previously verified; do not request the deletion-button check again.
- Stage 0 baseline verification is complete. At verification time, `dev` was at `36763f270df474848b1bd273ff51638232923590`; `master` was at `56f1c5cdc315d9848c7f778c3d822d729d230c60` (`version 1.1.13`). The branches have diverged: `dev` contains 46 commits not in `master`, while `master` has one commit not in `dev`; this release-branch history is not being reconciled as part of Stage 0.
- The latest `dev` push CI run `47123714255` completed with conclusion `cancelled` (all four matrix jobs were cancelled); its Release packaging job was skipped by the workflow trigger. This run therefore does not verify Linux Release packaging. The previous PR #28 CI run `47102505683` passed.

## Approved work plan

The owner approved the ordered stages in [`docs/ROADMAP.md`](docs/ROADMAP.md). Stage 0 is complete. Next action is **Stage 1 — local correctness and configuration fixes**, then proceed sequentially through Stages 2–9. Do not add a separate dependency matrix or reorder stages.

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
