# Roadmap

This document contains approved future work only. It is intentionally ordered to reduce dependencies and keep each change independently reviewable; the order is a working sequence, not a priority ranking.

### 1 MIDI settings window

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

## 2 Onboarding and release communication

### 2.1 Informational application tour and changelog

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


## 3 Settings abstraction and adapter organization

**Goal:** Isolate application settings persistence from workspace and UI composition without changing stored keys, values, or startup behavior.

**Implementation plan:**
- Audit every settings consumer and distinguish the shared settings-store abstraction from workspace-specific persistence policy.
- Move the settings-store interface and Qt-backed adapter into a dedicated `settings/` module only after its dependency boundary is clear.
- Keep workspace path/bookmark transaction policy in the workspace subsystem; keep localization preference behavior in localization.
- Preserve injectable settings storage for deterministic tests and retain the existing QSettings organization/application identifiers and keys.
- Add or adapt tests for read defaults, writes/removals, sync failures, and workspace preference rollback.
- Update architecture and developer documentation with the final dependency direction.

**Acceptance criteria:**
- No user settings are renamed, migrated, or discarded by the structural refactor.
- Workspace and localization depend on a narrow settings abstraction rather than UI composition internals.
- Tests cover persistence failure and rollback behavior; normal startup and language-preference behavior remain unchanged.
