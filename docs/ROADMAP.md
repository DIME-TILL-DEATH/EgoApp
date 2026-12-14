# Roadmap

This document contains approved future work only. It is intentionally ordered to reduce dependencies and keep each change independently reviewable; the order is a working sequence, not a priority ranking.

## 1 Onboarding and release communication

### 1.1 Informational application tour and changelog

**Goal:** Introduce the application to new users and communicate changes after upgrades without changing user data or application state.

**Tour behavior and content:**
- Implement a lightweight Spotlight-style tour with native Qt Quick/QML facilities available in Qt 6.7. Prefer `Overlay.overlay`, `Popup`, rectangles for dimming/highlighting, coordinate mapping, and standard animations. Start with four dimming rectangles; do not add a third-party dependency or shader/effect layer without evidence.
- Keep the tour informational. It must not require actions, workspace selection, playlist creation, or media import, and must never create demo data.
- Make it useful on first launch with an empty workspace, playlist, and SD-card view. Highlight persistent controls and panels, not user-created rows/files.
- Explain the workspace selector, playlist area, SD-card file library (including WAV/MIDI and folder addition), playback controls, Help menu, and available help resources.
- Explain playback volume in two distinct tour steps: first the two playlist-track output controls, then the SD-library preview control. Highlight only the controls described by the current step.
- Add short explanatory labels above playlist and SD-card areas where practical; use the tour card for detailed explanations.
- Player panels show the player name and currently playing work on separate lines; the work-name line stays empty when idle.
- Keep automatic and manual tour content/behavior identical. Recalculate target geometry when the window layout changes and keep the card inside the window.
- Keep presentation and step sequence in QML unless implementation evidence demonstrates a concrete C++ requirement.

**Onboarding state:**
- Use existing `QSettings` persistence.
- Track tour completion separately from the user's automatic-display preference. Disabling automatic display is not completion.
- Always show the first-run tour on first launch, even though the automatic-display checkbox defaults to checked. After the tour is completed, honor that preference for subsequent launches.
- Keep **Help → Start Tour** available at all times.
- Manual replay must not re-enable automatic display or reset completion state.
- Dismissing an unfinished tour leaves it incomplete; the next automatic launch starts again from the first step.
- The “Don’t show automatically” checkbox defaults to checked and controls future automatic display after the first tour has been completed. The first automatic tour is shown even while this preference is checked.
- Help → Start application tour is always available. Manual replay does not alter completion or automatic-display preference.
- Changelog is shown when no acknowledgement baseline exists (including on a clean first launch) or when the current semantic application version is newer than the last acknowledged version. It remains pending while the tour is active or incomplete. Once the tour is completed, the changelog appears before workspace discovery when no workspace is selected; workspace discovery waits until the changelog is acknowledged or dismissed. The stored version advances only when the user acknowledges the changelog.
- If both notices are eligible, show the tour first and leave the changelog pending until the tour is completed.

**Changelog behavior:**
- Persist the last acknowledged application version.
- If no version has been acknowledged yet, show the current release changelog after the tour. Otherwise compare the stored version with the current application version and show the changelog only for a newer release.
- Update the stored version only after acknowledgement, not merely on startup.
- Define behavior for missing version, equal versions, and downgrades. A missing baseline makes the current release changelog eligible for both new and existing installations.
- Changelog content is maintained as localized HTML Qt resources, separate from the dialog presentation. The tour takes precedence; the changelog remains pending until tour completion.

**Acceptance criteria:**
- TDD covers automatic-tour preference/completion decisions and semantic version comparison, including first install, equal versions, upgrades, downgrades, and invalid version strings.
- Manual replay uses the same tour sequence and never changes completion; dismissing any active tour does not mark it complete.
- Geometry/visibility behavior is tested where reliable; remaining layout behavior is manually checked at supported window sizes.
- Tour and changelog do not modify workspace, playlist, or media data.
- Help/documentation describes the final user-facing behavior.

## 2 Settings abstraction and adapter organization

**Status:** Implementation and cross-platform CI integration in progress on `refactor/settings-abstraction`.

**Goal:** Isolate application settings persistence from workspace and UI composition without changing stored keys, values, or startup behavior.

**Implementation plan:**
- Audit every settings consumer and distinguish the shared settings-store abstraction from workspace-specific persistence policy.
- Move the settings-store interface and Qt-backed adapter into a dedicated `settings/` module only after its dependency boundary is clear.
- Keep workspace path/bookmark transaction policy in the workspace subsystem; keep localization preference behavior in localization.
- Preserve injectable settings storage for deterministic tests and retain the existing QSettings organization/application identifiers and keys.
- Add or adapt tests for read defaults, writes/removals, sync failures, and workspace preference rollback.
- Ensure every explicitly enumerated CI test-target list builds the new test executable before CTest runs.
- Update architecture and developer documentation with the final dependency direction.

**Acceptance criteria:**
- No user settings are renamed, migrated, or discarded by the structural refactor.
- Workspace and localization depend on a narrow settings abstraction rather than UI composition internals.
- Tests cover persistence failure and rollback behavior; normal startup and language-preference behavior remain unchanged.

## Completed roadmap work

### Application tour, changelog, SD browser and player usability

**Status:** Completed and integrated via [PR #59](https://github.com/DIME-TILL-DEATH/EgoApp/pull/59).

- Added the localized first-run application tour and version-aware changelog dialog, including persisted completion/acknowledgement state and Help-menu replay.
- Clarified playlist playback versus SD-library preview volume in separate tour steps; player panels show player and current-work labels on separate lines.
- SD browser displays device-supported WAV tracks and their same-basename MIDI sidecars; MP3 remains an import-only source format converted to WAV.
- Added full-tree drag-and-drop to SONGS while preserving directory-specific delegate drops; corrected folder imports from URLs with trailing separators.
- Restored centralized workspace/playlist issue notifications and extracted the bounded, scrollable changelog dialog.
- Regression coverage includes onboarding content/state, media filtering/import behavior, and related model/UI contracts.
- CI passed on macOS 15 Intel / Qt 6.7.3, Windows 11 ARM64 / Qt 6.12.1, Windows Server 2022 / Qt 6.12.1, Ubuntu 22.04 / Qt 6.12.1, both Ubuntu and Windows Release builds, and repository formatting in [PR workflow run #49273407419](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/49273407419).

### Playlist model refresh for externally created directories

**Status:** Completed and integrated into `dev`.

- External playlist directory discovery, including nested/deep directories, is implemented and merged via [PR #53](https://github.com/DIME-TILL-DEATH/EgoApp/pull/53).
- External rename/deletion reconciliation and preservation of unchanged playlist models are implemented via [PR #54](https://github.com/DIME-TILL-DEATH/EgoApp/pull/54).
- Regression coverage includes watcher lifecycle, nested discovery, external rename/removal, and preservation of active selection/model state.
- CI passed for macOS 15 Intel, Ubuntu 22.04, Windows Server 2022, Windows 11 ARM64, and repository formatting in [run #48553969951](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/48553969951).
