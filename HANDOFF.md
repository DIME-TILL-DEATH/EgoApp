# Engineering handoff

> Concise project checkpoint. Permanent engineering rules live in `AGENTS.md`; subsystem contracts live in `docs/`.

**Updated:** 2026-12-09  
**Integration branch:** `dev`  
**Active topic branch:** none  
**Active PR:** none

## Current state

- PR [#50](https://github.com/DIME-TILL-DEATH/EgoApp/pull/50) — workspace startup controller extraction and source-domain layout refactor — is open; CI validation is pending.

- PR [#49](https://github.com/DIME-TILL-DEATH/EgoApp/pull/49) — localization and converter maintenance — was squash-merged into `dev`.
- Main-app translations use the explicit `egogig_mainapp_lupdate` CMake target, with CI invocation, discoverable wrapper strings, and Russian coverage for the current C++/QML sources.
- Translated dynamic strings use `%1` placeholders instead of concatenation.
- SoX cancellation interrupts the active effects flow through its callback; the unused blocking availability probe is removed.
- Removed the unused `WavUtils` forwarding wrapper. Legacy settings migration now names the previous application identifier explicitly.
- Linux manuals use the desktop default PDF handler; Russian locale detection accepts regional variants; the About dialog year is dynamic.
- Roadmap contains only approved future work. Completed implementation history remains in Git/PRs.

## Validation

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

Complete review and CI validation for PR #50. After it is integrated, choose the next approved item from `docs/ROADMAP.md`; settings abstraction and adapter organization is now item 3 and remains future work.
