# Engineering handoff

> Concise project checkpoint. Permanent engineering rules live in `AGENTS.md`; subsystem contracts live in `docs/`.

**Updated:** 2026-12-08  
**Integration branch:** `dev`  
**Active topic branch:** [`feature/workspace-startup-selection`](https://github.com/DIME-TILL-DEATH/EgoApp/tree/feature/workspace-startup-selection)  
**Active PR:** [#48](https://github.com/DIME-TILL-DEATH/EgoApp/pull/48)  
**Latest code integration:** [`4792ab2`](https://github.com/DIME-TILL-DEATH/EgoApp/commit/4792ab28b84e8c4deaa933545bcff44ee9ce93b9)  
**Previous documentation checkpoint:** [`d9e1672`](https://github.com/DIME-TILL-DEATH/EgoApp/commit/d9e1672701fc38d24e518f8f063c75442560f2b3)

## Active design clarification: first-run workspace selection (Roadmap item 4.1)

The scope of item 4.1 has been clarified with the owner. Implementation is in progress on the active topic branch; startup selection and UiCore-to-QML discovery presentation are implemented, while persistent platform authorization remains outstanding.

### Agreed user-facing policy

- Both Standalone and App Store builds require an explicit workspace selection on first launch. Do not create a default workspace automatically in the app sandbox, home directory, or another implicit location.
- The workspace is the actual SD-card root expected by EgoGIG. A root-level `system.ego` marks a discovery candidate. There is only one workspace per SD card; do not search inside subdirectories.
- On startup, first try the previously selected workspace. If it is available and accessible, open it directly without discovery or a prompt.
- If no workspace has been selected, or the saved workspace is missing/inaccessible, run best-effort mounted-volume discovery. Inspect only each mounted volume's root for `system.ego`; never recurse.
- If one candidate is found, tell the user which volume contains a workspace and ask whether to open it. If multiple mounted volumes contain candidates, let the user choose one. If the user declines or no usable candidate is found, offer manual folder selection.
- A volume that cannot be inspected due to sandbox restrictions, permissions, or I/O errors is **unknown**, not evidence that it has no workspace. Discovery must not overstate that no workspace exists.
- Discovery is only for initial setup or recovery. Do not rescan on ordinary launches when the saved workspace is accessible.

### Platform-specific authorization

- Standalone follows the same selection/discovery UX but uses ordinary filesystem access; it does not need security-scoped bookmarks.
- App Store discovery is best effort. Listing a mounted volume or detecting its path does not grant sandbox access to its contents or persistent authorization.
- An in-app "open this workspace?" confirmation is not a macOS authorization grant. For an App Store candidate, after confirmation, obtain user-selected folder access through the native system folder-selection panel (for example, open it at the detected workspace so the user confirms the folder).
- Persist a security-scoped bookmark for the authorized workspace, resolve it on later launches, and keep the security scope active while workspace files are in use. Handle stale/unresolvable bookmarks and scope activation failures by returning to discovery/manual selection; never fall back to an internal workspace.
- Keep Apple-specific bookmark/scope code in a narrow macOS adapter. Do not pull platform APIs into workspace/domain logic.
- The WAV converter remains outside this scope: it has independent source and destination dialogs and must not be coupled to the main application's workspace bookmark absent a separately demonstrated requirement.

### Implementation direction and open validation

- Keep mounted-volume discovery separate from `WorkspaceCoordinator`. Discovery should return candidate roots and explicit outcomes (found, not found among readable volumes, partially/fully inaccessible, I/O error); workspace validation and transactional activation remain with the existing workspace/application services.
- Test through injected volume-discovery and bookmark/access providers. TDD must cover saved-workspace restoration, first-run, missing/unreadable workspace, no/one/multiple candidates, accept/decline, manual selection, invalid marker/workspace, inaccessible volumes, no recursive search, bookmark persistence/restoration/staleness, scope activation failure, and Standalone parity.
- Ensure startup does not initialize models against a fabricated default workspace while the user is still selecting or authorizing one.
- macOS manual validation is required for the actual system folder panel, sandbox authorization, bookmark restoration after relaunch, and SD-card removal/reinsertion. CI compilation alone cannot validate runtime sandbox behavior.
- The initial startup wiring, `WorkspaceCoordinator`, `UiCore`, QML folder selection, macOS packaging configuration, and workspace lifecycle documentation have been inspected. The obsolete default-workspace fallback description has been removed from `docs/architecture/WORKSPACES.md`; App Store/Standalone runtime selection and native authorization remain implementation work.
- macOS packaging finding: CMake builds one executable and stages copies of the same bundle for App Store and Standalone; there is no existing compile-time distribution switch. The implementation must add an explicit per-package marker (for example, a custom bundle Info.plist key) and read it in the narrow macOS adapter rather than infer the mode from volume visibility or filesystem errors.
- The current App Store entitlement file has sandbox and user-selected read/write access, but does not yet include `com.apple.security.files.bookmarks.app-scope`. Apple documents that entitlement as required to use app-scoped security bookmarks ([Apple documentation](https://developer.apple.com/documentation/professional-video-applications/enabling-security-scoped-bookmark-and-url-access)). The bookmark adapter must keep a resolved scope active while the workspace is in use and balance it on release ([NSURL security-scoped URL lifecycle](https://developer.apple.com/documentation/foundation/nsurl)).
- The App Store vs Standalone distinction should be determined from the existing build/packaging configuration, not guessed from runtime filesystem behavior. Reuse an existing explicit build configuration if one exists; do not introduce a second overlapping switch without need.

## Active implementation: workspace selection startup (Roadmap item 4.1)

- Topic branch: `feature/workspace-startup-selection`; draft PR [#48](https://github.com/DIME-TILL-DEATH/EgoApp/pull/48), targeting `dev`.
- The first TDD red phase is confirmed by CI run [47912261569](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/47912261569): formatting and Release builds passed; Debug test builds compiled, and only the two new expected tests failed. Both failures pinpointed the old startup behavior setting `SdContentModel::rootPath()` to an implicit default path. All other tests in those jobs passed.
- Added injectable mounted-volume and filesystem-marker inspection contracts in `uicoredependencies.h`.
- Implemented `WorkspaceRootDiscovery` and the Qt `QStorageInfo` mounted-volume provider. It inspects only each mounted root for a regular `system.ego` file, distinguishes absent/invalid markers from unreadable volumes, and reports Complete/Partial/Unavailable discovery. It never activates a workspace.
- Added `workspace_discovery_tests`: root-only inspection (including nested-marker rejection), unreadable-volume distinction, all-volumes-unavailable, invalid marker, and empty-volume behavior.
- UiCore now runs the injected discovery service only when WorkspaceCoordinator reports selection required. A valid saved workspace bypasses discovery. Candidates and partial/unavailable status are exposed to QML, and retry is supported.
- QML presents candidate volumes and incomplete-discovery information separately, so a partially inspected set does not imply that all other volumes are empty. Choosing a candidate only opens the folder dialog at that root; the user must confirm the actual folder. Manual selection remains available when there are no candidates or the user declines.
- Added English/Russian translation source entries for the workspace discovery prompts.
- Automated tests cover discovery-on-selection-required, no discovery for a valid saved workspace, candidate exposure, partial status, and retry. The full access lifecycle is not yet implemented.
- Production startup now distinguishes selection-required from failure. `WorkspaceCoordinator::initialize()` no longer creates a default workspace; absent, unsafe, or inaccessible saved paths return a successful selection-required result without configuring PlaylistService or SdContentModel.
- `UiCore` exposes `workspaceSelectionRequired`, initializes localization even while selection is pending, and clears the state only after a successful transactional manual selection. QML displays a workspace-selection prompt and disables the playlist and SD-content editors until a workspace is active.
- Updated workspace architecture documentation to remove the obsolete default-workspace fallback description.
- **Not yet implemented:** structural workspace validation of a candidate before activation, explicit candidate accept/decline state, persistent App Store security-scoped bookmark creation/restoration and scope lifetime, explicit Standalone/App Store runtime distinction, and manual macOS sandbox validation. The folder dialog is used to obtain user confirmation; do not treat volume discovery or a displayed candidate as authorization. WAV converter remains out of scope.
- Root-only discovery baseline CI run [48022468518](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/48022468518) completed successfully across formatting, Linux Debug tests, Windows/macOS Debug builds/tests, and Linux/Windows Release builds. The full CI rerun for the UiCore wiring and localized prompt changes, [48027491925](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/48027491925), completed successfully: repository formatting, Ubuntu Debug/tests, macOS Debug/tests, Windows x64 Debug/tests, Windows ARM64 Debug/tests, and Ubuntu/Windows Release builds all passed. Candidate, complete-empty, and incomplete-empty states use separate QML labels, so unreadable volumes are not misreported as empty. macOS sandbox behavior still requires manual validation; CI cannot establish runtime authorization correctness.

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

- Repository-wide C++/QML formatting, formatter configuration, script, and CI validation are integrated.
- Project-wide minimum CMake version is 3.25, including configurations using Qt 6.7.
- CI uses CMake 3.25.2 for Linux Qt 6.11 and Qt 6.12 jobs.
- The staged repository-maintenance plan is complete; see PRs [#41](https://github.com/DIME-TILL-DEATH/EgoApp/pull/41) and [#42](https://github.com/DIME-TILL-DEATH/EgoApp/pull/42).
- The active roadmap has been reorganized into an execution sequence with work plans and acceptance criteria. See [`docs/ROADMAP.md`](docs/ROADMAP.md).
- The 4.1 design is recorded above and in [`docs/ROADMAP.md`](docs/ROADMAP.md). The active topic branch now contains the first startup-policy implementation slice; see the active implementation section above.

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

Continue Roadmap item [4.1 — First-run workspace selection, disk discovery, and persistent access](docs/ROADMAP.md) on `feature/workspace-startup-selection`: wire the tested root-only discovery service into startup orchestration and QML candidate confirmation/manual fallback, then implement App Store bookmark/folder-panel authorization and Standalone parity. Do not switch to item 2.1 until 4.1 is complete.
