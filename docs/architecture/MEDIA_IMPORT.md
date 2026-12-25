# Media browsing and import

## Responsibility boundary

SdContentModel is the QML-facing workspace media model. It owns browsing/filter/selection state, explicit Qt Model/View roles for the MEDIA name, size, type, modified date, and directory state, workspace-rooted path validation, destination resolution, folder operations, and QML-facing import notifications. SdProxyModel owns recursive filtering and deterministic directory-first/name sorting. WavImportQueue owns the QAudioDecoder, sequential WAV batch lifecycle, writer lifecycle, cancellation, stale-callback protection, and structured per-file outcomes. MediaImportService owns shared SONGS directory preparation, streaming MIDI copies, WAV header generation, and safe WAV/MIDI output transactions. Keep filesystem safety and import transaction logic in C++, not QML.

`m_workspacePath` is authoritative for safety checks. Do not trust `QFileSystemModel::rootPath()` or a stale model index as proof that a path belongs to the active workspace.

## Tree presentation

- `SdContentModel` exposes `managerItemName`, `managerItemSizeText`, `managerItemTypeText`, `managerItemModifiedText`, and `managerItemIsDirectory`. The four text roles read the corresponding `QFileSystemModel` columns independently.
- The proxy retains the workspace and its filesystem ancestors independently of the search text, excludes unrelated host paths, and exposes only the SONGS directory beneath the workspace root. The MEDIA view stays detached when its workspace root is invalid.
- `SdProxyModel` forwards those roles to QML. The shared TreeView delegate consumes them as required properties and selects the appropriate value by its current column.
- The Library source model publishes the same collision-resistant role names, but its model has exactly one column: the entry name. Its unused metadata roles return empty strings. The MEDIA model remains four-column; it does not display the Library's single-column representation or substitute one generic `display` value for every cell.
- Neither manager view calls a C++ method to obtain presentation text.
- After attaching `SdContentModel` as its source, `SdProxyModel` applies sorting: directories first, then names case-insensitively with numeric-aware collation and a case-sensitive deterministic tie-breaker.
- The MEDIA tree keeps all four columns (name, size, type, modified date).

## Path and index safety

- Validate that an index belongs to the current model before resolving or using it.
- Re-resolve the index path and verify containment beneath the active workspace.
- Reject traversal, foreign/stale indexes, and symlink components where the contract requires workspace containment.
- Keep workspace path validation independent of UI selection state.

## Import transaction behavior

- SdContentModel validates the selected destination and builds source/destination work items. The SD manager places a viewport-sized background `DropArea` and the `TreeView` as siblings inside a wrapper: the background target is created first, while the TreeView has a higher `z` value. Existing delegate `DropArea`s remain above the background target and continue to handle row drops (to the represented directory, or a file's parent). Drops into blank viewport space reach the background target and call `addContentToSongs()`, which routes imports to the SONGS root. This layering needs no coordinate mapping or manual row hit-testing; the add-to-SONGS indicator is shown by the background target while it contains a drag. Source folder paths are normalized before deriving their destination name, including trailing separators. Folders are traversed recursively without following source symlinks, supported files retain their relative folder structure under the selected destination, and unsupported file types are ignored. Destination subdirectories are created one component at a time with containment and symlink checks before descending. It forwards decode progress, save-phase notifications, and completion to QML.
- The SD delete-confirmation dialog reads `NameRole` from the selected proxy-model index. The role resolves the entry name from column 0 regardless of which TreeView column is selected; QML does not call a presentation-specific C++ helper. The display-compatibility warning separates its list of copied paths from the surrounding text with blank lines above and below.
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

## EgoGIG filename compatibility

Every imported destination path is checked component by component before creating destination directories or writing media:

- The filesystem check follows the companion EgoGIG firmware's FatFs configuration at `main` commit `0de5fa0ed97411b39cc1c98e40972767b7006a4f`: long filenames are enabled (`FF_USE_LFN=3`, `FF_MAX_LFN=255`), the OEM code page is CP866 (`FF_CODE_PAGE=866`), and the FatFs API uses ANSI/OEM strings (`FF_LFN_UNICODE=0`). The branch reports firmware version 1.04.08; no firmware tags are currently published.
- A component is rejected when it exceeds 255 UTF-16 code units, cannot be represented in CP866, is empty or `.`/`..`, ends in a dot or space, contains control characters, or contains a FAT-forbidden character (`"`, `*`, `/`, `:`, `<`, `>`, `?`, `\`, or `|`). Rejected items are not copied; the source remains untouched. Invalid directory components prevent creation of the corresponding destination subtree.
- Device-display compatibility is checked only as part of media import, after successful copy/conversion. It is not part of playlist validation, startup, playlist selection, or CHECK. The warning lists imported workspace-relative paths that may not render correctly on the current device firmware.
- The firmware's `oem2wh1602d_cyr` lookup table in `src/application/lcd-hd44780.cc` maps ASCII bytes `0x20` through `0x7E` to themselves; `oem2winstar()` applies this table before names are passed to `StringOut()`. Apostrophes, square brackets, and all other printable ASCII punctuation are therefore display-compatible. The table also contains CP866 mappings for extended bytes, but the application retains its current Cyrillic import warning policy. This warning does not make an existing playlist invalid.

The filesystem check is deliberately stricter than FatFs' storage format where host filesystems impose additional trailing-dot/space restrictions. The current firmware source is main commit 0de5fa0ed97411b39cc1c98e40972767b7006a4f and reports version 1.04.08 in src/options.mk; no release tags are published.

## WAV output writing

- For each decoded WAV destination, `WavImportQueue` creates one output writer and opens it once before starting `QAudioDecoder`.
- Every `bufferReady` callback writes its decoded PCM bytes through that same writer. Keep one destination writer open for all decoded buffers; do not reopen and close the destination for individual buffers.
- Finalization rewrites the WAV header, flushes, and commits the same `QSaveFile` transaction. The UI changes its status text from conversion to file saving; it does not display a second progress bar or imply a percentage. The synchronous commit preserves atomic replacement, but a slow filesystem may briefly block the UI.
- `sdcontentmodel_tests` includes `wavImportUsesOneWriterAndReportsTheSavePhase()`, asserting one writer factory call, one open, multiple buffer writes, one commit per successful import, and that save-phase notifications bracket the commit.

## Filesystem change behavior

After successful app-owned media deletion, SdContentModel emits `mediaFilesystemChanged`; UiCore forwards it to PlaylistService so open playlists refresh missing-media state immediately. PlaylistService also observes external changes under `SONGS`; see [workspace lifecycle](WORKSPACES.md).

## Testing

Regression tests cover all five named SD roles through the proxy, all four column values, and directory-first/name sorting, path traversal, foreign/stale model indexes, workspace-root containment, import destination semantics, name collisions, deletion notifications, injected partial-write/commit failures, sequential WAV outcomes, workspace cancellation, aggregated multi-item reporting, and the ordering of WAV conversion/save phase notifications. Test collaborators are injected through `SdContentModelDependencies`; no friend-only or test-only mutation hooks are exposed. Symlink-specific cases run where the platform permits directory-symlink creation; Windows may skip them when privileges/policy prevent creation.

See `MainApplication/tests/` and `.github/workflows/ci.yml` for current test targets and platform matrix.

## Search and destination collisions

- The SD-tree filter is a case-insensitive literal substring search. Characters such as `(`, `+`, and `.` are ordinary text, not regular-expression syntax. While a search is active, the source model requests as-yet-unloaded SONGS subdirectories (without descending through symlinks), and coalesces asynchronous source updates into a new filter evaluation. The view expands matching branches again as results arrive.
- WAV/MP3 imports map the source basename to a `.wav` destination in the corresponding imported folder. If that destination already exists (including a symlink), the item is skipped and reported; it is checked before decoding and again before commit.
- Dropping a folder creates/merges a same-named folder below the selected destination and recursively imports supported descendants while preserving their relative directory layout. Symbolic links are not traversed; unsupported files are ignored.
- MIDI and WAV import collisions use the same user-facing `File already exists` policy. A failed filesystem deletion is reported as a deletion failure; path-containment/symlink violations are reported as unsafe-path rejections.
- The checks do not provide a strict no-clobber guarantee against another process creating the destination in the narrow interval before `QSaveFile::commit()`. The application workflow is sequential and single-instance; no additional platform-specific no-clobber mechanism is implemented.
