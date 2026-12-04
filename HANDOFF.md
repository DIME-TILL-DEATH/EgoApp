# Engineering handoff

> Краткий checkpoint текущей работы. Долговременные правила — в `AGENTS.md`, архитектурные контракты — в `docs/`.

**Updated:** 2026-12-05  
**Integration branch:** `dev`  
**Working branch:** `repository-code-style-alignment`  
**Latest integration:** [`832d1d2`](https://github.com/DIME-TILL-DEATH/EgoApp/commit/832d1d230636a2e206b055f8756feb397ec66ccd)  
**Active work:** Stage 9 — repository-wide code-style alignment (CI validation pending)

## Completed stages

- **Stage 0 — Working baseline:** complete; `dev` and `master` reviewed and the execution plan reconciled.
- **Stage 1 — Local correctness and configuration fixes:** complete; PR [#29](https://github.com/DIME-TILL-DEATH/EgoApp/pull/29) merged into `dev`.
- **Stage 2 — Hierarchical playlist selection and management:** complete; PR [#32](https://github.com/DIME-TILL-DEATH/EgoApp/pull/32) merged into `dev`; owner accepted the final interface.
- **Stage 3 — Playlist editor keyboard navigation:** complete; PR [#33](https://github.com/DIME-TILL-DEATH/EgoApp/pull/33) squash-merged into `dev` at [`40381cf`](https://github.com/DIME-TILL-DEATH/EgoApp/commit/40381cfda972ccdbf070344999ee2d9107442648). CI run [47210434581](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/47210434581) passed all six jobs, including Qt Quick tests on Ubuntu, macOS, Windows x64, and Windows ARM64. The owner confirmed the required manual keyboard/focus checks.
- **Stage 4 — MediaImportService extraction:** complete; PR [#34](https://github.com/DIME-TILL-DEATH/EgoApp/pull/34) squash-merged into `dev` at [`aff4ba2`](https://github.com/DIME-TILL-DEATH/EgoApp/commit/aff4ba22c3e3e0e6af79e9043588859c5adea4d5). CI run [47219345843](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/47219345843) passed the Linux, macOS, Windows x64, and Windows ARM64 build/test jobs. The owner confirmed a representative import to removable media and verified the files are visible in the device workflow.

## Completed stage

**Stage 5 — selection-aware playback and unified keyboard navigation:** implementation and owner validation complete; PR [#35](https://github.com/DIME-TILL-DEATH/EgoApp/pull/35) was squash-merged into `dev` at [`9df76f0`](https://github.com/DIME-TILL-DEATH/EgoApp/commit/9df76f064b52c71a5bbcf19c749795c670b8e6be).

- `SoundCore` retains playback target identity; selecting a playlist song or WAV changes selection only and never starts/toggles playback.
- Playback is initiated or paused only by an explicit user command (Space in the active navigation context or PlayerPanel controls). Switching target through an explicit command starts the new target.
- `EditorNavigationController` centralizes playlist/audio-tree context switching and routes Up/Down/Space to the active editor. Tab and clicking a list switch context; tree navigation follows visible flattened rows.
- The active delegate has a distinct focus outline, separate from the selected-row highlight.
- Hotkeys help and English/Russian translation sources were updated. Qt Quick regression coverage includes navigation routing and the no-autoplay-on-selection contract.

The owner confirmed that tests pass and the interface behavior is correct, including the selection/playback separation and focus indication. CI for the final pre-merge documentation commit [47342890125](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/47342890125) was still in progress at merge time; Ubuntu, Windows x64, Windows ARM64, and macOS jobs had not all reported terminal results. Continue monitoring the run and record its final result before using it as cross-platform evidence.

**Localization artifact note:** the tracked `.ts` sources include the new Hotkeys translations, but the binary `.qm` catalogs have not been regenerated in this environment. Verify/update them with Qt `lrelease` if runtime language catalogs are expected to contain these strings; this is a known packaging/localization limitation, not a code-test failure.

## Completed stage

**Stage 7 — Audio-device change resilience: complete.** PR [#39](https://github.com/DIME-TILL-DEATH/EgoApp/pull/39) passed all six CI jobs in run [47428109256](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/47428109256). The owner confirmed successful real-device checks for output switching/disconnection, playback-position recovery, and startup without available audio devices. The implementation observes output availability, recreates QAudioSink on default-output changes, and retains playback state during temporary device loss. Fake-output tests cover initial no-device waiting, disconnect/reconnect position recovery, explicit pause persistence, and completion after a drained track regains an output. See [Stage 7](docs/ROADMAP.md#stage-7--audio-device-change-resilience).

## Completed stage

**Stage 8 — Playlist persistence and architecture follow-up: complete.** PR [#40](https://github.com/DIME-TILL-DEATH/EgoApp/pull/40) was squash-merged into `dev` at [`832d1d2`](https://github.com/DIME-TILL-DEATH/EgoApp/commit/832d1d230636a2e206b055f8756feb397ec66ccd).

- `PlaylistStorage` is an instance-owned collaborator of `PlaylistRepository` and `PlaylistModel`; its read/write operations are instance methods.
- `Song::fileNum` is the persistent numbered `.ego` record identity, not a row index. Loading retains sparse numbering; editing a loaded record addresses its existing filename, while insert/delete may renumber only the affected suffix.
- `PlaylistModel::m_corrupted` is the single source of truth for the read-only persistence state.
- Multi-file persistence is split into named planning, backup, apply, removal, and restoration steps. Rollback after detected filesystem errors is retained; this is not crash/power-loss atomicity.
- Playlist validation and player labels use complete translated phrases and placeholders. English/Russian TS sources and architecture documentation are updated.
- Regression tests cover editing a sparse playlist loaded from `2.ego` and `10.ego` without rewriting the wrong record, and complete validation-message formatting.
- `UiCore` remains the QML facade/composition root; settings and workspace filesystem adapters remain injectable. No additional service/facade layer was justified.
- CI run [47433717432](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/47433717432) passed all six jobs: Ubuntu Qt 6.12.1, Ubuntu Release, macOS 15 Intel Qt 6.7.3, Windows Server 2022 Qt 6.12.1, Windows Release, and Windows 11 ARM64 Qt 6.12.1.
- No owner-side manual validation was required for this stage.

**Localization artifact note:** the tracked English/Russian `.ts` sources are updated, but checked-in binary `.qm` catalogs were not regenerated in this environment. Runtime catalogs may therefore not yet include the new strings; regenerate them with the project's Qt `lrelease` tool when updating packaged catalogs. This limitation does not affect the passing code/test CI result.


## Stage 9 — repository-wide code-style alignment

**Source formatting applied; CI validation pending** on `repository-code-style-alignment`, based on `64ffc802`.

- The existing `.clang-format` was preserved unchanged and applied with clang-format 18.1.8.
- Added `.qmlformat.ini` for QML: four-space indentation, Unix newlines, 120-column wrapping, no import sorting.
- `scripts/format_code.py` covers 63 tracked C/C++ source/header files and 14 QML files, including tests. The initial formatting commit changed 75 files (C/C++ and QML only).
- CI has a dedicated formatting job using the same pinned formatter versions.
- Generated outputs, deployment payloads, binary resources, and third-party/vendor trees are excluded from formatting only. They remain tracked; the formatting commit changed no binary/resource/vendor files.
- Formatting changes are intended to be whitespace/layout-only; the existing Debug/Release and cross-platform CI matrix remains the behavioral regression gate.

**Owner manual checklist:** none. Stage completion is pending a green formatting job and the existing cross-platform test/build matrix.

## Stage 6 — measured results and current audit

The owner ran the Qt SD benchmark on macOS ARM64 with Qt 6.7.3 and a FAT (MS-DOS) SD volume. The 43 MiB `Nas_net_T1.wav` input produced 2,758 decoder buffers:

- Legacy per-buffer QFile open/append/close: 17.9 s, 2.4 MiB/s.
- QFile opened once: 2.6–3.5 s, 12.2–16.4 MiB/s.
- Production MediaImportService QSaveFile: 2.67 s, 16.1 MiB/s.
- The legacy pattern was about 6.7× slower than production. The old write callback consumed about 17.5 s; the one-open variants spent only about 5–6 ms in summed write callbacks.
- A 256 MiB synthetic run measured 16.9–17.7 MiB/s for one-open QFile and QSaveFile. Most elapsed time was at close/commit, demonstrating deferred filesystem writeback.
- Legacy SoX conversion plus destination write took 2.85 s for the 43 MiB input/output. No performance-driven SoX change is planned.

The benchmark did not force `fsync`; no power-loss durability claim is made.

The measurements cover one owner-supplied SD card and one real decoder source file (plus a 256 MiB synthetic workload); they do not constitute a cross-card or broad source-format comparison. The measured results and their interpretation are retained in [the media import contract](docs/architecture/MEDIA_IMPORT.md). The temporary comparison utility and its runner are intentionally not part of the application repository.

### Audit result

- Current `SdContentModel::startDecoding()` creates and opens one `WavOutputFile` before starting the decoder.
- `slBufferReady()` writes each decoded buffer through the same long-lived writer.
- `finalizeCurrentDecode()` rewrites the header, flushes, and commits that writer.
- `MediaImportService` uses same-directory `QSaveFile` with direct-write fallback disabled.
- Repository search found no remaining per-buffer open/close pattern in the main Qt import path. `DecodeStream` writes a temporary playback spool and is unrelated to SD import. The SoX converter is a separate legacy utility.
- No production writer changes are justified. A regression test was added to assert one writer factory invocation, one open, multiple writes, and one commit for a successful decoded WAV import. Existing tests cover output integrity, partial writes, cancellation, and commit failure.

**Stage 6 completion:** the comparative investigation and regression guard were integrated into `dev` through PR [#37](https://github.com/DIME-TILL-DEATH/EgoApp/pull/37), which passed all six CI jobs in run [47367930158](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/47367930158). The owner confirmed the macOS ARM64 SD-card measurements and successful test results. The measurements did not force `fsync`, so they do not establish power-loss durability; coverage was one owner-supplied SD card and one real source WAV plus a 256 MiB synthetic workload, not a cross-card/source-format matrix.

## Project constraints

- Preserve user data and the existing numbered `.ego` format.
- `.ego` media paths are rooted at the selected workspace; a leading slash is a workspace-root marker, never a host-filesystem root.
- Qt Multimedia is the primary audio path; SoX is legacy. Do not modify third-party SoX implementation.
- New behavior follows TDD; keep applicable documentation in sync.
- Use short-lived topic branches from `dev` and PRs targeting `dev`; squash-merge only with explicit owner approval.
- Windows x64 minimum: Windows 10 1809; ARM64 remains experimental. Linux baseline: Ubuntu 22.04.
