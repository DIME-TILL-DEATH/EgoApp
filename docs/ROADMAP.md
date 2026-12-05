# Roadmap

### Application onboarding and changelog

Implement a lightweight, informational application tour using native Qt Quick/QML capabilities. Prefer a Spotlight-style presentation: dim the application around the current target, highlight the relevant interface area, and show a concise explanatory card. Keep the implementation proportionate; do not add a third-party tour dependency or unnecessary abstractions.

**Tour content and presentation:**
- The tour is informational only. It must not require the user to perform actions, change application state, select a workspace, create playlists, or add media.
- It must remain useful on a first launch when the workspace, playlists, and SD-card content are empty. Highlight persistent interface controls and panels, never individual playlist entries or files whose presence depends on user data.
- Explain the workspace selector and its role.
- Explain the playlist area as the place where songs in the selected playlist are displayed and managed.
- Explain the SD-card area as the place where files and folders are displayed and managed, including adding WAV/MIDI files and folders.
- Explain the audio controls and playback area, and point out the Help menu and available help resources.
- Place a short explanatory heading/label above the highlighted playlist and SD-card areas where practical; use the tour card for the fuller description.
- Use the same content and behavior whether the tour is started automatically or replayed manually. Do not create demo content or otherwise modify user data.

**Qt/QML implementation direction:**
- Build the Spotlight presentation from Qt Quick facilities available at the project's minimum Qt version (Qt 6.7): `Overlay.overlay`, `Popup`, ordinary `Rectangle` items for dimming/highlighting, coordinate mapping such as `mapToItem()`, and standard Qt Quick animations.
- A four-rectangle dimming layer around a rectangular target is preferred for the initial implementation; avoid introducing shader/effect dependencies unless implementation evidence shows they are necessary.
- Keep the tour presentation and step sequence in QML unless source inspection reveals a concrete need for C++ support. Recalculate target geometry when the window layout changes and keep the tour card within the window.

**Onboarding behavior:**
- Show the tour on the first application launch.
- Persist onboarding state and the automatic-tour preference using the existing `QSettings` mechanism.
- Track tour completion separately from the user's preference to disable automatic display; disabling the tour must not be treated as completing it.
- Allow the user to disable automatic display at any time.
- Keep manual tour launch available at all times through **Help → Start Tour**, including after the tour has been completed or automatic display has been disabled.
- A manual replay must not silently re-enable automatic display or reset the completion state.

**Changelog behavior:**
- Persist the last acknowledged application version using `QSettings`.
- On startup, compare the stored version with the current application version.
- Show the changelog when a previously acknowledged version is older than the current version.
- Update the stored version only after the changelog has been acknowledged, not merely when the application starts.
- Handle missing version information (first installation), equal versions, and version downgrades explicitly. A first installation should use the onboarding flow rather than presenting an upgrade changelog.

Before implementation, inspect the existing application settings and startup lifecycle. Define the meaning of dismissing an unfinished tour, the changelog content source and presentation, and the interaction between onboarding and version-update notifications.

Use TDD for state transitions, startup decisions, and any geometry/visibility behavior that can be tested reliably. Update relevant documentation alongside implementation.

### Legacy SoX WAV converter hardening (approved)

Bring the isolated legacy `WavConverterLib` / `WavConverterShell` utility to a safe, deterministic, testable state. This work must not refactor the primary Qt audio path (`UiCore`, `SdContentModel`, or related application architecture); touch application code only for the explicitly listed WAV-header reuse and external-tool launcher integration.

**Execution sequence (TDD; keep each stage as a coherent change):**

1. **WAV primitives and SoX resampler safety**
   - Extract a SoX-independent `WavHeader` library and make both converter and `MediaImportService` use it without changing the application's existing 44-byte PCM header output.
   - Replace QObject-based WAV utilities with small stateless helpers; parse RIFF chunks correctly, stream payloads, validate alignment/size/overflow, and write atomically.
   - Make SoX initialization process-wide and serialized; use RAII for every SoX resource, check every SoX return value, return structured errors, validate format parameters, and safely handle paths not representable in the local 8-bit encoding.
   - Prevent source overwrite and implicit destination overwrite; use unique/temporary files and clean up on every failure.
   - Add golden/header unit tests and conditional SoX integration tests (skip only when the matching library is unavailable).

2. **Converter Core lifecycle and batch semantics**
   - Snapshot configuration at start; reject mutations while running; retain the double-start guard.
   - Add cancellation, progress, per-file success/failure results, accurate counters, and exactly-once completion signaling.
   - Generate safe `.wav` output names from complete base names; validate prefix/suffix, prevent collisions and source overwrite, and keep the supported output format fixed at 44.1 kHz / 16-bit / stereo.
   - Expand deterministic stub-resampler tests for settings snapshots, cancellation, failures, naming, collisions, and settings migration.

3. **QML, localization, and application integration**
   - Pass actual supported UI settings to Core, explain the max-size field in bytes, add explicit overwrite control, disable mutable controls while running, expose cancel/progress, and list file-level errors.
   - Replace URL parsing in QML with a C++ `QUrl::toLocalFile` helper; localize user-facing strings and add Russian translations.
   - Rename converter identifiers consistently, fix the Linux executable name, verify macOS bundle layout, and cover launcher behavior with a fake platform test.
   - Add a QML integration test proving the UI contract reaches Core.

4. **Build, licensing, documentation, and verification**
   - Fail early with actionable CMake diagnostics when a platform's SoX binary is missing; do not fabricate or modify third-party binaries.
   - Record SoX/codecs versions, build configuration, and applicable license texts in `THIRD_PARTY_LICENSES.md`; leave unknown build provenance explicitly unresolved.
   - Update affected architecture/platform/AI documentation and `HANDOFF.md` in the same coherent changes.
   - Run formatter checks and all available CI tests; report platform/runtime checks that cannot be performed in the available CI matrix.

**Acceptance constraints:** preserve user data; no SoX calls outside the serialization guard; no unchecked SoX API results; no successful result before committed output; no stale temp files; no implicit overwrite; no `qDebug` or IR/Convertor legacy naming in converter code; and no unrelated refactoring of the main application.

Remove this execution plan from the active roadmap when the approved work is complete; retain evidence and historical details in `HANDOFF.md` / Git history.

### Меню настройки MIDI

Изучить, какие настройки MIDI доступны в устройстве, и разработать отдельное окно, позволяющее их настроить. В окне должно быть предупреждение, начиная с какой версии прошивки доступны эти настройки.

### macOS App Store workspace authorization

The App Store sandbox build needs an explicit user-selected external workspace and persistent security-scoped bookmark access. A path string alone is not authorization. The converter's file/destination access must be handled in the same design; inherited helper UI must not be assumed to receive the parent's file-panel permissions.

Before implementation, define first-run and missing-bookmark behavior, bookmark lifetime across workspace switches, converter process/file access, and Standalone-vs-App-Store policy. Add TDD coverage for selection, bookmark persistence/resolution, stale/revoked access, failed scope activation, and rollback.

### Firmware-aware naming and capabilities

Investigate filename/folder constraints and feature capabilities against the relevant released EgoGIG firmware tag and current `main`. Do not infer visible UI character support from FatFs configuration alone. Keep folder names distinct from WAV/MIDI basename rules and define conservative behavior for unknown/newer firmware versions.

### Legacy SoX WAV converter hardening (approved)

Bring the isolated legacy WAV converter to a safe, deterministic, testable state without refactoring the primary Qt audio path, UiCore, SdContentModel, or unrelated application code. Preserve source files and existing user data. Implement with TDD: add/fail focused tests before each behavior change, keep implementation and tests in the same logical change, and update subsystem/platform documentation with the code.

**Stage 1 — WAV primitives and SoX resampler**
- Extract a small SoX-independent WavHeader library shared by the converter and MediaImportService; preserve the application's existing 44-byte PCM header byte-for-byte with a golden test.
- Replace QObject-based WavUtils and duplicate header generation with free/static WAV utilities.
- Make resampling reentrant at the function level; serialize every SoX API interaction behind one process-wide mutex and initialize/quit SoX through a process-lifetime RAII guard.
- Own SoX formats, effects chains, and effects with RAII; check every SoX return value and report a translated, actionable Result error.
- Validate input format settings and paths; protect the source and existing destination by default, with explicit overwrite opt-in.
- Parse RIFF chunks correctly, stream audio data, align truncation to blockAlign, handle odd data padding and 32-bit RIFF limits, and use destination-local temporary files with atomic finalization and cleanup on every failure.
- Handle paths that cannot be represented in the local 8-bit encoding through safe ASCII staging paths; cover Unicode path-selection logic in portable tests and run Windows-specific coverage when CI permits.

**Stage 2 — Converter Core lifecycle and file results**
- Replace untyped output-format updates with validated typed settings and immutable per-run snapshots; reject setters while a run is active.
- Preserve the single-run guard. Add cancellation checked between files and during streamed copy, progress reporting, and exactly-once terminal signaling for success, failure, and cancellation.
- Separate per-file success and failure signals and make counters reflect actual results.
- Generate safe .wav output names from completeBaseName, validate prefix/suffix, prevent source overwrite, and resolve same-basename collisions deterministically without silent replacement.
- Cover lifecycle, snapshots, cancellation, names, collisions, settings migration, and terminal-signal cardinality with the existing stub resampler.

**Stage 3 — QML, localization, and application integration**
- Pass actual UI format/size settings to Core; explain max file size in bytes and remove unsupported format choices if the converter only emits 44.1 kHz/16-bit output.
- Move file URL conversion to a C++ QUrl helper; localize all user-visible strings and add Russian translations using the repository's translation workflow.
- Disable mutable controls during conversion, add Cancel/progress, and show per-file failures in the summary.
- Restrict or validate source formats against the formats actually supported by the bundled SoX build.
- Fix converter naming and the Linux launcher legacy executable name; preserve the verified macOS deployment layout (the executable is packaged under the app bundle's Contents/MacOS, not itself a nested .app) and add FakeExternalToolPlatform coverage.

**Stage 4 — Build, licensing, CI, and documentation**
- Make CMake fail early with a clear message when the platform/architecture SoX library is missing. Inventory actual bundled SoX/codecs versions and build configuration; add THIRD_PARTY_LICENSES.md with applicable license texts and explicitly record any configuration that cannot be established from repository evidence.
- Add/register Qt Test targets for WAV header, optional SoX integration (QSKIP when unavailable), Core stub behavior, launcher, and QML settings propagation.
- Run repository formatting and all feasible CI configurations; inspect CI logs and fix regressions rather than treating remote writes as verification.
- Update converter/build/platform documentation and HANDOFF.md with verified behavior, test evidence, platform limitations, and remaining TODOs.

**Acceptance criteria:** no unsafe SoX object copying or unguarded SoX calls; no source overwrite; no success before durable output completion; no leaked temporary files; actual UI settings reach Core; accurate per-file results; no legacy IR/Convertor identifiers or converter qDebug calls; formatter and feasible CI checks pass. Do not invent unavailable platform binaries or claim untested platform support.

**Known investigation notes:** the tracked Linux libsox.so is ELF x86_64 only and CMake rejects other Linux architectures; the tracked macOS libsox.a is a universal x86_64/arm64 archive. The macOS deployment currently places wavconverter inside EgoGIG.app/Contents/MacOS; launcher changes must follow the actual bundle layout. The Linux launcher previously referred to the obsolete IrConverter name and is corrected on this branch.

### Remaining review candidates not covered by the approved stages

The following performance concerns are deliberately kept outside the current execution sequence. Validate them against current code and measure before proposing an implementation; they are not approved work packages.

#### Performance follow-up

- **Filesystem work in playlist `data()`:** media-presence roles perform filesystem checks while data is queried. Measure the impact on realistic long playlists and slower/removable SD media before selecting a cache strategy. Any cache must be invalidated on workspace changes and filesystem watcher events, and must not make stale availability state authoritative.
- **Audio callback allocations and locking:** the review reports two `QByteArray` allocations and a mutex in `AudioMixer::readData()`. Treat this as a real-time-path concern, but profile and inspect the callback contract before redesigning it. Prefer bounded/preallocated buffers and a synchronization design that avoids blocking the audio callback.

New feature work is scoped when requested. Before implementation, agree on the goal, user-visible behavior, acceptance criteria, compatibility constraints, and validation strategy. Use TDD for new behavior and update the relevant subsystem documentation in the same coherent change.

Keep this file focused on future approved work only. Completed implementation plans, historical stage details, CI evidence, and session checkpoints belong in Git history or the current [engineering handoff](../HANDOFF.md), not in the active roadmap.
