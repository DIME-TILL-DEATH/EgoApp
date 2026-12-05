# Engineering handoff

> Concise project checkpoint. Permanent engineering rules live in `AGENTS.md`; subsystem contracts live in `docs/`.

**Updated:** 2026-12-05  
**Integration branch:** `dev`  
**Latest integration:** [`7c848e4`](https://github.com/DIME-TILL-DEATH/EgoApp/commit/7c848e4187b43bf364d498983ee89dd113f647fa)  
**Active feature work:** [`fix/legacy-wav-converter`](https://github.com/DIME-TILL-DEATH/EgoApp/tree/fix/legacy-wav-converter)

## Active work: legacy SoX WAV converter hardening

- The approved execution plan is recorded in `docs/ROADMAP.md`; do not refactor the primary Qt audio path.
- Implemented on the topic branch so far: shared SoX-independent `WavHeader` library and golden/overflow tests; `MediaImportService` now uses the shared writer; a first pass of RAII/serialized SoX calls, RIFF chunk parsing, streamed output, path staging, size alignment, and atomic output; deterministic Core lifecycle, naming, cancellation, progress, and per-file result contracts; QML controls and Russian catalog; Linux launcher naming and platform tests; early SoX library checks; third-party license inventory.
- The topic branch currently contains remote Git commits only. No local or CI verification has yet been recorded for this workstream. Treat the implementation as in progress, not complete.
- Immediate next action: open a draft PR to trigger the existing CI matrix, inspect compiler/test/formatter failures, and iterate. Then finish missing Core/QML integration tests, SoX integration edge cases, license provenance, and update this handoff with actual CI evidence.
- Known open checks: verify all SoX binaries' exact source/configuration and optional codec set; validate Windows Unicode paths and all platform runtime behavior; confirm the generated Windows ARM64 SoX artifacts in CI; run `scripts/format_code.py --check`.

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
