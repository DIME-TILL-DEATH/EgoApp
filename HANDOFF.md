# Engineering handoff

> Concise project checkpoint. Permanent engineering rules live in `AGENTS.md`; subsystem contracts live in `docs/`.

**Updated:** 2026-12-05  
**Integration branch:** `dev`  
**Latest integration:** [`7c848e4`](https://github.com/DIME-TILL-DEATH/EgoApp/commit/7c848e4187b43bf364d498983ee89dd113f647fa)  
**Active feature work:** [`fix/legacy-wav-converter`](https://github.com/DIME-TILL-DEATH/EgoApp/tree/fix/legacy-wav-converter)

## Active work: legacy SoX WAV converter hardening

- The approved execution plan is recorded in `docs/ROADMAP.md`; do not refactor the primary Qt audio path.
- Implemented on the topic branch so far: shared SoX-independent `WavHeader` library and golden/overflow tests; `MediaImportService` now uses the shared writer; a first pass of RAII/serialized SoX calls, RIFF chunk parsing, streamed output, path staging, size alignment, and atomic output; deterministic Core lifecycle, naming, cancellation, progress, and per-file result contracts; QML controls and Russian catalog; Linux launcher naming and platform tests; early SoX library checks; third-party license inventory.
- Draft PR [#43](https://github.com/DIME-TILL-DEATH/EgoApp/pull/43) is open from this branch. The first completed CI run on `a361599` passed repository formatting, all 16 Ubuntu Qt Test targets (including the SoX integration suite), and Linux/Windows x64 Release builds.
- The first macOS run exposed two test-only issues (the expected odd-data pad byte literal and invocation of a nonexistent QML `click()` method); both were corrected on `7d25e6c`. The first Windows x64 test run exposed a missing `WavConverterLib.dll` beside the resampler integration test; CMake now stages the runtime DLL next to that executable.
- The first Windows ARM64 run built SoX 14.4.2 and the converter, but the SoX integration test timed out after 25 minutes without diagnostic output. The current branch adds a 120-second test timeout and explicit initialization/first-conversion markers to isolate the hang. Treat ARM64 runtime as unverified until this is resolved.
- Current CI run for `7d25e6c` is in progress. Do not mark the PR ready until macOS, Windows x64, and Windows ARM64 test results are understood.
- Open checks: identify and resolve the Windows ARM64 SoX integration timeout; verify all tracked SoX binaries' exact source/configuration and optional codec set; validate Windows Unicode paths and platform runtime behavior. The formatter and Linux/Windows x64 Release checks have already passed on the preceding commit.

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
