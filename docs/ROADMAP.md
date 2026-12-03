# Roadmap candidates

This file defines the owner-approved work sequence and retains later candidates. It is not a release schedule. Each implementation stage is completed as one coherent work package; automated tests are the primary verification, and the small manual checklist is reserved for visual/subjective or hardware-dependent behavior. The completed stage, test evidence, and only the necessary owner-side checks are recorded in [HANDOFF.md](../HANDOFF.md).

## Active next workstream

**Stages 0 and 1 are complete (2026-12-03).** Stage 1 PR #29 was squash-merged into `dev` at [`8147914`](https://github.com/DIME-TILL-DEATH/EgoApp/commit/81479145151c51f58b9ebeca8e3b2ab17e3f9784). Its cross-platform CI passed and the owner confirmed all manual checks. See `HANDOFF.md` for exact evidence and coverage limitations. **Stage 2 — hierarchical playlist selection and management is in progress** on `feature/stage-2-playlist-manager-dialog`. PR #30 was closed and its implementation discarded after the owner clarified the required UI: a dedicated modal playlist-manager dialog with an expandable folder tree and folder-scoped creation. See `HANDOFF.md` for current status.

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

- Replace the inline playlist ComboBox and adjacent add/remove buttons with a dedicated modal QML dialog that blocks and dims the main window.
- Present playlists in an expandable folder hierarchy; each playlist directory can also contain child playlists.
- Provide create/delete actions in the dialog. Creation accepts only a plain playlist name and uses the selected folder as its parent; no selection means the `PLAYLIST/` root.
- Keep playlist activation separate from selecting a parent folder for creation.
- Preserve playlist identifiers, storage layout, numbered `.ego` format, and user data.
- Define and test empty folders, duplicate names in different folders, deletion of the active playlist, and empty-folder behavior.
- Provide clear confirmation and actionable filesystem error handling.

**Owner manual checklist:**
- Review the modal window, dimmed/inactive main window, expandable tree, and whether folder selection and playlist activation are clear.
- Create a playlist at the root and inside a selected folder; confirm the name field accepts no path separators.
- Delete a nested playlist folder and confirm the warning when the active playlist is inside the removed subtree.

### Stage 3 — Playlist editor keyboard navigation

- Ensure Up/Down navigate songs in the editor when the playlist-selection combo box is visible/focused, without breaking intentional combo-box keyboard operation.
- Define clear focus and shortcut ownership.
- Add UI tests for focus and key-event propagation.

**Owner manual checklist:**
- Confirm the final keyboard interaction feels natural: song navigation with Up/Down and deliberate opening/selection in the combo box.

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

### Stage 5 — Selection-aware playback state machine and Space shortcut

- Model playback target identity and explicit states/events/transitions in the audio/controller layer.
- A newly selected WAV/song becomes the new target and starts; repeated Space presses with unchanged selection toggle that target between playing and paused.
- Keep UI state consistent on selection changes, stop/reset, end-of-track, and playback errors.
- Define focus behavior when text inputs or other controls should consume Space.
- Expose playback state to QML without moving playback ownership into QML.
- Test transition sequences, repeated key presses, target changes, and failure/end events.

**Owner manual checklist:**
- Play a WAV and a playlist song, pause/resume each with Space, then change selection and confirm the new item starts rather than toggling the previous item.
- Confirm Space still types/activates normally when focus is in a text input or another control that owns the key.

### Stage 6 — WAV conversion throughput and real-time audio performance

- Establish reproducible benchmarks separating decode/encode, buffering, filesystem writes, flush, and close.
- Compare representative files, formats, and storage media; investigate chunk sizes, buffering, copies, batching, and pipeline overhead rather than assuming larger buffers solve the issue.
- Profile `AudioMixer::readData()` and investigate callback allocations/locking before changing its synchronization or buffer strategy.
- Measure filesystem work in playlist `data()` before considering cache changes; ensure cache invalidation follows workspace and watcher changes.
- Record before/after metrics and add correctness/regression tests.
- Preserve bounded memory, responsiveness, cancellation, output integrity, and error reporting.

**Owner manual checklist:**
- If the owner has representative target SD media, run the documented benchmark on it and report the device/card and measurements. No subjective performance check is needed if benchmark evidence is sufficient.

### Stage 7 — Audio-device change resilience

- Define behavior for default output-device changes, device disconnection, and no available output.
- Implement safe output recreation/recovery while preserving target identity and a truthful UI state.
- Verify `QAudioSink`/output lifecycle and failure cleanup.
- Add fake-output automated tests and document the boundary between simulated and real-device coverage.

**Owner manual checklist:**
- On a supported desktop, start playback and switch or disconnect the active output device; confirm the documented recovery/no-device behavior. This is the only required owner-side check for this stage.

### Stage 8 — Playlist persistence and architecture follow-up

- Revisit `fileNum`, `PlaylistStorage` static API, and `PlaylistModel` storage state based on current implementation.
- Decompose long persistence/filesystem operations into named, testable steps without weakening transactional guarantees.
- Assess `UiCore` dependency wiring while retaining it as the QML facade/composition root.
- Review localization boundaries and replace fragile translated-string concatenation with complete phrases/placeholders where needed.
- Reassess remaining test seams and component responsibilities; avoid abstraction for its own sake.

**Owner manual checklist:** none expected; rely on persistence/model regression tests. Request owner validation only if a deliberate user-visible behavior change is introduced.

### Stage 9 — Repository-wide code-style alignment

- Define formatter configuration and conventions for C++, headers, QML, and tests.
- Handle generated and third-party/vendor files deliberately.
- Apply formatting in coherent batches without mixing behavioral changes.
- Add CI formatter check to prevent drift.

**Owner manual checklist:** none.

### Later standalone candidates

These remain outside the ordered stages above and should be scheduled only when the corresponding product/platform goal is approved:

- macOS App Store workspace authorization using security-scoped bookmarks, including converter-process access, stale/revoked bookmarks, and Standalone-vs-App-Store policy.
- Firmware-aware naming and capabilities, based on inspection of the latest relevant EgoGIG release tag and `main`, including `src/options.mk`, `FIRMWARE_VER`, `ffconf.h`, and actual device UI behavior.

Before firmware-related implementation or compatibility claims, follow the versioned-source verification procedure in `AGENTS.md`.

## Original feature and review details

The following sections retain the detailed problem statements and review findings behind the approved stages. They are reference material, not a second or competing execution order.

## Near-term feature candidates

The following descriptions provide additional acceptance detail for Stages 2, 3, 5, and 6. Before implementation, inspect the current UI/audio architecture and add focused tests using TDD.

### Hierarchical playlist selection and management

Replace or extend the current playlist-selection dialog with a dialog that presents playlists in their folder hierarchy. Users must be able to navigate/select playlists nested at arbitrary supported folder depth, create playlists in the relevant folder, and delete playlists with clear confirmation and error handling. Preserve existing playlist identifiers, storage layout, and user data. Define behavior for empty folders, duplicate names, deleting a playlist currently in use, and folders that become empty; do not silently delete unrelated playlists or folder contents.

### Selection-aware playback state machine and Space shortcut

Make the Space key consistently control start/pause for the currently selected playback item, while ensuring a newly selected WAV file or song starts the newly selected item rather than toggling the previous item's paused state. The intended behavior is selection-aware:

- Repeated Space presses with an unchanged selection toggle that item's playing/paused state.
- A change to the selected WAV file or song establishes a new playback target and starts it.
- Subsequent Space presses toggle the new target.
- Selection changes, end-of-track, playback errors, and explicit stop/reset actions must leave the playback state and selected target consistent.

Design this as an explicit playback state machine with named states/events/transitions (including target identity), not scattered QML/C++ conditionals. Define how the shortcut behaves when focus is inside text input or another control that consumes Space. Keep playback ownership in the appropriate audio/controller layer and expose state to QML; test transition sequences, repeated key presses, selection changes, and failure/end events.

### Playlist navigation keyboard behavior

When a playlist-selection combo box is present, Up/Down must still navigate between songs in the editor rather than unexpectedly changing the selected playlist. Define and implement clear keyboard focus/shortcut ownership so song navigation remains predictable with the combo box focused or visible, while preserving intentional keyboard operation of the combo box (for example, opening it and explicitly choosing an item). Add UI-level tests for focus and key-event propagation.

### WAV conversion throughput investigation and optimization

Investigate why the built-in WAV conversion path can be slower than copying already-converted files, with particular attention to writes to SD cards. Establish reproducible benchmarks that separate conversion/encoding time, buffering, filesystem write time, and flush/close time. Compare representative file sizes, formats, and storage media. Evaluate larger processing/output buffers and other appropriate approaches (chunk sizes, avoidable copies, write batching, and conversion pipeline overhead), but do not assume buffer growth alone is the solution. Preserve bounded memory use, cancellation/error handling, output integrity, and responsiveness; never report success before data is fully written. Record before/after measurements and add correctness/regression tests alongside any optimization.

### Repository-wide code-style alignment

After the planned functional and performance changes have settled, align formatting and code conventions consistently across the repository, including C++, headers, QML, and tests. First define or adopt explicit formatter configuration and documented conventions, then apply formatting in coherent batches without mixing unrelated behavioral changes. Ensure generated files and third-party/vendor code are handled deliberately. Run the formatter in CI (or add a check mode) so style does not drift again. This is a later quality pass, not a prerequisite for implementing the features above.

## Later candidate details

### macOS App Store workspace authorization

The App Store sandbox build needs an explicit user-selected external workspace and persistent security-scoped bookmark access. A path string alone is not authorization. The converter's file/destination access must be handled in the same design; inherited helper UI must not be assumed to receive the parent's file-panel permissions.

Before implementation, define first-run and missing-bookmark behavior, bookmark lifetime across workspace switches, converter process/file access, and Standalone-vs-App-Store policy. Add TDD coverage for selection, bookmark persistence/resolution, stale/revoked access, failed scope activation, and rollback.

### Firmware-aware naming and capabilities

Investigate filename/folder constraints and feature capabilities against the relevant released EgoGIG firmware tag and current `main`. Do not infer visible UI character support from FatFs configuration alone. Keep folder names distinct from WAV/MIDI basename rules and define conservative behavior for unknown/newer firmware versions.

### Architecture and quality review findings

The following items are an unprioritized backlog, not an execution sequence or an approved implementation commitment. The review findings were compared with the current source and subsystem documentation. Before starting any item, re-check the relevant code and add focused regression tests where behavior is involved.

#### Correctness, data safety, and user-visible behavior

- **SD-tree filter semantics:** `SdContentModel::setFilterString()` passes user input directly to `setFilterRegularExpression()`. Treating ordinary search text as a regular expression is surprising and malformed expressions can produce unexpected results. Decide whether the UI intends literal substring search or an explicitly documented regex mode; add tests for characters such as `(`, `+`, and `.`.
- **WAV import name collisions:** verify and define collision policy when different source extensions map to the same destination WAV name (for example, `a.mp3` and `a.wav`). The current review reports that an existing WAV can be replaced without the collision behavior users receive for MIDI. Preserve existing user data; test the chosen behavior and unsupported-extension feedback.
- **Deletion error classification:** distinguish path-safety rejection from ordinary filesystem failures such as permission denial, busy files, or media removal. The current generic “outside of PLAYLIST” message is misleading when the path is valid but deletion fails.
- **Playback error presentation:** verify whether the `PlayerPanel` instances in both editors can show duplicate dialogs for one `SoundCore.errorOccured` signal, given that each panel owns its own dialog/connection. Consolidate error presentation only after confirming the actual QML visibility/instantiation behavior.
- **MIDI dialog settings binding:** correct the apparent `Settings` alias in `SdContentEditor.qml` that points to `_wavFileDialog.currentFolder`; confirm the intended MIDI dialog folder property and add a focused QML-level check if practical.
- **Audio-device changes:** define expected behavior when the system's default/output device changes while the app is running. The review reports that `QAudioSink` is created once and not recreated on device-change notifications. This matters for stage use; specify recovery, stream continuity, and no-device behavior before implementation.

#### Performance and real-time audio

- **Filesystem work in playlist `data()`:** media-presence roles perform filesystem checks while data is queried. Measure the impact on realistic long playlists and slower/removable SD media before selecting a cache strategy. Any cache must be invalidated on workspace changes and filesystem watcher events, and must not make stale availability state authoritative.
- **Audio callback allocations and locking:** the review reports two `QByteArray` allocations and a mutex in `AudioMixer::readData()`. Treat this as a real-time-path concern, but profile and inspect the callback contract before redesigning it. Prefer bounded/preallocated buffers and a synchronization design that avoids blocking the audio callback.
- **Audio-device runtime verification:** automated tests use a fake output adapter; they do not establish production `QAudioSink` behavior. Keep physical-device and platform-specific checks explicit when this work is eventually addressed.

#### Architecture and maintainability

- **Split `SdContentModel` responsibilities:** the class currently combines the QML filesystem model, selection/filter state, path safety, import orchestration, MIDI copying, WAV decoding/output, and file-operation abstractions. Explore extracting a focused `MediaImportService` for import transactions and conversion orchestration. Keep Qt model/view state and QML-facing notifications in the model; avoid a broad rewrite or moving code merely to reduce the header's line count. The repeated “find/create SONGS and choose destination” flow in `addContent` and `addFolder` should have one shared implementation.
- **Test seams in production declarations:** review `friend` test classes and `...ForTests` setters. Prefer constructor-injected collaborators or narrow interfaces when they represent genuine runtime dependencies and improve production design. Do not remove private test access mechanically if doing so adds abstraction without improving ownership or testability.
- **UiCore dependency wiring:** assess whether the dependency layer, private headers, and similar `UiCore` constructors create meaningful complexity relative to the application's size. Consolidate duplicated composition logic where it reduces divergence, but preserve `UiCore` as the QML facade/composition root and do not expose internal services just to shorten delegations.
- **Playlist persistence/model state:** revisit the separate `fileNum` state and the `PlaylistStorage` static-only API alongside the model's `m_storage` member. The review notes that row moves now preserve the numbering scheme more reliably; this is a design cleanup candidate, not by itself evidence of a current data-corruption bug.
- **Long filesystem/persistence operations:** decompose `PlaylistStorage::saveChanges`, `SdContentModel::deleteObject`, and `SdContentModel::addContent` into named, testable steps. Preserve their current transactional guarantees and partial-failure semantics while refactoring.
- **Shared WAV header generation:** remove duplicated PCM WAV-header construction between `SdContentModel` and `WavUtils` if their format assumptions are in fact identical. Establish one shared implementation and tests for byte layout/format parameters rather than merging superficially similar code.
- **Localization boundaries:** keep source-code literals and internal diagnostics in English; user-visible messages must go through Qt translation facilities. Audit `WorkspaceCoordinator`, `LocalizationService`, and `ExternalToolLauncher` to distinguish user-facing errors from internal/debug text before changing them.
- **Translatable QML strings:** replace fragile concatenation of translated fragments with complete translatable phrases and placeholders where appropriate. A concatenation is not automatically a bug, but translators must be able to reorder words and punctuation; avoid artificial translations of whitespace-only fragments.

#### Configuration and behavior requiring confirmation

- **Application version metadata:** `Qt.application.version` is used by QML, but the review did not find an explicit `setApplicationVersion()` call. Verify the actual value in clean Release builds on Windows and Linux first. If empty, define a single version source and set it before loading QML; add a startup/version test.
- **Automatic language selection:** verify whether the saved `autoselect` preference is resolved against the current system locale whenever language selection is applied, or whether the resolved language is persisted and becomes stale. The existence of an `autoselect` setting alone does not establish the reported bug. Test changing the system-locale resolver between application starts and while running, then define the intended refresh policy.

## Planning and completion rules

- The ordered stages above are approved; later standalone candidates still require explicit scheduling approval.
- Validate review claims against current source before implementation; distinguish confirmed defects from hypotheses and design preferences.
- Inspect current source and relevant firmware tags before making compatibility claims.
- Preserve user data and the existing `.ego` format.
- Use TDD and update the subsystem source of truth in the same coherent change.
- At the end of every stage, record automated checks and limitations in `HANDOFF.md`, then provide the owner only the minimal manual checklist specified for that stage. Mark each manual item as passed, failed, or not applicable; do not claim manual validation on the owner's behalf.
