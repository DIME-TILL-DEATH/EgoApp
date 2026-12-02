# Workspace lifecycle and ownership

## Initialization and switching

- Initialization is retryable until a workspace is ready. A failed attempt must not publish `workspaceChanged` or leave collaborators configured to a partial workspace.
- An unsafe saved path falls back to the default workspace. A safe saved path that is missing, not a directory, or unreadable fails explicitly rather than silently selecting a different workspace.
- Default-workspace creation is checked. A user-selected workspace is never implicitly created; it must already be a safe, existing, readable directory.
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
- **WorkspaceCoordinator:** initialization, safe-root/default-directory policy, and two-phase workspace switching.
- **PlaylistService:** playlist discovery/lifecycle, PlaylistModel ownership, workspace-scoped media watches and validity refresh.
- **SdContentModel:** QML-facing media browser and workspace media operations. See [media/import contracts](MEDIA_IMPORT.md).
