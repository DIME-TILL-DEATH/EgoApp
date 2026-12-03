# Engineering handoff

> Краткий checkpoint текущей работы. Долговременные правила — в `AGENTS.md`, архитектурные контракты — в `docs/`.

**Updated:** 2026-12-03  
**Integration:** `dev`  
**Active branch:** `dev` (documentation planning only; no implementation topic branch is active)  
**Code baseline:** [`3ef8080`](https://github.com/DIME-TILL-DEATH/EgoApp/commit/3ef80804d871a48848f81c4097e8863a3d91b4)

## Состояние

- Windows Release staging and converter lifecycle changes are present in the latest code baseline above. The corresponding PR #28 is no longer an open work item; the current branch list contains only `dev` and `master`.
- Linux Release staging through `build/deploy_linux` remains implemented.
- Windows ARM64 remains experimental: CI native compilation/tests/installer compilation only. No physical ARM64 device validation is available or planned; do not claim runtime support.
- Media watcher add/remove behavior was previously verified; do not request the deletion-button check again.
- The latest `dev` commit is documentation-only planning. No implementation stage has started.

## Approved work plan

The owner approved the ordered stages in [`docs/ROADMAP.md`](docs/ROADMAP.md). Next action is **Stage 0 — verify the working baseline**, then proceed sequentially through Stages 1–9. Do not add a separate dependency matrix or reorder stages.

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
