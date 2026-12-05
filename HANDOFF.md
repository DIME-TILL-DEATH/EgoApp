# Engineering handoff

> Concise project checkpoint. Permanent engineering rules live in `AGENTS.md`; subsystem contracts live in `docs/`.

**Updated:** 2026-12-05  
**Integration branch:** `dev`  
**Latest integration:** [`7c848e4`](https://github.com/DIME-TILL-DEATH/EgoApp/commit/7c848e4187b43bf364d498983ee89dd113f647fa)  
**Active feature work:** [`fix/legacy-wav-converter`](https://github.com/DIME-TILL-DEATH/EgoApp/tree/fix/legacy-wav-converter)

## Active work: legacy SoX WAV converter hardening

- The approved execution plan is recorded in `docs/ROADMAP.md`; do not refactor the primary Qt audio path.
- Implemented on the topic branch so far: shared SoX-independent `WavHeader` library and golden/overflow tests; `MediaImportService` now uses the shared writer; a first pass of RAII/serialized SoX calls, RIFF chunk parsing, streamed output, path staging, size alignment, and atomic output; deterministic Core lifecycle, naming, cancellation, progress, and per-file result contracts; QML controls and Russian catalog; Linux launcher naming and platform tests; early SoX library checks; third-party license inventory.
- Draft PR [#43](https://github.com/DIME-TILL-DEATH/EgoApp/pull/43) is open from this branch. CI run [47544553225](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/47544553225) on `9ea60ef` completed successfully: repository formatting; all 16 Qt Test targets on Ubuntu 22.04, macOS 15 Intel, Windows Server 2022 x64, and native Windows 11 ARM64; Linux and Windows x64 Release builds; and the Windows ARM64 Release installer.
- The Windows x64 test run confirmed that staging `WavConverterLib.dll` beside the resampler test executable resolves the loader failure. The ARM64 logs confirm `sox_init()` and a real mono-to-stereo conversion succeeded; the 120-second resampler test timeout is retained as a CI safety guard. Temporary diagnostic `fprintf` markers are removed in the final cleanup.
- The macOS launcher path remains the bundled executable at `EgoGIG.app/Contents/MacOS/wavconverter`; no `open -n` wrapper is needed for the current packaging layout.
- **Open release/compliance blocker:** the bundled LPC-10 implementation has no license grant found in SoX 14.4.2. The upstream SoX maintainer described it as nonfree/incompatible with GPL/LGPL absent a license and recommended disabling it. Windows x64 and ARM64 builds link `liblpc10`; see `THIRD_PARTY_LICENSES.md`. Do not mark PR #43 ready for merge or claim unrestricted redistribution until this is resolved.
- Other open provenance checks: exact source commits/build flags and codec sets for tracked Linux, macOS, Android, and Windows x64 SoX binaries; macOS ARM64 runtime is not in the CI matrix; Windows Unicode paths under a non-ASCII Windows user-profile/temp directory are not tested. The Linux/Windows/macOS/ARM64 CI matrix and formatter are green.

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
