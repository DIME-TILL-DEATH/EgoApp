# Engineering handoff

> Current checkpoint only. Permanent engineering rules live in `AGENTS.md`; subsystem contracts live in `docs/`.

**Updated:** 2026-12-05  
**Integration branch:** `dev`  
**Working branch:** `cmake-3-25-and-context-cleanup`  
**Latest integration:** [`41e00c5`](https://github.com/DIME-TILL-DEATH/EgoApp/commit/41e00c5d98abdde03e65841f448a357fd6e2b0ec)  
**Active work:** raise the project-wide CMake minimum to 3.25 and remove the completed staged-updates plan from the roadmap and handoff.

## Current baseline

- Repository-wide C++/QML formatting, formatter configuration, formatter script, and CI check are integrated through PR [#41](https://github.com/DIME-TILL-DEATH/EgoApp/pull/41).
- PR #41 was squash-merged at [`41e00c5`](https://github.com/DIME-TILL-DEATH/EgoApp/commit/41e00c5d98abdde03e65841f448a357fd6e2b0ec).
- CI run [47438179200](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/47438179200) completed successfully, including the formatting job and cross-platform Debug/Release matrix.
- The current follow-up changes the root CMake requirement to 3.25, aligns the Qt 6.11 CI CMake pin, and updates build/platform documentation. Validation is pending for this branch.

## Project invariants

- Preserve user data and the existing numbered `.ego` format.
- `.ego` media paths are rooted at the selected workspace; a leading slash is a workspace-root marker, never a host-filesystem root.
- Qt Multimedia is the primary audio path; SoX is legacy. Do not modify third-party SoX implementation.
- New behavior follows TDD. Keep tests and affected documentation in the same coherent change.
- Use short-lived topic branches from `dev`, PRs targeting `dev`, and squash merge by default.
- Windows x64 minimum: Windows 10 1809; Windows ARM64 remains experimental. Linux baseline: Ubuntu 22.04.
- CMake minimum: 3.25 for all supported Qt configurations, including Qt 6.7.

## Next action

Complete CI for the active branch, merge the change after all required checks pass, then reset this handoff to the resulting `dev` baseline with no active work.
