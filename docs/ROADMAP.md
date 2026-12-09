# Roadmap

This document contains approved future work only. It is intentionally ordered to reduce dependencies and keep each change independently reviewable; the order is a working sequence, not a priority ranking.

### 1 MIDI settings window

**Goal:** Provide a dedicated window for configuring MIDI settings supported by the device.

**Confirmed design (owner decisions):**
- Firmware 1.04.01 and newer supports configured MIDI commands; this compatibility floor is confirmed by the firmware author and must not be re-litigated.
- Open a separate `MidiSettingsWindow` from a top-level `MIDI` menu alongside File, Interface, Tools, and Help.
- Always display: “Настроенные MIDI-команды выполняются только на прошивках EgoGIG версии 1.04.01 и новее.” Do not gate this warning on a version lookup.
- No USB configuration protocol is assumed. Read/write the firmware files in the active SD-card workspace root.
- Firmware source defines `ctrl.ego` as 32 bytes (MIDI channel at byte 1; five type/value command pairs at bytes 2–11) and `midi_map.ego` as 256 bytes (99 type/value song mappings in bytes 0–197). Preserve all reserved bytes.

**Implementation status (PR #51, pending CI):**
- Added a separate QML window and a C++ controller/store; binary parsing, validation, and filesystem operations remain in C++.
- Reads `ctrl.ego` and `midi_map.ego` from the selected workspace root. Missing files use firmware zero-initialized defaults in memory and are created only after the corresponding data is explicitly saved.
- Requires exact file sizes and validates all defined MIDI fields. Preserves unknown/reserved bytes. Rejects symlinks and malformed files without overwriting them.
- Saves each file independently through a sibling `QSaveFile` transaction; the two files are not one crash-atomic transaction.
- The window has one main Save action for both dirty files. Song mappings use an editable song-number spin box (1–99) and show only the selected song's message type/value controls.
- Every time the window is opened, both files are reloaded. Closing with unsaved edits presents Save / Discard / Cancel. The permanent firmware notice is centered and enlarged.
- Controller tests cover binary layout, defaults, reserved-byte preservation, invalid/truncated files, range validation, write failures, and reload/discard semantics.

**Remaining validation:**
- Confirm current-head formatting, translation synchronization, configure/build, controller tests, and platform CI in PR #51.
- Verify QML runtime behavior through CI/build evidence and owner review before merging.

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

## 4 Refactor long playlist and playback functions

**Goal:** Reduce the responsibilities of three long functions while preserving existing behavior, persistence guarantees, and playback state semantics.

**Implementation order:**
1. **`PlaylistStorage::loadSongs`** — extract focused private helpers for enumerating `.ego` files, parsing numeric filenames, reading file contents, and parsing song data. Keep `loadSongs()` as the orchestration layer.
2. **`PlaylistModel::insertRows`** — extract construction of the updated song list into a helper that operates on temporary data and reports failure without mutating the model. Keep Qt row notifications and the final model replacement in `insertRows()`.
3. **`SoundCore::playEgo`** — separate playback-request/path resolution from applying the selected playback state, avoiding artificial one-line helpers.

**TDD and regression coverage:**
- For loading: malformed and out-of-range filenames, duplicate numbers, empty/corrupt files, invalid UTF-8, missing required lines, unexpected extra data, files disappearing/changing during reads, and ordering.
- For row insertion: insertion at the beginning/middle/end, multiple rows, available numbers, renumbering, maximum number boundaries, and persistence failure leaving the model unchanged.
- For playback: preserve current playback state when validation or resolution of a new request fails; retain existing successful playback behavior.

**Acceptance criteria:**
- Public APIs, file format, ordering, and user-visible behavior remain unchanged.
- Failed persistence never partially mutates the playlist model or stored data.
- Failed playback requests do not reset or replace the current playback selection.
- Tests are written first for the extracted behavior and all affected documentation is updated.
## 5 Refresh playlist model when directories are created externally

**Problem:** The playlist list/model does not refresh when a playlist directory is created outside EgoApp under the workspace playlist root or inside an existing nested playlist directory. The SD-content model already reacts efficiently to filesystem changes; playlist discovery should provide equivalent behavior.

**Goal:** Keep the playlist model synchronized with externally created playlist directories without requiring an application restart or manual refresh.

**Implementation plan:**
- Trace the existing SdContentModel filesystem-watch strategy and the playlist discovery/ownership flow in PlaylistRepository, PlaylistService, and PlaylistModel; reuse the proven approach where the responsibilities align rather than duplicating unrelated media-model logic.
- Add efficient filesystem monitoring for the playlist root and its nested directories. Ensure newly created directories are themselves watched so subsequent changes at deeper levels are detected.
- Coalesce bursts of filesystem notifications (for example, with a short debounce) and refresh playlist discovery on the model-owning thread.
- Handle watcher limitations and lifecycle correctly: re-arm watches when directories are added or removed, recover from invalidated paths, and avoid duplicate connections or stale watched paths.
- Keep externally created directories read-only from the refresh perspective: discovering them must not rewrite, rename, or otherwise mutate user files.
- Preserve existing playlist selection/current-playlist behavior when the discovered model changes, and avoid unnecessary model resets when the discovered set is unchanged.

**TDD and regression coverage:**
- Creating a playlist directory under the root becomes visible without restarting the application.
- Creating a nested directory under an already watched directory becomes visible; creating another directory inside that new directory is also detected.
- Multiple rapid filesystem notifications result in a coherent refresh without duplicate playlist entries or excessive repeated scans.
- Removing/renaming directories and recreating watched paths restores monitoring correctly.
- Existing playlist selection and model indexes/notifications remain valid across discovery updates.
- Filesystem access failures do not corrupt the current model or alter playlist contents.

**Acceptance criteria:**
- External directory creation is reflected automatically at every supported nesting level.
- Monitoring is event-driven and efficient, following the established SdContentModel approach; no continuous polling loop is introduced.
- Model updates obey Qt Model/View notification contracts and preserve current selection where possible.
- Automated tests cover watcher behavior and lifecycle edge cases; architecture documentation is updated with the final ownership and refresh responsibilities.
