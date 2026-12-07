# Engineering handoff

> Concise project checkpoint. Permanent engineering rules live in `AGENTS.md`; subsystem contracts live in `docs/`.

**Updated:** 2026-12-07  
**Integration branch:** `dev`  
**Latest integration:** [`7c848e4`](https://github.com/DIME-TILL-DEATH/EgoApp/commit/7c848e4187b43bf364d498983ee89dd113f647fa)  
**Active feature work:** [`fix/legacy-wav-converter`](https://github.com/DIME-TILL-DEATH/EgoApp/tree/fix/legacy-wav-converter)

## Completed work: legacy SoX WAV converter hardening

- The approved implementation plan has been completed on `fix/legacy-wav-converter`; its execution checklist has been removed from `docs/ROADMAP.md`. The primary Qt Multimedia playback/import architecture was not refactored.
- The converter now has no maximum-file-size control. Its QML-facing Core API no longer accepts a size argument and always configures `WavFormat::maxFileSize = 0`, which the resampler treats as unlimited. The resampler still enforces the RIFF 32-bit format limit and validates WAV structure; unlimited does not mean unbounded beyond the WAV format's representable size.
- Regression coverage verifies the QML control is absent, Core passes zero to the resampler, and SoX conversion output can exceed the former 30,000-byte UI default. Existing explicit library-level size-limiting coverage remains for non-UI callers.
- The first follow-up CI run [47790259523](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/47790259523) exposed a stale Core test assertion and a clang-format mismatch. Both were corrected. The final pull-request CI run [47793944185](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/47793944185) completed successfully across the configured matrix, including repository formatting; the implementation and regression coverage are verified.
- **Release/compliance blocker remains separate from implementation completion:** the bundled LPC-10 component still has no identified license grant. Do not claim unrestricted redistribution until resolved; see `THIRD_PARTY_LICENSES.md`. The SoX binary provenance and remaining platform/runtime checks recorded in the PR review context also remain outstanding where applicable.
- PR [#43](https://github.com/DIME-TILL-DEATH/EgoApp/pull/43) is ready for squash merge into `dev`. LPC-10 licensing and SoX binary provenance remain release/compliance follow-ups, not blockers to merging this implementation.

## Current baseline

- Repository-wide C++/QML formatting, formatter configuration, script, and CI validation are integrated.
- Project-wide minimum CMake version is 3.25, including configurations using Qt 6.7.
- CI uses CMake 3.25.2 for Linux Qt 6.11 and Qt 6.12 jobs.
- The staged repository-maintenance plan is complete; see Git history and PRs [#41](https://github.com/DIME-TILL-DEATH/EgoApp/pull/41) and [#42](https://github.com/DIME-TILL-DEATH/EgoApp/pull/42).

## Project invariants

- Preserve user data and the existing numbered `.ego` format.
- `.ego` media paths are rooted at the selected workspace; a leading slash is a workspace-root marker, never a host-filesystem root.
- Qt Multimedia is the primary audio path; SoX is legacy. Do not modify third-party SoX implementation.
- `WavHeader` is a SoX-independent shared library used by both the main application and legacy converter.
- New behavior follows TDD. Keep tests and affected documentation in the same coherent change.
- Use short-lived topic branches from `dev`, PRs targeting `dev`, and squash merge by default.
- Windows x64 minimum: Windows 10 1809; Windows ARM64 remains experimental. Linux baseline: Ubuntu 22.04.
- CMake minimum: 3.25 for all supported Qt configurations.

## Other approved roadmap work

The informational Spotlight tour remains approved and scoped in `docs/ROADMAP.md`. It has not been started; its startup/settings decisions and TDD work should be revisited after the active converter branch is complete.
