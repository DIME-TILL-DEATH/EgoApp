# Engineering handoff

> Concise project checkpoint. Permanent engineering rules live in `AGENTS.md`; subsystem contracts live in `docs/`.

**Updated:** 2026-12-09  
**Integration branch:** `dev`  
**Active topic branch:** none  
**Active PR:** none

## Current state

- PR [#50](https://github.com/DIME-TILL-DEATH/EgoApp/pull/50) — workspace startup controller extraction and source-domain layout refactor — was squash-merged into `dev`; CI passed.
- PR [#49](https://github.com/DIME-TILL-DEATH/EgoApp/pull/49) — localization and converter maintenance — was squash-merged into `dev`.
- Main-app translations use the explicit `egogig_mainapp_lupdate` CMake target, with CI invocation, discoverable wrapper strings, and Russian coverage for the current C++/QML sources.
- Translated dynamic strings use `%1` placeholders instead of concatenation.
- SoX cancellation interrupts the active effects flow through its callback; the unused blocking availability probe is removed.
- Removed the unused `WavUtils` forwarding wrapper. Legacy settings migration now names the previous application identifier explicitly.
- Linux manuals use the desktop default PDF handler; Russian locale detection accepts regional variants; the About dialog year is dynamic.
- Roadmap contains only approved future work. Completed implementation history remains in Git/PRs.

## Validation

- PR #50 CI passed (run `48304707334`); squash merge commit: `b9ddf7ae01996bd4068307f2075f396941225c72`.
- PR #49 CI passed: repository formatting, translation catalog synchronization/`lupdate`, Debug/test matrix (Ubuntu, Windows x64, Windows ARM64, macOS), and Release build checks.
- Merge commit: `067f08d10dd21697f2a9f3ee6c640f7ce7ef2747`.

## Project invariants

- Preserve user data and the existing numbered `.ego` format.
- `.ego` media paths are rooted at the selected workspace; a leading slash is a workspace-root marker, never a host-filesystem root.
- Qt Multimedia is the primary audio path; SoX is legacy. Do not modify third-party SoX implementation.
- `WavHeader` is a SoX-independent shared library used by both the main application and legacy converter.
- New behavior follows TDD. Keep tests and affected documentation in the same coherent change.
- Use short-lived topic branches from `dev`, PRs targeting `dev`, and squash merge by default.
- Windows x64 minimum: Windows 10 1809; Windows ARM64 remains experimental. Linux baseline: Ubuntu 22.04.
- CMake minimum: 3.25 for all supported Qt configurations.

## Next action

Choose the next approved item from `docs/ROADMAP.md` and create a short-lived topic branch from the updated `dev`. The next planned refactor is item 4: `PlaylistStorage::loadSongs`, `PlaylistModel::insertRows`, and `SoundCore::playEgo`, in that order. Item 5 is automatic playlist-model refresh when directories are created externally under the workspace playlist root, following the event-driven filesystem-watch approach used by `SdContentModel`. Settings abstraction and adapter organization remains item 3; external-tool and localization source layout remains unchanged for now.
