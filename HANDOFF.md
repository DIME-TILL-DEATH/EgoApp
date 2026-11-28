# EgoApp — Engineering Handoff

> **Purpose:** persistent checkpoint for continuing the engineering plan across work sessions.
> This file records the current state, evidence, dependencies, and the next recommended action. It is not a substitute for source code, tests, or detailed design documents.

**Last verified:** 2026-11-28  
**Tracking baseline:** `dev` at `c2302597c6cb457244eda0856ecd523ad57f2788` (T2 PR #8 squash-merged; documentation refresh follows)  
**Current plan:** T3 SdContentModel audit → T4 UiCore decomposition with focused tests → T5 cross-component integration tests. T1, T2, and T6 are complete and retained below as historical evidence, not active work.

## How to use this file

1. Read this file before starting work on the active workstreams and consult the completed sections only for historical evidence.
2. Verify the current branch and repository state; this file is a checkpoint, not proof that the repository has not changed since the date above.
3. Work on one logical subtask at a time. For a new feature or behavior change, follow TDD: add or adjust a failing test first, implement the smallest change, then run the relevant suite and broader regression tests.
4. Update this file in the same logical change as implementation or test changes:
   - update the status and evidence;
   - check off only items that are actually complete;
   - record newly discovered risks, decisions, and deferred work;
   - refresh **Next action** so another session can continue without reconstructing the history.
5. Do not mark a task complete because code exists. Completion requires its acceptance criteria and verification evidence.
6. Keep detailed component contracts in `docs/ARCHITECTURE.md`, project-specific implementation context in `docs/AI_CONTEXT.md`, and platform claims in `docs/PLATFORM_SUPPORT.md`. This file coordinates work; it should not duplicate those documents.

### Status vocabulary

- **NOT STARTED** — no focused work has begun.
- **IN PROGRESS** — active work is underway; acceptance criteria remain.
- **PARTIAL** — useful implementation exists, but an explicit gap or dependency remains.
- **BLOCKED** — cannot proceed until a named dependency or decision is resolved.
- **DONE** — acceptance criteria are met and evidence is recorded.

Use these labels consistently. A checked box means the specific subtask is complete, not merely investigated.

## Current status at a glance

| ID | Workstream | Status | Current outcome |
|---|---|---|---|
| T3 | Audit SdContentModel | **NOT STARTED** | Confirm import/file-operation failure semantics and extraction boundaries |
| T4 | Decompose UiCore | **IN PROGRESS** | Audit complete; six ordered substeps T4.0–T4.6 now define contract, test harness, workspace, localization, launcher, and facade closure |
| T5 | Complete integration tests | **PARTIAL** | Existing C++ SoundCore integration coverage; remaining QML, workspace/import, and end-to-end flows |

**Completed and removed from the active plan:** T1 architecture baseline, T2 audio-core test protection (PR #8), and T6 CI/build validation (PR #7). Their acceptance evidence is retained in the historical sections below.

---


## Repository history and branch policy

**Policy adopted:** 2026-11-27. Preserve the existing history of the two long-lived branches; do not rewrite either branch. The current branch heads were recorded before this documentation update:

| Branch | Verified head before this change | Role |
|---|---|---|
| `dev` | `c2302597c6cb457244eda0856ecd523ad57f2788` | Active integration/development branch (T2 PR #8 merged) |
| `master` | `56f1c5cdc315d9848c7f778c3d822d729d230c60` | Release branch; preserve independently |

These SHAs are historical control points, not branch names or instructions to reset either branch. Updating this handoff creates a normal new commit on `dev`; it does not amend, rebase, or force-update either existing history.

### Branch workflow

- Keep `dev` and `master` as the only long-lived branches.
- Create feature branches from the current `dev` only when work needs isolation or a reviewable unit.
- Keep feature branches temporary. Open a pull request targeting `dev`; after review and validation, use **Squash and merge**.
- Delete a feature branch after its squash-merged changes are verified on `dev`. Do not retain completed work branches as parallel development histories.
- Do not use merge commits or rebase/force-push to rewrite the history of `dev` or `master`.
- Do not delete a branch solely because it is old or absent from the current workflow. First verify its unique commits and confirm that all intended content is present on `dev` or deliberately archived.
- Keep `master` separate from `dev` unless a release operation explicitly calls for a reviewed integration.

### Current branch refs

After T2 PR #8 integration, the verified long-lived heads before this HANDOFF refresh are `dev=c2302597c6cb457244eda0856ecd523ad57f2788` and `master=56f1c5cdc315d9848c7f778c3d822d729d230c60`. PR #5 (documentation) and PR #7 (T6 implementation) are squash-merged into `dev`; validation-only PR #6 targeting `master` is closed without merging. Temporary branches `docs/t1-documentation` and `ci/t6-release-build` may still exist: the available GitHub connection does not expose a branch-delete operation, so cleanup remains a manual GitHub action. Do not retain them as long-lived development branches.

Keep only `dev` and `master` as long-lived branches. Do not introduce a permanent `pre-release` branch: Release validation is scoped to PRs whose base is `master` and pushes to `master`.

## T1 — Record and reconcile the current architecture

**Status:** DONE  
**Verified baseline:** `dev` at `c2302597c6cb457244eda0856ecd523ad57f2788` (after T2 PR #8 squash merge).

### Completed

- [x] Reconciled platform claims: Ubuntu 22.04 is the only claimed Linux baseline; macOS 11 / Qt 6.7 and Windows 10 1809 / Qt 6.11–6.12 remain target requirements with validation caveats.
- [x] Corrected the README Linux row; removed unsupported Ubuntu 24.04 and Debian 12 claims.
- [x] Verified the architecture flow against current source and CMake: QML → UiCore/SoundCore; UiCore → PlaylistService/SdContentModel; playlist storage/repository/model; SD model and Qt decoder; SoundCore/audio playback pipeline.
- [x] Documented UiCore and SdContentModel responsibilities and their current boundaries without claiming that their audits/refactors are complete.
- [x] Reconciled the documented automated test inventory with the existing three Qt Test targets and the Debug-only CI matrix. Hardware, QML automation, minimum-OS runtime, and release packaging remain separate validation areas.
- [x] Updated AGENTS.md and the agent-specific instruction files to require documentation and HANDOFF updates in the same coherent change.
- [x] Updated branch references and status information to the current repository state.

### Evidence and limitations

- Repository documentation inventory: README.md, AGENTS.md, CLAUDE.md, GEMINI.md, QWEN.md, HANDOFF.md, and the three files under docs/.
- Current branch refs at verification: `dev=c2302597c6cb457244eda0856ecd523ad57f2788`, `master=56f1c5cdc315d9848c7f778c3d822d729d230c60`. Temporary branches are not long-lived; the GitHub connection used for this work does not expose a branch-delete operation.
- CI currently builds/runs the three test targets in Debug on Ubuntu 22.04 / Qt 6.12.1, macOS 15 Intel / Qt 6.7.3, and Windows Server 2022 / Qt 6.12.1. It does not build the full application in Release.
- Documentation-only change; no source or runtime tests are required for this workstream. Documentation content and GitHub refs are rechecked after commit.

---
## T2 — Complete the audio-core test protection

**Status:** DONE  
**Relevant code/tests:** `MainApplication/audio/`, `MainApplication/tests/audio_tests.cpp`, `MainApplication/tests/soundcore_tests.cpp`

### Already implemented

- [x] AudioMixer tests cover synchronized reads, short/finished streams, channel/volume/mute routing, clipping, frame alignment, position accounting, and transactional seek/read rollback.
- [x] DecodeStream tests cover generated PCM fixtures, spool limits and cleanup, seek-ahead, cursor accounting, stop/restart session isolation, and decoder terminal errors.
- [x] SoundPlayer tests use an injected fake AudioOutput; no physical audio device is required. Existing cases cover invalid modes, Track 2-only playback, delayed data arrival, pause/resume, stop/restart, output/decode errors, short-track drain, and output-buffer drain.
- [x] SoundCore tests cover model/index validation, source switching, QML-facing state/progress, invalid requests preserving active playback, and metadata cleanup after error/completion.

### Remaining work

- [x] Merge the playlist test-fixture correction from PR #4 into `dev` (squash merge `ff6f4321b6d9d26dc8efa1b736bec8b416c06c0c`).
- [x] Re-run all three Qt Test targets on updated `dev`; run `45973266798` passed on commit `f3241bc04eb545154e902cd3f9dbb21aee7b588d`.
- [x] Review remaining SoundPlayer transition/error cases against the state machine; add tests only for uncovered behavior rather than duplicating existing cases. PR #8 adds failed second-track startup rollback and a successful subsequent playback check.
- [x] Add SoundCore integration coverage that verifies audio-output failure clears playback state, source metadata, duration, and position.
- [x] Complete a three-platform CI run for the exact PR #8 head SHA before marking T2 DONE (run 46163762839).
- [x] Keep production QAudioSink adapter/hardware behavior explicitly classified as platform integration testing, not as covered by the fake output tests.

### Acceptance criteria

- [x] All three Qt Test targets pass on `dev`.
- [x] SoundPlayer state transitions and terminal paths have deterministic hardware-independent coverage, including failed second-track startup rollback and successful subsequent playback.
- [x] SoundCore-facing playback metadata/state is verified for normal completion, stop, source switch, decoder errors, and audio-output errors.
- [x] Any untested hardware/QML behavior is documented as a manual or separate integration check.

### Current evidence and dependency

Final T2 audit (2026-11-28): reviewed `SoundPlayer` fake-output tests and `SoundCore` integration coverage against the implementation state machine. PR #8 added `soundPlayerRollsBackWhenSecondTrackCannotBeOpened()` and `outputErrorClearsSoundCorePlaybackMetadata()`; the production code was unchanged. PR #8 was squash-merged into `dev` as `c2302597c6cb457244eda0856ecd523ad57f2788`. CI run [46163762839](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/46163762839) passed all three Qt Test targets on Ubuntu 22.04 / Qt 6.12.1, macOS 15 Intel / Qt 6.7.3, and Windows Server 2022 / Qt 6.12.1 for the exact PR head SHA `18863e8d46e47be51cd85af420e9f939ebff3501`. A second PR-triggered run for the same SHA had Ubuntu and Windows green while macOS was still in progress at the time of merge; the complete successful run above is the acceptance evidence. The post-merge `dev` CI run [46164386452](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/46164386452) was still in progress when this handoff was prepared. QAudioSink hardware and QML automation remain separate integration checks.

The three test targets passed on PR #4 head `36b0c1462d7ef6e4ea3a6bb3f159a5a11eae4c31` (2026-11-27), on Ubuntu 22.04 / Qt 6.12.1, macOS 15 Intel / Qt 6.7.3, and Windows Server 2022 / Qt 6.12.1. The successful Pull Request workflow run is [45971998479](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/45971998479). PR #4 was squash-merged into `dev` as `ff6f4321b6d9d26dc8efa1b736bec8b416c06c0c`.

The post-merge Push workflow run [45973266798](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/45973266798) completed successfully on `dev` commit `f3241bc04eb545154e902cd3f9dbb21aee7b588d`: all three targets passed on Ubuntu 22.04 / Qt 6.12.1, Windows Server 2022 / Qt 6.12.1, and macOS 15 Intel / Qt 6.7.3. An earlier post-merge run was superseded by the HANDOFF-only documentation update; this successful run includes that update. The fixture correction fixes a pre-existing assumption in `repositoryCreatesDiscoversAndRemovesNestedPlaylists()`: the shared test setup creates a default `PLAYLIST/Test` directory, while the repository test expected only the three directories it created.

The CI cleanup also updates `actions/checkout` and `actions/upload-artifact` to Node.js 24-compatible v7 releases, replaces the machine-specific absolute SoX symlink with a sibling-relative link, removes a noisy warning for unsupported PlaylistModel roles (and adds a regression test), replaces a deprecated QDateTime constructor, and installs the Linux VA-API / PipeWire runtime libraries used by Qt Multimedia tests.

One non-blocking CMake warning remains on Qt 6.12.1: Qt's optional `Qt6QmlAssetDownloaderPrivate` plugin dependency lookup cannot find the separate `Qt6TaskTree` module. The application does not use TaskTree; the module is a Qt technology preview. Expected FFmpeg warnings from tests that intentionally open invalid media are retained because they verify decoder-error paths.

---

## T3 — Audit SdContentModel

**Status:** NOT STARTED  
**Relevant code:** `MainApplication/sdcontentmodel.cpp/.h`, related proxy/model classes, WAV import/conversion code, and their callers.  
**Dependency:** T3 establishes which media/import responsibilities remain in SdContentModel before UiCore or integration work relies on those boundaries.

### Preliminary observations (source inspection only; not yet confirmed by focused tests)

- The current import path opens/creates the destination WAV before asynchronous decoding has succeeded; opening an existing destination with `WriteOnly` may truncate it. Confirm the exact behavior and add a regression test before changing it.
- `slBufferReady()` writes decoded blocks without checking the returned byte count; final header/copy operations and MIDI copy results also need failure-path review.
- Decoder errors are currently forwarded as a signal; verify cleanup and terminal queue/state behavior.

These are audit leads, not completed findings or evidence that a specific user-data-loss scenario has been reproduced.

### Work items

- [ ] Map every responsibility and public entry point: directory enumeration, filtering, selection, file operations, import, WAV conversion, and model notifications.
- [ ] Trace each operation from QML/UiCore to filesystem/converter and back. Identify duplicated policy and hidden cross-layer dependencies.
- [ ] Audit filesystem failure handling: unreadable/missing workspace, SD removal, partial reads/writes, rename/remove failures, low disk space, cancellation, and stale indexes.
- [ ] Audit WAV import/conversion and destination assignment. Preserve source files and previous assignments on failure; define batch partial-success behavior.
- [ ] Identify cohesive extraction boundaries only after the responsibility and data-flow map is complete. Avoid a broad refactor before the audit has evidence.
- [ ] Add/adjust tests before changing behavior. Prefer injectable filesystem/conversion seams where they materially improve deterministic tests.

### Acceptance criteria

- [ ] A responsibility map identifies what stays in SdContentModel and what belongs elsewhere.
- [ ] Each significant file/import operation has documented success, failure, cancellation, and partial-success semantics.
- [ ] Risks and extraction candidates are prioritized and justified.
- [ ] Tests cover critical error paths and preserve user data.
- [ ] Any proposed refactor has a staged migration plan and does not change unrelated behavior.

---

## T4 — Audit UiCore

**Status:** IN PROGRESS  
**Relevant code:** `MainApplication/uicore.cpp/.h`, QML callers, settings/localization code, process-launching code, PlaylistService, SdContentModel, SoundCore.  
**Dependency:** Begin implementation after T3 has established the SdContentModel boundary. T4 owns focused unit/component tests for each extracted responsibility; T5 owns tests that verify the components together.

### Initial audit completed (source/QML inspection, 2026-11-28)

- [x] Inventory QML-facing properties, invokable methods, signals, constructor, and initialization entry point. The full contract and caller map are recorded in `docs/ARCHITECTURE.md`.
- [x] Trace the current QML flow: Main.qml initializes UiCore and selects a workspace; MainMenu invokes language/manual/converter actions; PlaylistEditor uses playlist selection/lifecycle/check APIs; SdContentEditor and Main.qml use SdContentModel directly for browser/import/progress operations; CheckResultWindow consumes playlist result/load-issue signals.
- [x] Confirm existing lower-level boundaries: PlaylistService owns playlist lifecycle/validation and workspace path; SdContentModel owns media browsing/import; SoundCore owns playback.
- [x] Identify the three main extraction candidates: workspace coordination/settings, localization/translator lifecycle, and platform-specific document/process launching.

### Findings to address before extraction

1. Workspace startup marks `m_initialized` before setup completes and ignores default-directory `mkpath()` failure. The public initialization API has no success/error result.
2. Workspace switching updates SdContentModel, settings, and PlaylistService in sequence without a result/rollback contract. Define how the previous workspace remains active if a collaborator or settings operation fails.
3. Language switching removes the current translator before confirming the new catalog loads; the requested language is persisted before success. The autoselect/default translator path bypasses the common QML retranslation call.
4. Detached process launch results and Android/iOS manual-file copy results are ignored. The Linux legacy converter branch constructs a process but does not start it.
5. No UiCore-specific test target exists. Current test targets cover playlist, audio, and SoundCore, but not UiCore startup, workspace switching, localization, or external launch.

These are source-level findings, not claims that a data-loss incident or every platform-specific failure has been reproduced. Preserve the existing QML API names/signatures while extracting.

### Detailed decomposition work breakdown (T4)

**Entry condition:** T3 has completed its SdContentModel responsibility and import/filesystem audit, and the resulting workspace/media contracts are documented. T4 may prepare test infrastructure earlier, but must not finalize workspace coordination semantics against an unaudited collaborator contract.

#### T4.0 — Freeze and protect the existing UiCore facade contract
- [ ] Create a public API inventory from `uicore.h`: properties, invokables, signals, defaults, and initialization behavior.
- [ ] Map every public member to its QML caller and record observable ordering/notification behavior.
- [ ] Add baseline tests for current stable behavior before moving implementation: initialization entry point, playlist selection/index notifications, and exposed collaborator/model references where practical.
- [ ] Decide which existing quirks are compatibility requirements and which are intentional bug fixes; do not silently change QML-visible behavior during extraction.

**Deliverable:** reviewed UiCore API/caller matrix and a regression baseline.  
**Exit:** existing QML contract is captured by tests or explicitly documented manual coverage.

#### T4.1 — Establish the UiCore test target and dependency seams
- [ ] Add `uicore_tests` to CMake/CTest and the existing three-platform Debug CI matrix.
- [ ] Make UiCore constructible in tests without real application-global settings, user directories, desktop applications, or a physical workspace.
- [ ] Introduce the smallest useful seams for settings access, workspace/filesystem operations, translator/catalog loading, and process launching. Prefer narrow interfaces or injected callables over a generic service framework.
- [ ] Ensure test fixtures use temporary directories and isolated settings namespaces; verify cleanup on success and failure.

**Deliverable:** deterministic test harness that can instantiate UiCore and substitute side effects.  
**Exit:** `uicore_tests` runs in clean checkout and CI without touching user data or launching external applications.

#### T4.2 — Specify workspace initialization and switching semantics
- [ ] Document startup states and transitions: not initialized, initializing, ready, and failed/retryable.
- [ ] Define validation rules for a selected workspace and behavior for missing, unreadable, non-directory, or uncreatable roots.
- [ ] Define switching as an explicit operation with a result: determine preparation, collaborator application, settings persistence, commit, and rollback order.
- [ ] Decide and test the invariant for failure: no mixed workspace state; the previous active workspace and persisted preference remain authoritative unless the switch fully succeeds.
- [ ] Resolve ownership: UiCore must not become a second source of truth for the workspace path. Coordinate the existing PlaylistService and SdContentModel owners through explicit APIs.
- [ ] Add failing tests for idempotent initialization, failed default-directory creation, invalid selection, collaborator rejection/failure, settings write/sync failure, and retry after failure.

**Deliverable:** written workspace state/transaction contract and failing regression tests.  
**Exit:** tests specify all observable success/failure outcomes before extraction starts.

#### T4.3 — Extract WorkspaceCoordinator
- [ ] Move workspace startup policy, default-workspace selection/creation, validation, switching orchestration, and persistence coordination out of UiCore.
- [ ] Keep low-level media browsing/import operations inside SdContentModel and playlist lifecycle inside PlaylistService.
- [ ] Implement the T4.2 contract with rollback or staged-apply behavior; do not publish workspaceChanged until all required participants have committed.
- [ ] Keep UiCore as a thin adapter: call coordinator, expose result/error through the established QML contract, and relay successful state changes.
- [ ] Run `uicore_tests`, playlist tests, SoundCore tests, and the full Debug CI matrix.

**Deliverable:** independently testable workspace coordinator with UiCore facade delegation.  
**Exit:** no partial workspace state on tested failures; QML-visible success notifications occur only after a successful switch.

#### T4.4 — Extract LocalizationService
- [ ] Add tests for loading a valid catalog, unsupported/invalid language, missing/corrupt catalog, `autoselect`, persistence failure, and repeated selection of the active language.
- [ ] Add a regression test proving a failed language change leaves the currently installed translator and active language unchanged.
- [ ] Define the order: prepare/load new translator → install new translator → persist preference → notify/retranslate; explicitly decide rollback if persistence fails.
- [ ] Move catalog discovery, translator lifetime/install/remove, language resolution, and preference persistence into the service.
- [ ] Keep UiCore's existing QML property, invokable, and signal names; centralize retranslation/notification so every successful path behaves consistently.
- [ ] Verify language-code consistency across manual selection and `autoselect`.

**Deliverable:** independently tested localization service and unchanged QML facade.  
**Exit:** failed changes preserve the prior working language; successful changes notify/retranslate exactly once.

#### T4.5 — Extract ExternalToolLauncher
- [ ] Inventory supported actions and per-platform behavior: opening the manual/document and launching the WAV converter.
- [ ] Define an injectable process adapter and file/resource-copy adapter; tests must inspect executable, arguments, working directory, target path, and reported result without starting real programs.
- [ ] Add tests for resource missing, destination/copy failure, unsupported platform/action, process-start failure, and successful launch request.
- [ ] Move platform selection, resource staging, URL/path construction, and process invocation out of UiCore.
- [ ] Fix the Linux WAV-converter branch so the configured process is actually started; add a regression test.
- [ ] Surface failures through a stable UiCore/QML error path. Do not silently ignore `QProcess::startDetached` or file-copy results.

**Deliverable:** platform adapter/service with deterministic tests and observable outcomes.  
**Exit:** every supported launch/copy path has checked results and tests; no desktop process is launched by CI.

#### T4.6 — Reduce UiCore to the facade and close the workstream
- [ ] Remove implementation details that now belong to the extracted services; retain QML-facing properties, methods, signals, collaborator wiring, and high-level orchestration.
- [ ] Review each remaining UiCore method against the facade rule: it should expose state, delegate a use case, or coordinate collaborators—not implement filesystem, translator, or platform-process policy.
- [ ] Add/complete facade regression tests for signal ordering, unchanged property/method names, playlist selection notifications, and error propagation.
- [ ] Run all four test targets on all three CI platforms and build the full application where the existing workflow permits.
- [ ] Update `docs/ARCHITECTURE.md`, `docs/AI_CONTEXT.md`, and this HANDOFF with final class responsibilities, dependency direction, test evidence, and deferred platform limitations.

**Deliverable:** thin UiCore facade, extracted services, documented dependency graph, and passing regression suite.  
**Exit:** T4 acceptance criteria are met; no QML API breakage; all extracted side effects have deterministic tests.

**Implementation policy:** complete these substeps in order. Each substep may be grouped into a small number of logical commits/PRs; do not create a commit for every checkbox. Apply TDD within each behavior change: failing test → minimal implementation → focused suite → regression suite.

**Boundary with T5:** T4 owns service unit tests, UiCore facade tests, and tests of each service's direct contract with its collaborators. T5 owns only assembled application flows: actual QML engine ↔ UiCore bindings, real WorkspaceCoordinator ↔ SdContentModel ↔ PlaylistService ↔ temporary filesystem, import-to-assignment-to-playback, and PlaylistModel ↔ SoundCore ↔ SoundPlayer. T5 must not re-test translator internals, process argument construction, or isolated workspace policy.
### Acceptance criteria

- [ ] Every public UiCore API has a documented purpose and caller.
- [ ] UiCore has a clear facade boundary and does not own lower-level workspace, localization, or process-launch implementation unnecessarily.
- [ ] Workspace/settings/localization/process responsibilities and their ownership are explicit and failure semantics are tested.
- [ ] Important startup, failure, and external-process scenarios have automated tests or a documented reason they remain manual.
- [ ] No QML-facing contract changes without corresponding QML/C++ regression coverage.

---
## T5 — Add integration tests

**Status:** PARTIAL  
**Relevant code/tests:** `MainApplication/tests/`, QML module and application registration in CMake.

### Existing coverage

- [x] C++ SoundCore integration tests exercise SoundCore with PlaylistModel and SdContentModel/proxy indexes and a fake audio output.
- [x] Playlist tests cover storage/repository/service/model behavior in the Qt Test target.

### Work items

- [ ] **QML engine ↔ UiCore:** load the real QML module in a Qt integration test; verify root initialization, context/type registration, property bindings, signal delivery, and model exposure. This complements (and does not replace) T4's focused UiCore/service tests.
- [ ] **Workspace ↔ filesystem ↔ SdContentModel ↔ PlaylistService:** exercise selecting/initializing a workspace with the real collaborators and temporary filesystem fixtures; cover missing/unreadable roots, collaborator consistency, and media-root removal/recovery. T4 tests coordinator policy in isolation; T5 validates the assembled path.
- [ ] **WAV import ↔ track assignment ↔ playlist/playback:** cover a representative successful import-to-assignment flow plus conversion failure/cancellation, source and destination preservation, and subsequent model/playback visibility. Coordinate with T3 so tests assert the audited import contract rather than duplicating SdContentModel unit tests.
- [ ] **Playlist ↔ SoundCore ↔ SoundPlayer:** exercise a representative end-to-end playback flow, source switching, stop, natural completion, and decoder/output error propagation using fake output and deterministic media fixtures.
- [ ] Define a practical test pyramid: fast unit/component tests (including T4's uicore_tests) on every CI matrix run; a focused, bounded integration subset in CI; slower QML/platform/hardware checks in a separately documented validation layer.
- [ ] Keep test fixtures isolated and deterministic; never rely on a pre-existing developer workspace, user settings, desktop applications, physical SD card, or physical audio device.

### Acceptance criteria

- [ ] Each listed cross-component flow has at least one meaningful automated integration test, or a specific limitation and manual procedure is recorded.
- [ ] Tests run in a clean checkout and do not depend on host-specific paths, existing user files, or physical audio hardware.
- [ ] Integration tests validate interactions between assembled components; they do not duplicate T4 service/unit tests or T3 SdContentModel unit tests.
- [ ] Failures identify the layer and scenario clearly.
- [ ] Integration tests are included in the documented CI test inventory.

---

## T6 — Establish CI and build validation

**Status:** DONE  
**Relevant workflow:** `.github/workflows/ci.yml` (Debug CI from PR #4 and Release build gate from PR #7, both squash-merged into `dev`).

### Work items

- [x] Define a cross-platform Qt test matrix and pin explicit Qt patch versions.
- [x] Build `playlist_tests`, `audio_tests`, and `soundcore_tests`; run them through CTest.
- [x] Preserve configure/build/test logs as workflow artifacts.
- [x] Run on Push and Pull Request.
- [x] Fix the first CI-discovered Linux runtime dependency, Windows resource-file configuration, and playlist test-fixture issue on the CI branch.
- [x] Verify green CI on Ubuntu 22.04, macOS 15 Intel, and Windows Server 2022.
- [x] Review and squash-merge PR #4 into `dev`.
- [x] Confirm post-merge Push workflow run `45973266798` is green on `dev`.
- [x] Add a build-only Release configuration for the full Windows and Linux application, gated to pull requests targeting `master` and pushes to `master`.
- [x] Add the top-level `EGOGIG_ENABLE_RELEASE_PACKAGING` switch (default `ON`) and gate deployment/packaging post-build hooks in MainApplication, WavConverterShell, and WavConverterLib.
- [x] Keep macOS Release signing and package generation local-only; CI does not receive signing credentials.
- [x] Upload Release configure/build logs as 14-day artifacts. Do not publish installers or bundles in the initial validation stage.
- [x] Keep minimum-OS runtime, physical audio/SD-card, Windows 10 1809, and local macOS signing/package checks separate.

### Acceptance criteria

- [x] CI is active on `dev` for Push and Pull Request.
- [x] All three current test targets build and pass on Ubuntu 22.04, macOS 15 Intel, and Windows Server 2022.
- [x] Debug tests remain on the three-platform matrix; full-app Release builds are configured for Windows/Linux only on PRs targeting `master` and pushes to `master`.
- [x] Both Release matrix legs pass on the PR-to-`master` acceptance run `45987374794`.
- [x] Release CI builds the application without invoking Inno Setup, cqtdeployer/dpkg, macdeployqt, codesign, or productbuild (packaging disabled with `EGOGIG_ENABLE_RELEASE_PACKAGING=OFF`).
- [x] macOS Release signing/package validation remains a documented local owner step.
- [x] Logs are retained as 14-day artifacts and are retrievable after a failure.
- [x] CI claims distinguish hosted-runner build validation from actual runtime validation on minimum OS versions.

### Platform caveat

The requested Windows 10 hosted runner is not available in the selected GitHub-hosted matrix. Windows Server 2022 validates the Windows/MSVC build and tests, but does not prove runtime compatibility with Windows 10 1809. A Windows 10 self-hosted runner or clean VM is still needed for that claim.

### T6 implementation and validation evidence

- Added `release-build` to `.github/workflows/ci.yml`; it is gated to PRs with base `master` and pushes to `master`, with Ubuntu 22.04 and Windows Server 2022 / Qt 6.12.1 matrix legs.
- The job configures the full project with `BUILD_TESTING=OFF`, `CMAKE_BUILD_TYPE=Release`, and `EGOGIG_ENABLE_RELEASE_PACKAGING=OFF`, then builds all default targets. Configure/build logs are uploaded for 14 days.
- Added the packaging switch in the root CMake project and guarded app, converter-shell, and converter-library deployment/signing/installer hooks.
- First PR-to-`master` run `45987008675` exposed a missing `WavConverterShell/resources.rc` source on Windows. Added tracked `WavConverterShell/resources.rc.in` and configure-time generation into the build tree using the existing converter `.ico` asset.
- Acceptance run [45987374794](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/45987374794) completed successfully: Ubuntu 22.04 and Windows Server 2022 Release builds passed; Debug tests passed on Ubuntu, macOS 15 Intel, and Windows Server 2022. On Ubuntu and macOS, Qt Test totals were 17 Playlist + 35 Audio + 14 SoundCore tests (66 per platform), with zero failures/skips. Windows CTest reported `100% tests passed, 0 tests failed out of 3`.
- PR #7 was squash-merged into `dev` as `9e8bd3b00853cf41321a5c2ddc7489d8c426412c`. Validation-only PR #6 was closed without merging into `master`. `master` remains unchanged at `56f1c5cdc315d9848c7f778c3d822d729d230c60`.
- Updated `docs/PLATFORM_SUPPORT.md` and `docs/AI_CONTEXT.md` with the successful validation evidence. T6 acceptance criteria are complete; minimum-OS runtime checks, installer/package validation, and local macOS signing remain separate manual release checks.

---

## Cross-cutting engineering rules

- Documentation is part of every implementation: update all affected docs, agent rules, and this handoff in the same coherent change. Never leave known documentation drift for a later task.
- Documentation-only changes go directly into the current active work branch; do not create a dedicated branch or PR just for docs. Keep documentation updates alongside related code/configuration work in the same logical change and PR. A docs-only PR is created only when the user explicitly asks for one.

- Preserve user data above convenience or speed. Never destroy source data or the previous destination on a failed operation.
- Keep the existing numbered `.ego` file format and workspace-rooted media-path semantics backward compatible.
- Keep Qt Model/View contracts correct; do not retain transient proxy indexes across model changes.
- Make async ownership, cancellation, terminal errors, and cleanup explicit.
- Keep QML focused on presentation and lightweight coordination.
- Do not extract classes solely to reduce file size. Establish responsibility boundaries from an audit and tests.
- New behavior follows TDD: failing test → minimal implementation → focused suite → regression suite.
- Run Debug and Release checks when changes can affect resource lifetime, build configuration, or packaging.
- Update `docs/ARCHITECTURE.md`, `docs/AI_CONTEXT.md`, and `docs/PLATFORM_SUPPORT.md` when their respective facts change.
- Prefer one commit per coherent group of changes, not one commit per mechanical step.

## Next action

1. Start T3 — SdContentModel audit. Confirm the import destination-preservation, partial-write, decoder terminal-cleanup, cancellation, and stale-index leads with focused tests before changing behavior.
2. After T3, execute T4 in order: T4.0 facade contract baseline; T4.1 test harness; T4.2 workspace transaction contract; T4.3 WorkspaceCoordinator; T4.4 LocalizationService; T4.5 ExternalToolLauncher; T4.6 facade cleanup and acceptance. Each behavior change follows TDD.
3. Complete T5 after T3/T4 boundaries stabilize: test QML engine ↔ UiCore, assembled workspace ↔ SdContentModel ↔ PlaylistService ↔ filesystem, import-to-assignment, and playlist ↔ SoundCore ↔ SoundPlayer. Do not duplicate T3/T4 unit tests.
4. Keep physical audio/SD-card, minimum-OS runtime, signing, and packaging checks in the separate manual acceptance list.
