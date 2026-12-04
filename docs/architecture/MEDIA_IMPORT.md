# Media browsing and import

## Responsibility boundary

SdContentModel is the QML-facing workspace media model. It owns browsing/filter/selection state, workspace-rooted path validation, folder operations, decoder lifecycle, and QML-facing import notifications. MediaImportService owns shared SONGS directory preparation, streaming MIDI copies, and safe WAV/MIDI output transactions. Keep filesystem safety and import transaction logic in C++, not QML.

`m_workspacePath` is authoritative for safety checks. Do not trust `QFileSystemModel::rootPath()` or a stale model index as proof that a path belongs to the active workspace.

## Path and index safety

- Validate that an index belongs to the current model before resolving or using it.
- Re-resolve the index path and verify containment beneath the active workspace.
- Reject traversal, foreign/stale indexes, and symlink components where the contract requires workspace containment.
- Keep workspace path validation independent of UI selection state.

## Import transaction behavior

- SdContentModel resolves the selected destination and owns the asynchronous QAudioDecoder batch state, cancellation, progress, and QML-facing notifications.
- MediaImportService centralizes creation/validation of the workspace SONGS directory, bounded-memory MIDI copying, WAV header generation, and same-directory QSaveFile writers for WAV and MIDI.
- Write outputs through same-directory `QSaveFile` transactions with direct-write fallback disabled. Do not truncate an existing destination before the replacement is ready.
- On source-read, decoder, output-write, flush, or commit failure, cancel temporary output and preserve the source and previous destination.
- Process independent batch items sequentially. Previously committed items remain committed if a later item fails; report partial success explicitly.
- Workspace changes cancel the active WAV item and discard pending items.
- Import preparation must not delete source media.

## Filesystem change behavior

After successful app-owned media deletion, SdContentModel emits `mediaFilesystemChanged`; UiCore forwards it to PlaylistService so open playlists refresh missing-media state immediately. PlaylistService also observes external changes under `SONGS`; see [workspace lifecycle](WORKSPACES.md).

## Testing

Regression tests cover path traversal, foreign/stale model indexes, workspace-root containment, import destination semantics, name collisions, deletion notifications, and injected partial-write/commit failures. Symlink-specific cases run where the platform permits directory-symlink creation; Windows may skip them when privileges/policy prevent creation.

See `MainApplication/tests/` and `.github/workflows/ci.yml` for current test targets and platform matrix.

## Search and destination collisions

- The SD-tree filter is a case-insensitive literal prefix search. Characters such as `(`, `+`, and `.` are ordinary text, not regular-expression syntax.
- WAV/MP3 imports map the source basename to a `.wav` destination. If that destination already exists (including a symlink), the item is skipped and reported; it is checked before decoding and again before commit so an existing destination is not silently replaced.
- MIDI and WAV import collisions use the same user-facing `File already exists` policy. A failed filesystem deletion is reported as a deletion failure; path-containment/symlink violations are reported as unsafe-path rejections.
