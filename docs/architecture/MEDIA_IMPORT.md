# Media browsing and import

## Responsibility boundary

SdContentModel is the QML-facing workspace media model. It owns browsing/filter/selection state, workspace-rooted path validation, destination resolution, folder operations, and QML-facing import notifications. WavImportQueue owns the QAudioDecoder, sequential WAV batch lifecycle, writer lifecycle, cancellation, stale-callback protection, and structured per-file outcomes. MediaImportService owns shared SONGS directory preparation, streaming MIDI copies, WAV header generation, and safe WAV/MIDI output transactions. Keep filesystem safety and import transaction logic in C++, not QML.

`m_workspacePath` is authoritative for safety checks. Do not trust `QFileSystemModel::rootPath()` or a stale model index as proof that a path belongs to the active workspace.

## Path and index safety

- Validate that an index belongs to the current model before resolving or using it.
- Re-resolve the index path and verify containment beneath the active workspace.
- Reject traversal, foreign/stale indexes, and symlink components where the contract requires workspace containment.
- Keep workspace path validation independent of UI selection state.

## Import transaction behavior

- SdContentModel validates the selected destination and builds source/destination work items. Dropped files and folders are accepted; drops on delegates target the represented directory (or a file's parent), while drops in empty tree space target the SONGS root. The full TreeView accepts drops and shows an add-to-SONGS cursor indicator outside delegates. Source folder paths are normalized before deriving their destination name, including trailing separators. Folders are traversed recursively without following source symlinks, supported files retain their relative folder structure under the selected destination, and unsupported file types are ignored. Destination subdirectories are created one component at a time with containment and symlink checks before descending. It forwards decode progress, save-phase notifications, and completion to QML.
- The SD browser displays WAV and MIDI files because both are consumed by the device: playlist tracks reference WAV files, and the firmware automatically checks for a same-basename `.mid` sidecar when loading a WAV track. MP3 is an import-only source format; it is decoded and written as WAV, so it is not a device-side SONGS file. `QFileSystemModel::setNameFilters()` and `SdProxyModel::filterAcceptsRow()` both allow `.wav` and `.mid` case-insensitively while excluding unrelated files. MIDI sidecars are visible and manageable in the SD browser but are not independently selectable as playlist audio tracks. The Add WAV dialog accepts WAV and MP3, the Add MIDI dialog accepts MIDI, and drag-and-drop/folder import accepts supported WAV/MP3/MIDI files. WAV and MP3 imports both pass through the same `QAudioDecoder` pipeline and are converted to stereo 44.1 kHz, 16-bit PCM WAV. Actual MP3 decoding depends on the multimedia backend/codecs available on the target OS; the application does not bundle a separate MP3 decoder.
- WavImportQueue processes WAV/MP3 items sequentially and owns decoder callbacks, one output writer per item, item finalization, cancellation, and generation-based stale-callback protection. It emits a distinct save phase around WAV header finalization, flush, and commit; this phase is a state notification, not a percentage estimate. Finalization runs synchronously in the queue thread; a slow filesystem commit can briefly block the UI event loop.
- MediaImportService centralizes creation/validation of the workspace SONGS directory, bounded-memory MIDI copying, WAV header generation through the shared SoX-independent `WavHeader` library, and same-directory QSaveFile writers for WAV and MIDI.
- Write outputs through same-directory `QSaveFile` transactions with direct-write fallback disabled. Do not truncate an existing destination before the replacement is ready.
- On source-read, decoder, output-write, flush, or commit failure, cancel temporary output and preserve the source and previous destination.
- Process independent WAV batch items sequentially. Previously committed items remain committed if a later item fails; report partial success explicitly.
- Return a structured outcome for every WAV item: imported, skipped (destination collision), failed, or cancelled.
- SdContentModel combines MIDI and WAV outcomes and reports all skipped items and failures in one final batch message instead of emitting a last-error-wins sequence.
- Workspace changes cancel the active WAV item and mark pending items cancelled; late decoder callbacks cannot mutate the next workspace.
- Import preparation must not delete source media.

## WAV output write-performance contract

- For each decoded WAV destination, `WavImportQueue` creates one output writer and opens it once before starting `QAudioDecoder`.
- Every `bufferReady` callback writes its decoded PCM bytes through that same writer. Never reopen/close the destination for individual audio buffers; this defeats buffered I/O and was measured to be about 6.7× slower on the tested SD card.
- Finalization rewrites the WAV header, flushes, and commits the same `QSaveFile` transaction. The UI changes its status text from conversion to file saving; it does not display a second progress bar or imply a percentage. The synchronous commit is intentionally kept simple and preserves atomic replacement, but a slow filesystem may briefly block the UI. Measure the complete operation through commit rather than timing only individual `write()` calls, because filesystem writeback may be deferred until flush/commit.
- `sdcontentmodel_tests` includes `wavImportUsesOneWriterAndReportsTheSavePhase()`, asserting one writer factory call, one open, multiple buffer writes, one commit per successful import, and that save-phase notifications bracket the commit.

### Measured SD-card write findings (macOS ARM64)

The owner supplied comparative measurements made with Qt 6.7.3 and a FAT (MS-DOS) SD volume. The one-off diagnostic program used to gather them is not maintained in this repository. With a 43 MiB PCM WAV source (`Nas_net_T1.wav`, 2,758 decoder buffers):

| Writer strategy | Total time | Throughput |
|---|---:|---:|
| Legacy open/append/close for every buffer | 17.9 s | 2.4 MiB/s |
| QFile opened once | 2.6–3.5 s | 12.2–16.4 MiB/s |
| Production QSaveFile | 2.67 s | 16.1 MiB/s |

The old per-buffer pattern took about 6.7× as long as the production writer. Its write callback time was about 17.5 s, versus roughly 5–6 ms summed across the one-open writers.

A 256 MiB synthetic test measured approximately 16.9–17.7 MiB/s for both one-open QFile and production QSaveFile. Most elapsed time was observed at close/commit, so payload `write()` duration alone is not a useful throughput metric. The legacy SoX path completed conversion plus destination write in 2.85 s for the 43 MiB source/output; no speed-driven SoX change is indicated.

These measurements do not include a forced `fsync` and therefore do not establish power-loss durability. They describe completion time reported by Qt and the filesystem on the tested Mac/SD-card combination, not a universal card-speed guarantee.

## Filesystem change behavior

After successful app-owned media deletion, SdContentModel emits `mediaFilesystemChanged`; UiCore forwards it to PlaylistService so open playlists refresh missing-media state immediately. PlaylistService also observes external changes under `SONGS`; see [workspace lifecycle](WORKSPACES.md).

## Testing

Regression tests cover path traversal, foreign/stale model indexes, workspace-root containment, import destination semantics, name collisions, deletion notifications, injected partial-write/commit failures, sequential WAV outcomes, workspace cancellation, aggregated multi-item reporting, and the ordering of WAV conversion/save phase notifications. Test collaborators are injected through `SdContentModelDependencies`; no friend-only or test-only mutation hooks are exposed. Symlink-specific cases run where the platform permits directory-symlink creation; Windows may skip them when privileges/policy prevent creation.

See `MainApplication/tests/` and `.github/workflows/ci.yml` for current test targets and platform matrix.

## Search and destination collisions

- The SD-tree filter is a case-insensitive literal prefix search. Characters such as `(`, `+`, and `.` are ordinary text, not regular-expression syntax.
- WAV/MP3 imports map the source basename to a `.wav` destination in the corresponding imported folder. If that destination already exists (including a symlink), the item is skipped and reported; it is checked before decoding and again before commit.
- Dropping a folder creates/merges a same-named folder below the selected destination and recursively imports supported descendants while preserving their relative directory layout. Symbolic links are not traversed; unsupported files are ignored.
- MIDI and WAV import collisions use the same user-facing `File already exists` policy. A failed filesystem deletion is reported as a deletion failure; path-containment/symlink violations are reported as unsafe-path rejections.
- The checks do not provide a strict no-clobber guarantee against another process creating the destination in the narrow interval before `QSaveFile::commit()`. This race is considered unlikely in the intended sequential, single-instance workflow, so no additional platform-specific mechanism is currently justified. Reassess if concurrent access becomes a supported or observed use case.
