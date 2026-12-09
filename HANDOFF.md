# Engineering handoff

> Concise project checkpoint. Permanent engineering rules live in `AGENTS.md`; subsystem contracts live in `docs/`.

**Updated:** 2026-12-09  
**Integration branch:** `dev`  
**Active topic branch:** none — implementation completed in PR #48  
**Active PR:** PR #48 — ready for squash merge  
**PR #48:** implementation and validation complete; squash merge pending  
**Latest code integration:** [`eab047c`](https://github.com/DIME-TILL-DEATH/EgoApp/commit/eab047c2c52c1508be09a066420ec566bfaea0bb)  
**Previous documentation checkpoint:** [`13293d4`](https://github.com/DIME-TILL-DEATH/EgoApp/commit/13293d40db05d8c536372e3cfee8e1d1b75ccc96)  
**PR base:** [`c402939`](https://github.com/DIME-TILL-DEATH/EgoApp/commit/c402939d00edc3454b93837c2a996b424c46ef9d)  

## Completed work: workspace startup selection and EgoGIG4 SD discovery

- PR [#48](https://github.com/DIME-TILL-DEATH/EgoApp/pull/48) implements Roadmap item 4.1 and the follow-up manual SD rediscovery flow; it is being finalized for squash merge into `dev`.
- First launch no longer creates an implicit Workspace. The main window remains hidden until a valid Workspace is selected. An accessible saved Workspace is restored directly on later launches.
- Root-only mounted-volume discovery checks for `system.ego`, validates candidates, distinguishes inaccessible/unknown volumes from readable volumes without a candidate, and never searches recursively.
- The startup `WorkspaceDiscoveryDialog` and File → **Find EgoGIG4 SD card…** share the discovery flow. Manual rediscovery shows progress, reports found/not-found/partial results, and leaves the active Workspace unchanged until the user explicitly selects a candidate.
- Standalone uses ordinary filesystem access. App Store uses the per-bundle `EgoGIGDistribution=AppStore` marker, native `NSOpenPanel` authorization, app-scoped security bookmarks, stale-bookmark refresh, and a security scope retained for the active Workspace.
- The App Store Release packaging signs the staged bundle with `deploy_mac/entitlements_egoapp.xml`, which enables `com.apple.security.app-sandbox`, user-selected read/write access, and app-scoped bookmarks. The bundled converter has its separate sandbox/inherit entitlements.
- Regression and QML integration tests cover startup selection, discovery outcomes, rediscovery while a Workspace is active, preservation of the active Workspace, and the `StateGroup`-driven dialog states. The owner confirmed the implemented behavior works in manual use.
- Latest CI run [48275024905](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/48275024905) passed repository formatting and the Ubuntu 22.04 / Qt 6.12.1, macOS 15 Intel / Qt 6.7.3, Windows Server 2022 / Qt 6.12.1, and Windows 11 ARM64 / Qt 6.12.1 jobs. The Release-build job was skipped by this workflow run. The preceding macOS run exposed an offscreen test crash in the native macOS Qt Quick Controls style; the QML integration test now explicitly uses the Basic style under the offscreen platform, and the rerun passed. Automated tests do not replace a separately documented real-device macOS App Store sandbox/bookmark lifecycle check if that check has not yet been performed.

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
- The translation-resource follow-up was completed in PR [#45](https://github.com/DIME-TILL-DEATH/EgoApp/pull/45): CI run [47833736750](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/47833736750) built the translation-consuming test targets and completed CTest successfully on Ubuntu, Windows, and macOS.

## Completed work: public API spelling cleanup

- PR [#45](https://github.com/DIME-TILL-DEATH/EgoApp/pull/45) was squash-merged into `dev` on 2026-12-07 as commit [`caced18`](https://github.com/DIME-TILL-DEATH/EgoApp/commit/caced1849559a8e19e89d9450a7a61007d53ed81). It implements the public C++/QML spelling corrections, including `errorOccurred`, `availablePlaylists`, `runWavConverter`, `position`, and `newCurrentPlaylistIndex`; no misspelled API aliases are retained.
- The persisted legacy converter setting `chanels` is read only as a migration source. It is copied to `channels` only when the corrected key is absent; the legacy key is preserved.
- Corrected the visible converter label and translation sources. Added regression tests for Qt meta-object contracts and settings migration.
- Fixed the CI translation-resource dependency collision by naming the main-application `qt_add_lrelease` target `egogig_mainapp_lrelease` and making translation-consuming tests depend on it explicitly.
- CI run [47833736750](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/47833736750) passed repository formatting and all Debug build/test jobs on Ubuntu 22.04 / Qt 6.12.1, Windows Server 2022 / Qt 6.12.1, macOS 15 Intel / Qt 6.7.3, and Windows 11 ARM64 / Qt 6.12.1. The Ubuntu, Windows, and macOS jobs each completed both **Build test targets** and **Run tests** successfully. Release jobs were skipped by this PR workflow configuration.
- The CI run also validates the explicit main-app translation target fix: the previously failing translation-consuming test targets now build and CTest completes successfully.
- No outstanding implementation or CI follow-up remains for this work package.

## Completed work: playlist filesystem performance investigation (Roadmap item 6)

- **Decision:** No filesystem-result cache or `PlaylistModel::data()` optimization is required. Ordinary EgoGIG playlists are limited to 99 records, and the measured role-query workload is fast. Avoid adding cache invalidation and stale-availability complexity without evidence of a real problem.
- A read-only Qt probe using production `PlaylistStorage::loadSongs()` and `PlaylistModel::data()` was run on macOS 26.6 / Qt 6.7.3 against the user's `SD_EGO` card (FAT/`msdos`, 30.98 GB capacity, 28.66 GB available).
- The test loaded 5 playlist directories containing 38 song rows and queried `MidiExistRole`, `FileMissingRole`, `T1MissingRole`, and `T2MissingRole` for every row (152 role queries per full sweep).
- Across 15 warm sweeps: median 2.343 ms, p95/p99 3.430 ms, maximum 3.638 ms; first application pass 14.275 ms (not guaranteed cold-cache). There were zero playlist-load warnings. Average query cost was 15.416 µs.
- Method limitations: the first pass is not guaranteed to be cold because of macOS caching; a full model sweep is an upper-workload estimate, not a direct visible-QML-delegate measurement. Results depend on the card, reader, filesystem, macOS cache/background activity, and playlist contents. Do not generalize timings to other hardware.
- The probe was read-only and did not write to the SD card. Its dedicated macOS Qt 6.7.3 build passed on the experimental commit (Actions run [47852843132](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/47852843132)). No probe source or build workflow was merged into `dev`.
- **Media suitability:** SD cards that cannot deliver the device's required continuous audio-stream read rate are unsuitable for device operation. Filesystem metadata-query optimization cannot compensate for insufficient sustained read throughput.
- The separate audio callback allocation/locking profile from the initial draft was not performed: the agreed scope was SD-card filesystem polling, and no real-device audio test was needed or requested. No audio-path code was changed.
- Roadmap item 6 is complete within that agreed scope. No application code changed; the measured outcome and architectural decision are recorded in `docs/architecture/PLAYLISTS.md`.

## Completed work: WAV import queue extraction and batch reporting

- PR [#47](https://github.com/DIME-TILL-DEATH/EgoApp/pull/47) was squash-merged into `dev` on 2026-12-07 as commit [`eab047c`](https://github.com/DIME-TILL-DEATH/EgoApp/commit/eab047c2c52c1508be09a066420ec566bfaea0bb).
- Following TDD, the regression test for aggregation of skipped and failed WAV items was added before the implementation.
- Extracted asynchronous decoder and sequential WAV batch lifecycle into `WavImportQueue`. `SdContentModel` retains workspace/path validation, destination selection, QML-facing notifications, and combines MIDI/WAV outcomes.
- The queue owns decoder and writer lifetimes, sequential processing, cancellation, generation-guarded queued work, and structured per-file outcomes: imported, skipped, failed, and cancelled.
- Workspace switches cancel the active item and mark pending items cancelled. Failed/cancelled writes discard temporary output and preserve source files and previous destinations. Previously committed independent items remain committed.
- Batch reporting now includes imported/skipped/failed/cancelled totals and the individual skipped/failed/cancelled items, replacing last-error-wins reporting. Mixed MIDI/WAV batches retain successful MIDI copies when a WAV item fails.
- Regression coverage includes successful and failed decoding, destination collisions, partial writes, commit failures, one-writer-per-output behavior, workspace cancellation, mixed batch outcomes, and aggregated skipped/failed item reporting.
- CI run [47881945189](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/47881945189) completed successfully: repository formatting, Ubuntu 22.04 Debug/tests and Release build, Windows Server 2022 Debug/tests and Release build, macOS 15 Intel Debug/tests, and Windows 11 ARM64 Debug/tests all passed.
- No outstanding implementation or CI follow-up remains for this work package.

## Current baseline

- PR #48 implements first-run Workspace selection, mounted-root EgoGIG4 SD discovery, manual rediscovery, and macOS App Store sandbox authorization integration; implementation and CI validation are complete, pending squash merge into `dev`.
- The App Store Release packaging path explicitly signs the staged app with sandbox and app-scoped bookmark entitlements; standalone packaging remains separate.
- Remaining roadmap work starts with item 2.1, firmware-aware naming and capabilities. See `docs/ROADMAP.md`.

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

Proceed with Roadmap item 2.1 (firmware-aware naming and capabilities) from the latest `dev`, following the firmware tag/source inspection procedure in `AGENTS.md`.
