# Roadmap candidates

This file defines the owner-approved work sequence and retains later candidates. It is not a release schedule. Each implementation stage is completed as one coherent work package; automated tests are the primary verification, and the small manual checklist is reserved for visual/subjective or hardware-dependent behavior. The completed stage, test evidence, and only the necessary owner-side checks are recorded in [HANDOFF.md](../HANDOFF.md).

## Active next workstream

**Stages 0–8 are complete (2026-12-05).**  **Next: Stage 9 — repository-wide code-style alignment.**

## Approved execution plan

The following stages are approved in this exact order. Work through one stage at a time; do not add a separate dependency matrix or reorder stages without a new owner decision. Each stage is a self-contained work package: inspect current code, define acceptance criteria, add failing tests first (TDD), implement, run relevant Debug/Release and CI checks, update the applicable source-of-truth documentation, and prepare a concise manual checklist for the owner.

Manual checks must be minimal. Do not ask the owner to repeat behavior adequately covered by automated tests. Include only:
- visual/design or interaction judgments that are inherently subjective;
- real hardware, removable-media, or OS behavior that cannot be established by the available automated environment.

### Stage 0 — Working baseline

- Verify `dev`, `master`, topic branches, open/closed PRs, and CI status.
- Reconcile `HANDOFF.md` with the actual branch and latest code commit.
- Check whether any planned work is already implemented and update the plan rather than repeating it.

**Owner manual checklist:** none, unless a specific outstanding validation is confirmed to require the owner's machine.

### Stage 1 — Local correctness and configuration fixes

- Verify and, where confirmed, fix SD-tree filter semantics; ordinary search input should not accidentally behave as a regular expression.
- Prevent silent WAV destination replacement on import name collisions.
- Distinguish unsafe-path rejection from ordinary filesystem deletion failures.
- Verify and fix MIDI dialog settings binding.
- Verify whether playback errors create duplicate dialogs; change only if reproduced.
- Verify `Qt.application.version` in clean Windows/Linux Release builds and correct metadata if needed.
- Verify automatic language selection refresh behavior.

**Owner manual checklist:** only confirm any user-visible wording or behavior whose intended UX cannot be inferred from existing conventions. Do not ask for routine import/deletion regression testing already covered by tests.

### Stage 2 — Hierarchical playlist selection and management

- Present playlists in a dedicated modal window that blocks and dims the main application.
- Display playlists in an expandable folder tree.
- Provide separate create and delete controls; the selected tree folder is the creation parent, and no selection means the `PLAYLIST/` root.
- Accept only a single playlist name, never a path; C++ composes the repository-relative identifier.
- Support selecting, creating, and deleting playlists in nested folders.
- Preserve playlist identifiers, storage layout, numbered `.ego` format, and user data.
- Define and test empty folders, duplicate names in different folders, deletion of the active playlist, and empty-folder behavior.
- Provide clear confirmation and actionable filesystem error handling.

**Status:** Complete. The owner accepted the final playlist-manager interface and confirmed the implementation works.

### Stage 3 — Playlist editor keyboard navigation

- Ensure Up/Down navigate songs in the current playlist editor without requiring a prior mouse selection.
- Define clear focus ownership: the song list receives initial focus and regains it when a song is clicked; other focused controls keep their normal arrow-key behavior.
- Define predictable empty-selection and boundary behavior: Down selects the first song, Up selects the last, and navigation does not wrap at either end.
- Add Qt Quick UI tests for initial focus, key-event propagation, empty selection, and boundaries.

**Owner manual checklist:**
- Confirm the final keyboard interaction feels natural when the editor first opens and after clicking a song; verify other controls still consume their own arrow keys when focused.

### Stage 4 — MediaImportService extraction

- Trace and test existing WAV/MIDI import and folder-import behavior before refactoring.
- Extract a focused service for import orchestration and safe file transactions from `SdContentModel`.
- Keep Qt model/view state, selection, indexes, and QML-facing notifications in the model.
- Consolidate the repeated `SONGS` discovery/creation and destination-selection flow.
- Review test-only seams and replace them with injected runtime collaborators only where that improves real ownership/design.
- Consolidate WAV header generation with `WavUtils` only after proving the format assumptions match.
- Preserve source data, existing destinations on failure, cancellation, bounded memory, and batch partial-success semantics.

**Owner manual checklist:**
- If suitable removable media is available, perform one representative import to the target workspace and confirm the resulting files are visible to the device workflow. Do not repeat exhaustive failure cases that are covered by automated tests.

### Stage 5 — Selection-aware playback and unified keyboard navigation

- Model playback target identity and explicit states/events/transitions in the audio/controller layer.
- Selecting a WAV/song changes the selected playback target only; selection by mouse or keyboard must never start or toggle playback. Playback starts/pauses only after an explicit user command (Space in the active navigation context or PlayerPanel controls). A different target starts only when the user explicitly requests playback.
- Introduce one explicit navigation-context state machine with two contexts: playlist and audio-file tree. Keep context transitions and keyboard routing in one place rather than duplicating conditional logic across QML controls.
- Both mouse selection/clicks and the Tab key must request the same context transition. Tab switches between the playlist and audio-file tree contexts; it must not merely follow the default tab order through unrelated controls.
- Route Up/Down to the list belonging to the active context only. In the playlist context, preserve the established behavior: Down from no selection selects the first song, Up selects the last, and navigation stops at the first/last row without wrapping. In the audio context, Up/Down move the current selection through the visible rows of the audio-file tree, respecting its expanded/collapsed hierarchy.
- Keep selection and focus feedback synchronized when the context changes; clicking either list must make its context active. Distinguish the selected row from keyboard focus with a separate focus outline. Define initial context and behavior when a text input or another control owns keyboard input.
- Expose playback/navigation state to QML without moving playback ownership into QML. Test state transitions from both mouse and keyboard inputs, key routing in both contexts, empty selections, boundaries, and focus ownership.
- Update the user-facing Hotkeys dialog to describe Tab context switching and Up/Down navigation in both contexts; keep translations in sync.

**Owner manual checklist:**
- Confirm selecting WAV/song rows by mouse and keyboard does not start playback; explicitly start/pause with Space and PlayerPanel controls.
- Switch navigation context with both mouse and Tab; verify Up/Down operate on the active list and that clicking either list selects the same context as Tab.
- Confirm the focus outline follows the active delegate and Space/navigation keys remain available to text inputs and other controls when those controls own keyboard input.

**Status:** Complete. The owner confirmed the interface behavior and test results. Selection is independent from playback; explicit user commands control playback. The active navigation delegate has a separate focus outline.

### Stage 6 — WAV conversion output throughput to SD card

- Investigate reports that adding audio files to `SONGS` is slow when the application converts the source audio to WAV and writes the converted file to the workspace/SD card. The concern is the output/write stage after conversion, not SD-card read speed during playback.
- Treat inefficient write block sizes or write patterns as a hypothesis, not an established root cause. Measure before changing implementation.
- Use comparative measurements to distinguish decoder/conversion time from output I/O, including the complete operation through flush/commit.
- Inspect the WAV output writer and evaluate block/chunk sizes, buffering, write batching, avoidable copies, and other I/O overhead. Select an approach based on measurements; do not assume that simply increasing the buffer is sufficient.
- Record before/after throughput and latency metrics, and add correctness/regression tests for output integrity, partial writes, cancellation, and failures.
- Preserve bounded memory, responsiveness, source data, safe destination replacement, and truthful completion/error reporting.

**Owner manual checklist:**
- Complete one representative import to removable media and confirm the resulting files are visible to the device workflow. The comparative SD-card measurements for this investigation have already been supplied by the owner.

**Stage 6 findings and implementation status (2026-12-04):**

- The owner-run SD benchmark confirmed that the former per-buffer open/append/close pattern was the bottleneck (17.9 s / 2.4 MiB/s) and that the current one-open production `QSaveFile` path reaches 2.67 s / 16.1 MiB/s on the tested 43 MiB file.
- The 256 MiB synthetic test measured 16.9–17.7 MiB/s for both one-open QFile and QSaveFile. No block-size tuning or asynchronous writer is justified by these results.
- The audit of current `dev` found no remaining per-buffer open/close writer in the main Qt import path. `DecodeStream` writes to a playback spool, not the SD import destination; the separate SoX converter is legacy and showed no speed issue in the measured case.
- A regression test now guards one writer instance and one open per decoded WAV import. Existing tests already cover WAV output integrity, partial writes, cancellation, and commit failure.
- Keep the existing QSaveFile implementation; no production writer rewrite, block-size tuning, or asynchronous writer is justified by the measurements.
- Regression/documentation PR [#37](https://github.com/DIME-TILL-DEATH/EgoApp/pull/37) passed all six CI jobs in run [47367930158](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/47367930158). The owner confirmed the benchmark run and successful tests.
- The benchmark did not force `fsync`; it does not establish power-loss durability. Coverage is limited to one owner-supplied SD card and one real decoder source file, plus a 256 MiB synthetic workload.

### Stage 7 — Audio-device change resilience

- Observe Qt's audio-output device list and react to default-device changes, active-device disconnection, and an empty output list.
- Recreate QAudioSink for the new default output; do not construct or start a sink when no output is available.
- Preserve the active playback target, decoder streams, and mixer position during temporary output loss. Expose the waiting state as paused, then resume automatically when an output returns unless the user explicitly paused playback.
- Keep genuine sink failures and decoder failures terminal and distinct from temporary device unavailability.
- Verify QAudioSink/output ownership and cleanup across repeated changes and shutdown.
- Add fake-output automated tests and document the boundary between simulated and real-device coverage.

**Owner manual checklist:**
- On a supported desktop, start playback and switch or disconnect the active output device; confirm the documented recovery/no-device behavior. This is the only required owner-side check for this stage.

**Status:** Complete. All six CI jobs passed in [run 47428109256](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/47428109256). The owner confirmed real-device validation: switching/disconnecting the active output recovers playback and position, and the application starts correctly with no available audio output.

### Stage 8 — Playlist persistence and architecture follow-up

- Revisit `fileNum`, `PlaylistStorage` static API, and `PlaylistModel` storage state based on current implementation.
- Decompose long persistence/filesystem operations into named, testable steps without weakening transactional guarantees.
- Assess `UiCore` dependency wiring while retaining it as the QML facade/composition root.
- Review localization boundaries and replace fragile translated-string concatenation with complete phrases/placeholders where needed.
- Reassess remaining test seams and component responsibilities; avoid abstraction for its own sake.

**Owner manual checklist:** none expected; rely on persistence/model regression tests. Request owner validation only if a deliberate user-visible behavior change is introduced.

**Status:** Complete. PR [#40](https://github.com/DIME-TILL-DEATH/EgoApp/pull/40) was squash-merged into `dev` at [`832d1d2`](https://github.com/DIME-TILL-DEATH/EgoApp/commit/832d1d230636a2e206b055f8756feb397ec66ccd). All six jobs passed in [CI run 47433717432](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/47433717432), covering Ubuntu Debug/Release, macOS Intel, Windows x64 Debug/Release, and Windows ARM64. The regression suite covers sparse numbered-record editing and complete validation-message formatting. No owner-side manual check was required.

**Localization artifact note:** English/Russian `.ts` sources were updated; checked-in binary `.qm` catalogs were not regenerated in this environment and may need regeneration with Qt `lrelease` for packaged runtime translations.

### Stage 9 — Repository-wide code-style alignment

- Define formatter configuration and conventions for C++, headers, QML, and tests.
- Handle generated and third-party/vendor files deliberately.
- Apply formatting in coherent batches without mixing behavioral changes.
- Add CI formatter check to prevent drift.

**Source formatting applied; CI validation pending:** `repository-code-style-alignment`. The existing `.clang-format` remains authoritative. The formatter covers tracked project C/C++ sources and QML, including tests. Generated outputs, deployment payloads, binary resources, and vendor/third-party trees are excluded from formatting only and remain tracked. CI pins clang-format 18.1.8 and Qt 6.7.3 qmlformat. Completion requires the formatter job and existing CI matrix to pass.

**Owner manual checklist:** none.

### Later standalone candidates

These remain outside the ordered stages above and should be scheduled only when the corresponding product/platform goal is approved:

- macOS App Store workspace authorization using security-scoped bookmarks, including converter-process access, stale/revoked bookmarks, and Standalone-vs-App-Store policy.
- Firmware-aware naming and capabilities, based on inspection of the latest relevant EgoGIG release tag and `main`, including `src/options.mk`, `FIRMWARE_VER`, `ffconf.h`, and actual device UI behavior.

Before firmware-related implementation or compatibility claims, follow the versioned-source verification procedure in `AGENTS.md`.

## Original feature and review details

The following sections retain the detailed problem statements and review findings behind the approved stages. They are reference material, not a second or competing execution order.

## Later candidate details

### macOS App Store workspace authorization

The App Store sandbox build needs an explicit user-selected external workspace and persistent security-scoped bookmark access. A path string alone is not authorization. The converter's file/destination access must be handled in the same design; inherited helper UI must not be assumed to receive the parent's file-panel permissions.

Before implementation, define first-run and missing-bookmark behavior, bookmark lifetime across workspace switches, converter process/file access, and Standalone-vs-App-Store policy. Add TDD coverage for selection, bookmark persistence/resolution, stale/revoked access, failed scope activation, and rollback.

### Firmware-aware naming and capabilities

Investigate filename/folder constraints and feature capabilities against the relevant released EgoGIG firmware tag and current `main`. Do not infer visible UI character support from FatFs configuration alone. Keep folder names distinct from WAV/MIDI basename rules and define conservative behavior for unknown/newer firmware versions.

### Remaining review candidates not covered by the approved stages

The following performance concerns are deliberately kept outside the current execution sequence. Validate them against current code and measure before proposing an implementation; they are not approved work packages.

#### Performance follow-up

- **Filesystem work in playlist `data()`:** media-presence roles perform filesystem checks while data is queried. Measure the impact on realistic long playlists and slower/removable SD media before selecting a cache strategy. Any cache must be invalidated on workspace changes and filesystem watcher events, and must not make stale availability state authoritative.
- **Audio callback allocations and locking:** the review reports two `QByteArray` allocations and a mutex in `AudioMixer::readData()`. Treat this as a real-time-path concern, but profile and inspect the callback contract before redesigning it. Prefer bounded/preallocated buffers and a synchronization design that avoids blocking the audio callback.

## Planning and completion rules

- The ordered stages above are approved; later standalone candidates still require explicit scheduling approval.
- Validate review claims against current source before implementation; distinguish confirmed defects from hypotheses and design preferences.
- Inspect current source and relevant firmware tags before making compatibility claims.
- Preserve user data and the existing `.ego` format.
- Use TDD and update the subsystem source of truth in the same coherent change.
- At the end of every stage, record automated checks and limitations in `HANDOFF.md`, then provide the owner only the minimal manual checklist specified for that stage. Mark each manual item as passed, failed, or not applicable; do not claim manual validation on the owner's behalf.
