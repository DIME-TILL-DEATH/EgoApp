# Engineering handoff

> Краткий checkpoint текущей работы. Долговременные правила — в `AGENTS.md`, архитектурные контракты — в `docs/`.

**Updated:** 2026-12-04  
**Integration branch:** `dev`  
**Working branch:** `stage-6-qt-sd-write-benchmark`  
**Branch baseline:** [`7221752`](https://github.com/DIME-TILL-DEATH/EgoApp/commit/72217527acdd68b120a1a7ce77c669be9aa5e985)  
**Active work:** Stage 6 — WAV conversion output throughput to SD card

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

## Active work

**Stage 6 — WAV conversion output throughput to SD card.** The topic branch now contains a test-only Qt diagnostic executable, `sd_write_benchmark`, plus a macOS runner at `scripts/run_sd_write_benchmark_macos.sh`.

- Synthetic PCM tests compare legacy `QFile` open/append/close per chunk, one long-lived `QFile`, and the actual production `MediaImportService::createWavOutputFile()` implementation backed by `QSaveFile`.
- Chunk sizes are configurable; the default set is 16, 64, 256, and 1024 KiB. The report separates payload writes, WAV header finalization, `flush()`, and close/`commit()`.
- Optional `--audio-input` runs the real `QAudioDecoder` at the production 44.1 kHz, stereo, Int16 output format through all three writer strategies.
- Optional `--sox-input` measures the legacy `Resampler::convertFile()` temp-WAV-and-copy path when `converter-lib` is built.
- Successful test WAVs are removed after size/header/SHA-256 verification; failed files are retained. The report is saved incrementally in a new unique folder on the selected volume. No raw device access or destructive operations are used.
- Usage and interpretation: [Qt SD-card write benchmark](docs/SD_WRITE_BENCHMARK.md).

**Pull request:** [#36 — Add Qt SD-card write benchmark](https://github.com/DIME-TILL-DEATH/EgoApp/pull/36).

**Validation status:** source and CMake changes are present on this branch. CI run [47355612312](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/47355612312) is in progress; owner-side macOS/SD-card measurements are pending. Do not treat the benchmark as validated until CI and the owner run are complete.

**Next action:** run CI for this branch, fix any build/test findings, then have the owner run the macOS helper against `/Volumes/SD_EGO` and upload `EgoApp_Qt_Benchmark_Report.json`.


## Project constraints

- Preserve user data and the existing numbered `.ego` format.
- `.ego` media paths are rooted at the selected workspace; a leading slash is a workspace-root marker, never a host-filesystem root.
- Qt Multimedia is the primary audio path; SoX is legacy. Do not modify third-party SoX implementation.
- New behavior follows TDD; keep applicable documentation in sync.
- Use short-lived topic branches from `dev` and PRs targeting `dev`; squash-merge only with explicit owner approval.
- Windows x64 minimum: Windows 10 1809; ARM64 remains experimental. Linux baseline: Ubuntu 22.04.
