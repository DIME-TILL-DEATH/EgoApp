# Engineering handoff

> Concise project checkpoint. Permanent engineering rules live in `AGENTS.md`; subsystem contracts live in `docs/`.

**Updated:** 2026-12-07  
**Integration branch:** `dev`  
**Latest code integration:** [`840bc83`](https://github.com/DIME-TILL-DEATH/EgoApp/commit/840bc830f7177aabb139614db71a56b55bdb57fe)  
**Latest roadmap checkpoint before this handoff update:** [`f4abbf8`](https://github.com/DIME-TILL-DEATH/EgoApp/commit/f4abbf85c1e9ad0bfcb2f1f0108caffdc6f295c9)  
**Active feature work:** [`feature/automatic-translation-catalogs`](https://github.com/DIME-TILL-DEATH/EgoApp/tree/feature/automatic-translation-catalogs)

## Completed work: legacy SoX WAV converter hardening

- PR [#43](https://github.com/DIME-TILL-DEATH/EgoApp/pull/43) was merged into `dev` on 2026-12-07 as commit [`840bc83`](https://github.com/DIME-TILL-DEATH/EgoApp/commit/840bc830f7177aabb139614db71a56b55bdb57fe).
- The converter has no maximum-file-size control. Its QML-facing Core API no longer accepts a size argument and always configures `WavFormat::maxFileSize = 0`, which the resampler treats as unlimited. The resampler still enforces the RIFF 32-bit format limit and validates WAV structure; unlimited does not mean unbounded beyond the WAV format's representable size.
- Regression coverage verifies the QML control is absent, Core passes zero to the resampler, and SoX conversion output can exceed the former 30,000-byte UI default. Existing explicit library-level size-limiting coverage remains for non-UI callers.
- The final pull-request CI run [47793944185](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/47793944185) completed successfully across the configured matrix, including repository formatting.
- **Release/compliance follow-ups remain:** the bundled LPC-10 component still has no identified license grant; do not claim unrestricted redistribution until resolved. SoX binary provenance and remaining platform/runtime checks recorded in the PR review context also remain outstanding where applicable. See `THIRD_PARTY_LICENSES.md`.

## Completed work: automatic Qt translation catalog generation

- Implementation is in progress on `feature/automatic-translation-catalogs`, based on current `dev` at `ba337c0`.
- The main application currently references checked-in `.qm` files through a resource collection; its Linguist CMake integration is not configured. The standalone converter already uses `qt_add_lrelease`, establishing an existing project pattern compatible with the supported Qt toolchain.
- The implementation replaces checked-in main-application binary catalogs with build-generated outputs from the tracked `.ts` sources and adds an incremental rebuild regression test. CI evidence is pending.

## Current baseline

- Repository-wide C++/QML formatting, formatter configuration, script, and CI validation are integrated.
- Project-wide minimum CMake version is 3.25, including configurations using Qt 6.7.
- CI uses CMake 3.25.2 for Linux Qt 6.11 and Qt 6.12 jobs.
- The staged repository-maintenance plan is complete; see PRs [#41](https://github.com/DIME-TILL-DEATH/EgoApp/pull/41) and [#42](https://github.com/DIME-TILL-DEATH/EgoApp/pull/42).
- The active roadmap has been reorganized into an execution sequence with work plans and acceptance criteria. See [`docs/ROADMAP.md`](docs/ROADMAP.md).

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

Complete review and CI validation for automatic translation catalog generation, then proceed to the public API spelling cleanup now listed as Roadmap 1.1.
