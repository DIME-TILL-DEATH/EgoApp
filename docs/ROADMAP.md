# Roadmap

This document contains approved future work and the execution sequence. It is intentionally ordered to reduce dependencies and keep each change independently reviewable; the order is a working sequence, not a priority ranking.

## Execution workflow

For every work package:

1. Start from the latest `dev` and create a short-lived topic branch. Integrate through a pull request targeting `dev`, using squash merge by default.
2. Read `AGENTS.md`, `HANDOFF.md`, and the relevant subsystem documentation. Verify the described behavior against current source and tests before editing.
3. Write down the observable behavior, invariants, compatibility constraints, and acceptance criteria before implementation. If investigation changes the scope, update this roadmap first.
4. Follow TDD: add a failing regression test for the behavior or failure mode, implement the smallest coherent change, then run focused tests and the applicable CI/build matrix.
5. Update the relevant documentation in the same change. Refresh `HANDOFF.md` with the new baseline, evidence, remaining risks, and next action.
6. Do not mark work complete until tests, formatting, supported build configurations, and any required manual/platform validation have been recorded accurately.

## 1. Build and API maintenance

### 1.1 Generate binary translation catalogs during the build

**Goal:** Remove the manual step for generating Qt binary translation catalogs.

**Work plan:**
- Inspect the root and application CMake files, existing `.ts` files, resource registration, install/package rules, and all documentation describing translation updates.
- Check which Qt Linguist CMake functions are available across the supported Qt versions, especially the Qt 6.7 minimum. Prefer the standard Qt CMake integration (such as `qt_add_translations`) when it works across the supported matrix; otherwise document and implement a compatible alternative.
- Make the affected `.qm` outputs proper build outputs/dependencies so editing a `.ts` file regenerates the corresponding catalog without requiring a clean build.
- Ensure the application loads catalogs from the generated build location and that packaging/install layouts contain the expected files.
- Remove or rewrite obsolete manual-generation instructions.

**Acceptance criteria:**
- A clean configure/build generates all required catalogs.
- Editing one translation source and rebuilding regenerates the matching catalog.
- The application and tests load translations in supported build configurations.
- Clean and incremental behavior is verified in CI; the documented workflow matches the actual build.

### 1.2 Correct misspelled public API identifiers

**Goal:** Remove spelling mistakes from public C++/QML API names without carrying compatibility aliases.

**Known identifiers to review and rename:**
- `errorOccured`
- `avaliablePlaylists`
- `posisiton`
- `Convertor`
- `chanels`
- `newCurrentPlylistInex`

**Work plan:**
- Search the complete repository for each spelling and inspect its declaration, signal/slot/property exposure, and all consumers.
- Choose the corrected spelling consistently with the surrounding API naming conventions.
- Rename declarations and usages together across C++, QML, tests, and documentation. Do not retain deprecated aliases.
- Check meta-object/QML-facing contracts and any string-based signal, slot, or property references that ordinary compiler errors may not catch.

**Acceptance criteria:**
- No old spelling remains in source, tests, QML, or maintained documentation.
- New names compile and resolve through the Qt meta-object/QML layer.
- Focused tests and the full relevant CI matrix pass.

## 2. Device compatibility and MIDI capabilities

### 2.1 Firmware-aware naming and capabilities

**Goal:** Define conservative, evidence-based filename, folder-name, and feature behavior for supported EgoGIG firmware versions.

**Work plan:**
- Follow the firmware investigation procedure in `AGENTS.md`: inspect relevant released tags and current `main` separately, verify `FIRMWARE_VER`, and trace the relevant implementation under `src/application/` and `src/include/`.
- Record the exact firmware tag/commit for every version-sensitive conclusion.
- Investigate folder-name rules separately from WAV/MIDI basename rules. Include length, character encoding, case/collision behavior, extension handling, and what the device UI can actually display.
- Do not infer visible character support from FatFs configuration alone. Trace the UI decoding/rendering path or mark behavior as unknown.
- Define how EgoApp handles unknown, newer, and older firmware versions. Prefer conservative validation and clear user feedback over assuming capabilities.
- Only after the evidence is collected, define the application-side validation/capability model and identify where it belongs in the existing architecture.

**Acceptance criteria:**
- A documented capability table distinguishes confirmed behavior, filesystem-level support, device-UI support, and unknown behavior.
- Version-sensitive claims cite the exact firmware tag/commit.
- Tests cover filename/folder validation boundaries and unknown/newer firmware behavior once the rules are established.
- No unsupported Unicode or filename compatibility claim is made.

### 2.2 MIDI settings window

**Goal:** Provide a dedicated window for configuring MIDI settings supported by the device.

**Discovery and design gate:**
- Inspect released firmware and current `main` using the procedure in `AGENTS.md`; identify the actual settings, their protocol/transport, read/write behavior, defaults, and the first firmware version that supports each setting.
- Establish how EgoApp obtains the connected/selected device firmware version and what happens when the version is unavailable or unrecognized.
- Define behavior for unsupported firmware, read failures, write failures, invalid values, and disconnects before implementing the UI.
- Agree on the concrete setting controls and user-visible descriptions based on verified firmware behavior. Do not invent settings or infer support from the manual alone.

**Implementation plan:**
- Add a separate MIDI settings window using the existing QML/C++ boundaries; keep device communication and validation out of QML.
- Show a clear warning indicating the minimum firmware version required for the relevant settings. For older or unknown firmware, disable unsupported controls or present an explicit unavailable state.
- Preserve current device settings if a read or write fails; report failures without presenting an unconfirmed value as saved.
- Add tests for version gating, settings mapping, validation, read/write failures, and disconnect behavior.

**Acceptance criteria:**
- Every exposed setting maps to a verified firmware capability and has a documented minimum version.
- Unsupported/unknown firmware is handled safely and visibly.
- Successful writes are reflected only after the device confirms them.
- Automated tests cover the defined behavior, and relevant user documentation is updated.

## 3. Media import reliability

### 3.1 Atomic no-clobber behavior for imported files

**Goal:** Guarantee that WAV and MIDI imports never overwrite a destination that appears after the initial collision check.

**Work plan:**
- Trace the current WAV and MIDI output paths, including `QSaveFile`, destination preflight checks, temporary-file placement, and platform-specific filesystem behavior.
- Define the required contract: output is prepared beside the destination, becomes visible atomically when complete, and finalization fails with a collision if another actor creates the destination in the meantime.
- Select an implementation that works on Windows 10 1809+, macOS 11+, and Ubuntu 22.04. Do not assume `link()` or `O_EXCL` is a portable drop-in replacement; document the guarantees and limitations of the selected platform APIs.
- Keep source files and any pre-existing destination untouched on every failure path.
- Add a deterministic test seam for the race between preflight and finalization rather than relying on a timing-sensitive stress test.

**Acceptance criteria:**
- A regression test creates the destination after preflight but before finalization.
- The newly created destination remains byte-for-byte unchanged and the import reports a collision.
- WAV and MIDI paths share the documented no-clobber contract.
- Failure, low-space, and filesystem-access errors preserve source data and report failure accurately.

### 3.2 Extract the WAV import queue and improve batch reporting

**Goal:** Move asynchronous WAV batch lifecycle ownership out of `SdContentModel` without changing the user-visible import contract.

**Agreed architecture:**
- Introduce a dedicated `WavImportQueue` that owns the decoder and batch lifecycle.
- Keep workspace/model-index validation, destination selection, and QML-facing model notifications in `SdContentModel`.
- Use constructor injection for collaborators and test doubles. Avoid test-only public mutation methods and interfaces that do not represent a real boundary.
- Keep the existing `MediaImportService` focused on output transactions and shared filesystem/import services; do not expand it merely to increase its size.

**Work plan:**
- Before refactoring, add regression tests for decoder success/error, destination collisions, cancellation, workspace switches, stale callbacks, progress, and mixed batch outcomes.
- Define explicit queue/item states and transitions for idle, active item, between items, failure, cancellation, and completion as appropriate.
- Preserve sequential processing, generation-based stale-callback protection, workspace-switch cancellation, one writer per output, and the existing partial-success behavior.
- Return structured per-file outcomes, including skipped items and failures.
- Replace the current last-error-wins dialog behavior with a final batch summary that retains all relevant failures and skipped items.
- Replace `SdContentModel` friend-only and `...ForTests` mutation hooks with constructor-injected collaborators or a seam that reflects actual ownership.

**Acceptance criteria:**
- The regression suite passes before and after the extraction.
- `SdContentModel` no longer owns decoder/queue lifecycle details.
- Cancellation and workspace changes cannot allow stale callbacks to mutate the current workspace.
- Every item has an unambiguous outcome, and the final UI summary reports the complete batch result.
- Existing partial-success and user-data-preservation contracts remain unchanged.

## 4. macOS App Store workspace authorization

### 4.1 Persist authorized workspace access in the sandbox build

**Goal:** Make external workspace access reliable in the macOS App Store sandbox; a stored path string alone is not authorization.

**Design work before implementation:**
- Inspect the existing macOS entitlements, workspace selection flow, settings persistence, converter launcher, and Standalone packaging policy.
- Define first-run behavior, missing/invalid bookmark behavior, stale bookmark refresh, access revocation, and behavior when the user switches workspaces.
- Decide whether bookmarks are retained per workspace or only for the current workspace, and define when security-scoped access is started and stopped.
- Trace converter access end to end. Do not assume a helper process or inherited file dialog automatically receives the parent's security-scoped permissions.
- Define and document the difference between App Store sandbox and Standalone builds.

**Implementation plan:**
- Persist security-scoped bookmarks for explicitly selected external workspaces.
- Resolve bookmarks on startup and workspace switch; handle stale, revoked, and unresolvable bookmarks with a recoverable re-selection flow.
- Scope all required workspace and converter file operations to valid access lifetimes.
- Preserve the previous workspace/assignment if authorization or workspace initialization fails.

**Acceptance criteria:**
- TDD covers selection, bookmark persistence/resolution, stale/revoked access, failed scope activation, workspace switching, converter access, and rollback.
- App Store and Standalone policies are explicit and tested where automation permits.
- Manual validation is recorded on the supported macOS baseline; CI compilation alone is not described as runtime sandbox validation.

## 5. Onboarding and release communication

### 5.1 Informational application tour and changelog

**Goal:** Introduce the application to new users and communicate changes after upgrades without changing user data or application state.

**Tour behavior and content:**
- Implement a lightweight Spotlight-style tour with native Qt Quick/QML facilities available in Qt 6.7. Prefer `Overlay.overlay`, `Popup`, rectangles for dimming/highlighting, coordinate mapping, and standard animations. Start with four dimming rectangles; do not add a third-party dependency or shader/effect layer without evidence.
- Keep the tour informational. It must not require actions, workspace selection, playlist creation, or media import, and must never create demo data.
- Make it useful on first launch with an empty workspace, playlist, and SD-card view. Highlight persistent controls and panels, not user-created rows/files.
- Explain the workspace selector, playlist area, SD-card browser (including WAV/MIDI and folder addition), playback controls, Help menu, and available help resources.
- Add short explanatory labels above playlist and SD-card areas where practical; use the tour card for detailed explanations.
- Keep automatic and manual tour content/behavior identical. Recalculate target geometry when the window layout changes and keep the card inside the window.
- Keep presentation and step sequence in QML unless implementation evidence demonstrates a concrete C++ requirement.

**Onboarding state:**
- Use existing `QSettings` persistence.
- Track tour completion separately from the user's automatic-display preference. Disabling automatic display is not completion.
- Show the tour on first launch unless the user has disabled automatic display.
- Keep **Help → Start Tour** available at all times.
- Manual replay must not re-enable automatic display or reset completion state.
- Before implementation, explicitly decide what dismissing an unfinished tour means and whether it resumes or starts again on the next launch.

**Changelog behavior:**
- Persist the last acknowledged application version.
- Compare it with the current application version at startup and show the changelog only for an acknowledged older version.
- Update the stored version only after acknowledgement, not merely on startup.
- Define behavior for first installation/missing version, equal versions, and downgrades. First installation uses onboarding rather than an upgrade changelog.
- Decide the changelog content source and presentation, and define precedence if onboarding and a changelog are both eligible at startup.

**Acceptance criteria:**
- TDD covers settings state transitions, first-run/upgrade decisions, manual replay, unfinished-tour dismissal, and notification precedence.
- Geometry/visibility behavior is tested where reliable; remaining layout behavior is manually checked at supported window sizes.
- Tour and changelog do not modify workspace, playlist, or media data.
- Help/documentation describes the final user-facing behavior.

## 6. Performance investigations

These are measurement-first candidates, not approved redesigns. Do not implement caching, lock-free structures, or other optimizations until current behavior is measured and a concrete problem is demonstrated.

### 6.1 Filesystem work in playlist `data()`

- Measure media-presence role lookup on realistic long playlists and slow/removable SD media.
- Capture a baseline for query latency and UI responsiveness.
- If the measurements justify caching, define invalidation on workspace changes and filesystem watcher events, and ensure stale availability never becomes authoritative.
- Add tests for invalidation and stale-state behavior before implementing a cache.

### 6.2 Audio callback allocations and locking

- Inspect the actual `AudioMixer::readData()` callback contract and profile the real-time path.
- Measure allocation frequency, lock wait/hold time, callback duration, and underrun behavior under representative playback.
- If evidence justifies a redesign, prefer bounded/preallocated buffers and synchronization that does not block the audio callback.
- Add deterministic tests for buffer boundaries, concurrent updates, and lifecycle transitions; verify audio behavior under stress.

**Gate for both investigations:** Record methodology, hardware/build configuration, baseline measurements, and the observed user impact. Propose implementation work only after the evidence and acceptance thresholds are reviewed.

## Out of scope

- Do not refactor `UiCore` constructors/dependency composition as part of this roadmap. That direction was explicitly deferred.
- Do not duplicate or rework the shared `WavHeader` implementation; it is already used by the main application and legacy converter.
- Do not broaden `MediaImportService` solely for code-size or abstraction symmetry.
- Do not modify third-party SoX internals.
- Release/compliance work for bundled third-party components (including unresolved LPC-10 licensing and SoX binary provenance) remains tracked separately from these application work packages.

## Completion policy

When a work package is completed, remove its implementation checklist from this active roadmap and record the completed change, CI evidence, remaining limitations, and next action in `HANDOFF.md`. Keep this document focused on work that is still planned.
