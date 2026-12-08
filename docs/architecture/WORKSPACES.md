# Workspace lifecycle and ownership

## Initialization and switching

- Startup first attempts the saved workspace. If no preference exists, or the saved path is unsafe, missing, not a directory, or unreadable, initialization enters an explicit selection-required state. It does not create a default workspace or silently switch to another path.
- Selection-required startup is not an initialization error: collaborators remain unconfigured, and the UI can present workspace selection while keeping workspace-dependent editors disabled.
- `SdContentModel::workspacePath()` remains empty and its exposed `rootIndex` remains invalid until a workspace is selected. Do not use `QFileSystemModel::rootPath()` alone to infer that a workspace is active: the base Qt model may report its own default filesystem root even before EgoApp configures a workspace.
- A manually selected workspace must already be a safe, existing, readable directory; the application does not create it implicitly.
- A successful selection prepares and commits the workspace through the same transaction used for later switching.
- Switching order: validate the new root, prepare a complete PlaylistService snapshot without mutating active models, persist and sync the preference, commit the prepared playlist snapshot, then set the SdContentModel root. UiCore resets selection and publishes diagnostics and `workspaceChanged` only after successful commit.
- If preparation fails, settings and collaborators remain unchanged. If settings sync fails, the previous preference is restored and collaborators remain unchanged. A failure to confirm restoration is reported explicitly.
- This prevents detected preparation/persistence failures from producing a mixed active workspace; it does not claim crash-atomicity across settings and in-memory models.

## Media validity refresh

PlaylistService owns a workspace-scoped QFileSystemWatcher for the workspace root and directories under `SONGS`. It debounces notifications, reconciles watches as directories appear/disappear, and refreshes missing-media/MIDI roles on open playlist models. A 2-second fallback reconciliation retries watch registration and refreshes validity when a platform refuses one or more watches.

App-owned deletion is synchronous: SdContentModel emits `mediaFilesystemChanged` after successful removal, and UiCore forwards it to PlaylistService. Do not rely on asynchronous watcher notifications for operations initiated by the application. Workspace commits remove old watches before registering the new root. Missing media does not alter playlist records.

## C++ ownership

- `std::unique_ptr<T>` owns objects whose lifetime is controlled by their containing class. PlaylistService owns parentless PlaylistModel instances this way; DecodeStream owns its PCM spool.
- `T&` represents mandatory borrowed dependencies. Injected UiCore settings/filesystem dependencies must outlive UiCore.
- `QPointer<T>` observes QObjects that may be independently or asynchronously destroyed, such as the selected PlaylistModel and DecodeStream decoder/source handles.
- Raw pointers are suitable for short-lived borrowed API parameters/returns, not long-lived ownership.
- Never combine QObject parent ownership with a second RAII owner.

## Dependency seams

UiCore and WorkspaceCoordinator accept narrow settings-store and workspace-filesystem interfaces so tests can inject fakes. Production Qt adapters remain private implementation details; their creation helpers are composition glue, not a general plugin/factory framework.

## Service boundaries

- **UiCore:** QML-facing facade and composition root; translates service results into the established QML signals/properties.
- **WorkspaceCoordinator:** saved-workspace restoration, explicit selection-required startup state, safe-root validation, and two-phase workspace switching.
- **PlaylistService:** playlist discovery/lifecycle, PlaylistModel ownership, workspace-scoped media watches and validity refresh.
- **SdContentModel:** QML-facing media browser and workspace media operations. See [media/import contracts](MEDIA_IMPORT.md).
