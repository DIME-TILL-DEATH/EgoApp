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

## 4. macOS workspace discovery and authorization

### 4.1 First-run workspace selection, disk discovery, and persistent access

**Goal:** Give both Standalone and App Store builds a predictable first-run workspace setup. Never create an implicit default workspace inside the application sandbox or another application-controlled location. The selected workspace is the actual SD-card root used by the target device.

**Shared startup policy:**
- If a previously selected workspace is saved and is currently accessible, open it directly without scanning disks or prompting.
- If no workspace has been selected yet, or the saved workspace is missing/unavailable/inaccessible, run the discovery flow below.
- Do not silently fall back to a different workspace when a saved workspace cannot be opened.
- Apply this first-run selection policy to both Standalone and App Store builds. Their difference is the authorization mechanism, not the user-facing workspace concept.

**Best-effort mounted-volume discovery:**
- Enumerate mounted volumes and inspect only the root directory of each volume. Do not recurse into subdirectories.
- A root containing `system.ego` is a workspace candidate. Validate the workspace structure before offering it; the marker alone is not sufficient proof that the workspace is usable.
- There is at most one workspace at the root of any individual SD card, but multiple mounted volumes may produce multiple candidates.
- If exactly one candidate is found, tell the user that a workspace was found on the named volume and ask whether to open it.
- If multiple candidates are found, present the candidate volumes and let the user choose which one to open.
- If the user declines, or no usable candidate is found, offer manual folder selection.
- Discovery is best effort. A volume whose root cannot be read is **unknown**, not an empty/non-workspace volume. Do not treat sandbox denial, permission errors, or transient I/O errors as proof that no workspace exists.
- Do not repeatedly scan on every launch when a saved workspace is accessible. Discovery is a recovery/initial-setup path only.

**App Store sandbox authorization:**
- The App Store build cannot assume that seeing a mounted volume or constructing its path grants permission to read it or retain access.
- If a candidate is detected, the user's in-app confirmation expresses intent but does not itself grant macOS sandbox access. Before opening it, obtain user-selected folder authorization through the system folder-selection panel (for example, open the panel at the detected volume/workspace so the user confirms that folder).
- Persist a security-scoped bookmark for the selected workspace. Resolve it on later launches and keep security-scoped access active for the period in which workspace files are used.
- If bookmark resolution fails, the bookmark is stale and cannot be refreshed, or scope activation fails, return to discovery/manual selection. Never fall back to an internal sandbox workspace.
- When the user manually selects a workspace, use the same bookmark and access-lifetime rules.
- Keep bookmark handling in a narrow macOS platform adapter; do not leak Apple APIs into workspace/domain logic.

**Standalone behavior:**
- Standalone uses ordinary filesystem access and does not need security-scoped bookmarks.
- It follows the same saved-workspace-first, discovery, confirmation, and manual-selection policy.
- Do not retain the old automatic default-workspace creation behavior for first-run setup.

**Implementation plan:**
- Trace the current application startup sequence, `WorkspaceCoordinator`, `UiCore`, QML folder selection, settings persistence, mounted-volume APIs, and both macOS packaging configurations before editing.
- Keep volume enumeration/root-marker inspection separate from `WorkspaceCoordinator`; discovery returns candidate roots and access/validation outcomes, while the coordinator remains responsible for workspace initialization and transactional switching.
- Test seams for mounted-volume discovery and bookmark/access operations are implemented. Root-only discovery and non-mutating candidate structure validation are implemented and tested; UiCore invokes discovery only when selection is required and reports invalid versus inaccessible candidates separately.
- App Store authorization is implemented with a native NSOpenPanel, app-scoped bookmark creation/restoration/refresh, transactional bookmark persistence, and a security-scope lifetime tied to the active Workspace. Standalone keeps ordinary folder selection and filesystem access. The App Store/Standalone distinction is an explicit per-bundle Info.plist marker, not a filesystem heuristic.
- Automated tests cover discovery, structure validation, bookmark restoration/failure, authorized selection/cancellation, and path/bookmark rollback. Remaining acceptance work is owner-side macOS runtime validation of NSOpenPanel sandbox grants, bookmark restoration after relaunch, and SD-card removal/reinsertion; do not treat CI as evidence for those behaviors.
- Implement the startup state flow so application models/services are not initialized against a fabricated default workspace while selection/authorization is pending.
- Preserve the existing transactional guarantees when a candidate is accepted or the user selects another workspace.
- Keep the WAV converter's independent source/destination dialogs and file access out of this work package unless a concrete shared-workspace dependency is demonstrated.

**Acceptance criteria:**
- TDD covers: no saved workspace; accessible saved workspace; missing/inaccessible saved workspace; no candidates; one candidate accepted/declined; multiple candidates; unreadable mounted volumes; invalid `system.ego` candidate; manual selection; and retry/cancel behavior.
- Tests verify that only volume roots are inspected and no recursive search occurs.
- Tests verify that first-run initialization never creates a default workspace and never silently switches to an internal path.
- App Store tests cover bookmark creation, persistence, resolution, stale bookmark handling, scope activation failure, and access lifetime. Standalone tests verify no bookmark dependency and the same selection policy.
- macOS manual validation checks real system folder-panel authorization, bookmark restoration after relaunch, SD-card removal/reinsertion, and behavior when the selected volume is unavailable. CI compilation alone is not described as sandbox runtime validation.
- Relevant workspace architecture/user documentation and `HANDOFF.md` are updated with verified behavior and remaining platform limitations.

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

## Out of scope

- Do not refactor `UiCore` constructors/dependency composition as part of this roadmap. That direction was explicitly deferred.
- Do not duplicate or rework the shared `WavHeader` implementation; it is already used by the main application and legacy converter.
- Do not broaden `MediaImportService` solely for code-size or abstraction symmetry.
- Do not modify third-party SoX internals.

## Completion policy

When a work package is completed, remove its implementation checklist from this active roadmap and record the completed change, CI evidence, remaining limitations, and next action in `HANDOFF.md`. Keep this document focused on work that is still planned.
