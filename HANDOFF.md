# Engineering handoff

> Concise project checkpoint. Permanent engineering rules live in `AGENTS.md`; subsystem contracts live in `docs/`.

**Updated:** 2026-12-09  
**Integration branch:** `dev`  
**Active topic branch:** [`feature/workspace-startup-selection`](https://github.com/DIME-TILL-DEATH/EgoApp/tree/feature/workspace-startup-selection)  
**Active PR:** [#48](https://github.com/DIME-TILL-DEATH/EgoApp/pull/48)  
**Latest branch head:** [`12052ab`](https://github.com/DIME-TILL-DEATH/EgoApp/commit/12052abc6837bee31f86fe8dea95c256c014306b)  
**Previous documentation checkpoint:** [`97a7827`](https://github.com/DIME-TILL-DEATH/EgoApp/commit/97a7827310d5f29ae09363b6c6bfcccb16ca0066)  

## Active design clarification: first-run workspace selection (Roadmap item 4.1)

The scope of item 4.1 has been clarified with the owner. The active branch implements first-run selection, root-only discovery, structural candidate validation, App Store security-scoped bookmark persistence/restoration, native folder authorization, and Standalone parity. Full CI passed on the implementation commit; a documentation-only rerun is in progress. Real macOS sandbox interaction and removable-volume lifecycle still require owner-side validation.

### Agreed user-facing policy

- Both Standalone and App Store builds require an explicit workspace selection on first launch. Do not create a default workspace automatically in the app sandbox, home directory, or another implicit location. Until selection succeeds, the main application window remains hidden and a separate modal startup window is shown; closing it exits the application.
- The workspace is the actual SD-card root expected by EgoGIG. A root-level `system.ego` marks a discovery candidate. There is only one workspace per SD card; do not search inside subdirectories.
- On startup, first try the previously selected workspace. If it is available and accessible, open it directly without discovery or a prompt.
- If no workspace has been selected, or the saved workspace is missing/inaccessible, run best-effort mounted-volume discovery. Inspect only each mounted volume's root for `system.ego`; never recurse.
- If one candidate is found, tell the user which volume contains a workspace and offer direct selection. Standalone activates it after the user's click without a second folder confirmation or permission prompt. If multiple mounted volumes contain candidates, list them as individual choices. If no usable candidate is found, offer manual folder selection.
- A volume that cannot be inspected due to sandbox restrictions, permissions, or I/O errors is **unknown**, not evidence that it has no workspace. Discovery must not overstate that no workspace exists.
- Discovery is only for initial setup or recovery. Do not rescan on ordinary launches when the saved workspace is accessible.

### Platform-specific authorization

- Standalone uses ordinary filesystem access and does not ask the user to grant permissions. Selecting one discovered candidate activates it directly; the Other action opens the regular folder picker.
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
- Startup wiring, `WorkspaceCoordinator`, `UiCore`, QML selection, macOS packaging, and workspace lifecycle documentation are implemented. The obsolete default-workspace fallback description has been removed from `docs/architecture/WORKSPACES.md`.
- Owner review found two QML presentation defects in the startup dialog: it used a plain `Window` rather than `ApplicationWindow`, and the visible content was not fully driven by QML states. Follow-up fix: use a themed `ApplicationWindow` and a child Qt Quick `StateGroup`; `ApplicationWindow` does not inherit from `Item` and therefore has no `state` property. The `StateGroup` owns `workspaceFound`, `workspaceNotFound`, and `workspaceDiscoveryIncomplete` and controls the messages and action rows. The QML integration test asserts the dialog type, palette-matched background, and presence of the `StateGroup`. CI for this follow-up is pending.
- macOS packaging finding and resolution: CMake builds one executable and stages copies of the same bundle for App Store and Standalone. The base bundle Info.plist contains `EgoGIGDistribution=Standalone`; the App Store staging step changes it to `AppStore` before signing. The narrow macOS adapter reads this explicit marker.
- The App Store entitlement file now includes `com.apple.security.files.bookmarks.app-scope`, in addition to sandbox and user-selected read/write access. Apple documents this entitlement for app-scoped security bookmarks ([Apple documentation](https://developer.apple.com/documentation/professional-video-applications/enabling-security-scoped-bookmark-and-url-access)). The adapter keeps the active scope alive until a workspace switch commits or UiCore is destroyed ([NSURL security-scoped URL lifecycle](https://developer.apple.com/documentation/foundation/nsurl)).
- App Store vs Standalone is determined by the per-bundle Info.plist marker, not filesystem behavior. No compile-time duplicate switch was introduced.

## Active extension: manual EgoGIG4 SD rediscovery

- The startup window is now named `WorkspaceDiscoveryDialog` and is also reusable after a workspace has been selected.
- File → **Find EgoGIG4 SD card…** opens the dialog and starts a fresh mounted-root scan. The command is available with an active workspace.
- Manual rediscovery runs the root scan on a Qt Concurrent worker after yielding briefly so the progress state can render. Candidate structural validation and selection remain on the UiCore thread. A progress state and busy indicator are shown while the scan runs; UiCore waits for an outstanding scan to finish before destruction.
- Rediscovery clears stale candidates, reports found/not-found/partial results, and does not change the active workspace. A candidate is activated only after an explicit user choice through the existing transactional workspace-switch path.
- Added UiCore coverage for rediscovery with an active workspace and QML integration coverage for the visible progress state and preservation of the active workspace. English/Russian translation sources and workspace architecture documentation were updated.
- CI run [48266760479](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/48266760479) passed repository formatting; Ubuntu, Windows, macOS, and Release build jobs were still running at this checkpoint. Do not treat the extension as CI-validated until those jobs complete.

## Active implementation: workspace selection startup (Roadmap item 4.1)

- Topic branch: `feature/workspace-startup-selection`; draft PR [#48](https://github.com/DIME-TILL-DEATH/EgoApp/pull/48), targeting `dev`.
- Startup no longer creates an implicit Workspace. Standalone restores the saved path with ordinary filesystem access. App Store requires a saved app-scoped bookmark; a legacy path without a bookmark is ignored.
- Root-only discovery uses `QStorageInfo::mountedVolumes()` and checks only each mounted root for a regular `system.ego` file. It distinguishes missing/invalid markers from unreadable volumes and reports Complete/Partial/Unavailable.
- Before a candidate is exposed to QML, `WorkspaceCoordinator` performs a non-mutating structural validation through PlaylistService preparation. A missing `PLAYLIST` directory is valid; a present one must be a readable, non-symlink directory. Invalid candidates and inaccessible candidates are reported separately.
- UiCore runs discovery only when selection is required. An accessible saved workspace bypasses discovery. QML presents candidate volumes, incomplete-discovery and invalid-candidate warnings, retry, and manual selection. Standalone uses the folder dialog; candidate selection requires explicit confirmation.
- App Store/Standalone packaging now has an explicit per-bundle `EgoGIGDistribution` marker. The App Store bundle is marked before signing and its entitlement includes `com.apple.security.files.bookmarks.app-scope`.
- The App Store adapter uses native `NSOpenPanel`, creates an app-scoped bookmark, restores and refreshes stale bookmarks, and activates security scope for the selected Workspace. Candidate selection opens the panel at the candidate's parent so the user selects and confirms the candidate root.
- Workspace path and opaque bookmark are persisted together. A pending new scope is committed only after WorkspaceCoordinator commits the new workspace; failed/cancelled switches discard the pending scope and preserve the previous active scope. UiCore releases active scope on destruction.
- WAV Converter remains untouched and keeps its independent source/destination access flow.
- TDD coverage now includes no implicit default, root-only discovery, invalid structure, unreadable candidates, saved-workspace fast path, bookmark restore/refresh, unbookmarked-path rejection, failed bookmark recovery, authorized selection, cancellation, Standalone parity, and transactional bookmark/path rollback.
- Earlier startup/discovery validation passed in [48027491925](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/48027491925). The complete authorization implementation passed both the push CI run [48044393896](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/48044393896) and the full PR CI run [48044405073](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/48044405073), both on code commit `883dfc6`. The PR run passed repository formatting, Ubuntu/Windows/macOS Debug builds and tests, Windows ARM64 Debug tests and Release installer, and Ubuntu/Windows Release builds.
- **Remaining external validation:** real App Store sandbox behavior with a signed App Store bundle: authorize through NSOpenPanel, quit/relaunch and restore the bookmark, remove/reinsert the SD card, and test an unavailable/stale bookmark. CI compiles and exercises the adapter through fakes but cannot prove those macOS runtime behaviors. Keep PR #48 open until that owner-side check is performed.

## Active investigation: first-run SD TreeView crash

- Owner reported a macOS hard fault on first launch after clearing preferences. Crash stack: Qt 6.7 `QSortFilterProxyModel::hasChildren()` called during `QQuickTreeView` initial population.
- `SdContentEditor.qml` previously attached `sdProxyModel` unconditionally while `workspaceSelectionRequired` was true. `SdContentModel` also attached its `QFileSystemModel` source in its constructor, before any workspace root existed.
- Regression coverage: the proxy must have no source model before `setWorkspace()` and attach after selection. A first-run QML integration test creates a real `TreeView`, verifies no model/root before selection, then verifies activation after `setWorkspace()`.
- Fix: defer proxy source attachment until `SdContentModel::setWorkspace()`, bind the production TreeView model to null while workspace selection is required, and guard expansion against invalid root indexes.
- This is a working diagnosis based on the crash stack and source lifecycle; CI results are pending and do not yet prove the exact Qt 6.7 fault path on the owner's Mac.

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
- Roadmap item 4.1 implementation is on the active topic branch; see the active implementation section above. Only owner-side signed-App-Store macOS runtime validation remains.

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

Complete the owner-side macOS App Store runtime checklist for Roadmap item [4.1 — First-run workspace selection, disk discovery, and persistent access](docs/ROADMAP.md): verify NSOpenPanel authorization, bookmark restoration after relaunch, and SD-card removal/reinsertion with the signed App Store bundle. Then record the result, update CI/PR evidence, and squash-merge PR #48 into `dev` if validation succeeds. Do not switch to item 2.1 before this is complete.
