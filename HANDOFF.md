# Engineering handoff

> Concise project checkpoint. Permanent engineering rules live in `AGENTS.md`; subsystem contracts live in `docs/`.

**Updated:** 2026-12-09  
**Integration branch:** `dev`  
**Active topic branch:** `localization-converter-cleanup`  
**Active PR:** [#49](https://github.com/DIME-TILL-DEATH/EgoApp/pull/49) — localization and converter maintenance

## Current work

- Main-app translations: explicit `egogig_mainapp_lupdate` CMake target, CI invocation, discoverable wrapper strings, and completed Russian entries for media-import/workspace errors.
- Translated dynamic strings use `%1` placeholders instead of concatenation.
- SoX cancellation interrupts the active effects flow through its callback; the unused blocking availability probe is removed.
- Removed the unused `WavUtils` forwarding wrapper. Legacy settings migration now names the previous application identifier explicitly.
- Linux manuals use the desktop default PDF handler; Russian locale detection accepts regional variants; the About dialog year is dynamic.
- Roadmap now contains only approved future work. Completed implementation history remains in Git/PRs.

## Validation

- PR CI pending. It covers repository formatting, the configured Debug/test matrix, Release build checks, and the main-app `lupdate` target.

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

Review PR #49 CI results, resolve any failures, then squash merge into `dev`.
