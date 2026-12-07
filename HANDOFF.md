# Engineering handoff

> Concise project checkpoint. Permanent engineering rules live in `AGENTS.md`; subsystem contracts live in `docs/`.

**Updated:** 2026-12-07  
**Integration branch:** `dev`  
**Latest code integration:** [`2ca369b`](https://github.com/DIME-TILL-DEATH/EgoApp/commit/2ca369b7a7aac18ded70f132eae4d0c1e9112d55)  
**Latest roadmap checkpoint before this handoff update:** [`f4abbf8`](https://github.com/DIME-TILL-DEATH/EgoApp/commit/f4abbf85c1e9ad0bfcb2f1f0108caffdc6f295c9)  
**Active feature work:** [`feature/public-api-spelling-cleanup`](https://github.com/DIME-TILL-DEATH/EgoApp/tree/feature/public-api-spelling-cleanup)

## Completed work: legacy SoX WAV converter hardening

- PR [#43](https://github.com/DIME-TILL-DEATH/EgoApp/pull/43) was merged into `dev` on 2026-12-07 as commit [`840bc83`](https://github.com/DIME-TILL-DEATH/EgoApp/commit/840bc830f7177aabb139614db71a56b55bdb57fe).
- The converter has no maximum-file-size control. Its QML-facing Core API no longer accepts a size argument and always configures `WavFormat::maxFileSize = 0`, which the resampler treats as unlimited. The resampler still enforces the RIFF 32-bit format limit and validates WAV structure; unlimited does not mean unbounded beyond the WAV format's representable size.
- Regression coverage verifies the QML control is absent, Core passes zero to the resampler, and SoX conversion output can exceed the former 30,000-byte UI default. Existing explicit library-level size-limiting coverage remains for non-UI callers.
- The final pull-request CI run [47793944185](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/47793944185) completed successfully across the configured matrix, including repository formatting.
- **Release/compliance follow-ups remain:** the bundled LPC-10 component still has no identified license grant; do not claim unrestricted redistribution until resolved. SoX binary provenance and remaining platform/runtime checks recorded in the PR review context also remain outstanding where applicable. See `THIRD_PARTY_LICENSES.md`.

## Completed work: automatic Qt translation catalog generation

- PR [#44](https://github.com/DIME-TILL-DEATH/EgoApp/pull/44) was squash-merged into `dev` as commit [`2ca369b`](https://github.com/DIME-TILL-DEATH/EgoApp/commit/2ca369b7a7aac18ded70f132eae4d0c1e9112d55).
- Main-application translation catalogs are generated from the tracked `.ts` sources with `qt_add_lrelease` and embedded in application/test resources. Checked-in `.qm` files, the old resource collection, and the manual `lrelease` batch script were removed.
- An incremental-build CTest was added to verify regeneration after a translation source changes.
- The first CI run [47800124646](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/47800124646) failed during CMake configuration: test resource aliases were not visible from the tests subdirectory. A follow-up fix reapplies `QT_RESOURCE_ALIAS` in that directory and was included in the squash merge.
- **Validation is not yet complete.** The follow-up fix has not been run through CI. Per the current work instruction, defer the next full test/CI run until the current batch of related fixes is ready.

## Active work: public API spelling cleanup

- Work is grouped on `feature/public-api-spelling-cleanup`, created from `dev` at `2ca369b`.
- Repository-wide search identified the misspelled C++/QML API names and all current consumers.
- The active change renames error signals to `errorOccurred`, `avaliablePlaylists` to `availablePlaylists`, `runWavConvertor` to `runWavConverter`, and the `SoundCore` position argument to `position`; it also corrects the playlist-index parameter name and the visible converter label.
- The legacy converter settings migration now maps persisted `chanels` to `channels` without removing the legacy source key or overwriting an existing corrected value. Regression coverage is being added for this compatibility path and the Qt meta-object contracts.
- Full tests, formatting, and the supported CI matrix remain deferred until this batch is complete.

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

Complete the public API spelling cleanup on the active batch branch, including QML/meta-object regression coverage and settings-migration compatibility. Run the full validation matrix once before opening the PR.


### CI follow-up — translation catalog target collision

- CI run [47828062395](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/47828062395) failed on Ubuntu, Windows x64, and macOS before CTest. The build log proves that `EgoGIG_lrelease` generated only `WavConverter_ru.qm`; the next resource compiler step could not find `MainApplication/EgoGIG_en.qm`.
- Root cause: `qt_add_lrelease()` is called in both `WavConverterShell` and `MainApplication`. Qt's default target name is based on the project name and subsequent calls receive incremented names. Because `WavConverterShell` is configured first, `EgoGIG_lrelease` belongs to the converter; the main-app generator is a later target. The test targets had therefore been ordered after the wrong generator.
- The fix explicitly names the main application generator `egogig_mainapp_lrelease` via `LRELEASE_TARGET`, and translation-consuming test targets depend on that exact target.
- The previous custom file-dependency target and the unqualified dependency on `EgoGIG_lrelease` were both ineffective and have been removed.
- In run [47828062395](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/47828062395), formatting, both Release builds, and Windows ARM64 passed. Ubuntu, Windows x64, and macOS Debug builds failed during translation resource generation; CTest did not run.
- Required validation: a fresh complete CI run must show both application catalogs generated before test RCC compilation and all CTest suites passing.
