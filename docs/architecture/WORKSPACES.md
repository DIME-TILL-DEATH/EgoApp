# Workspace lifecycle and ownership

## Initialization and switching

- Startup never creates a default workspace. Standalone first attempts the saved path using ordinary filesystem access. The App Store build first resolves the saved app-scoped security bookmark and activates its security scope; a bare saved path without a restorable bookmark is never trusted. If saved access is absent, stale/unresolvable, unsafe, missing, or unreadable, initialization enters an explicit selection-required state and does not silently switch to an internal path.
- Selection-required startup is not an initialization error: collaborators remain unconfigured. The main application window stays hidden; a separate modal `WorkspaceDiscoveryDialog` (`ApplicationWindow`) is shown until a workspace is successfully activated. Its themed background and text colors follow the active Qt Quick Controls palette. A child `StateGroup` owns the `workspaceDiscoveryInProgress`, `workspaceFound`, `workspaceNotFound`, and `workspaceDiscoveryIncomplete` states and drives the message, progress indicator, and action-row visibility; `ApplicationWindow` itself has no `state` property. Do not duplicate this presentation logic with per-control boolean conditions. Closing the dialog before a workspace is selected exits the application. Once a workspace is active, the same dialog can be opened from File → Find EgoGIG4 SD card… and closed without affecting the active workspace.
- `SdContentModel::workspacePath()` remains empty and its exposed `rootIndex` remains invalid until a workspace is selected. Its `SdProxyModel` remains detached from the underlying `QFileSystemModel` until `setWorkspace()` configures the root, and the QML SD `TreeView` binds no model while selection is required. Do not use `QFileSystemModel::rootPath()` alone to infer that a workspace is active: the base Qt model may report its own default filesystem root even before EgoApp configures a workspace.
- A manually selected workspace must already be a safe, existing, readable directory; the application does not create it implicitly.
- A successful selection prepares and commits the workspace through the same transaction used for later switching.
- Switching order: obtain any required platform access, validate the new root, prepare a complete PlaylistService snapshot without mutating active models, persist and sync the workspace path plus opaque bookmark as one preference transaction, commit the prepared playlist snapshot, then set the SdContentModel root. The previous security scope remains active until the new workspace commits; a failed switch discards the pending scope and preserves the previous one. UiCore resets selection and publishes diagnostics and `workspaceChanged` only after successful commit.
- If preparation fails, settings and collaborators remain unchanged. If settings sync fails, the previous preference is restored and collaborators remain unchanged. A failure to confirm restoration is reported explicitly.
- This prevents detected preparation/persistence failures from producing a mixed active workspace; it does not claim crash-atomicity across settings and in-memory models.

## Media validity refresh

PlaylistService owns a workspace-scoped QFileSystemWatcher for the workspace root and directories under `SONGS`. It debounces notifications, reconciles watches as directories appear/disappear, and refreshes missing-media/MIDI roles on open playlist models. A 2-second fallback reconciliation retries watch registration and refreshes validity when a platform refuses one or more watches.

App-owned deletion is synchronous: SdContentModel emits `mediaFilesystemChanged` after successful removal, and UiCore forwards it to PlaylistService. Do not rely on asynchronous watcher notifications for operations initiated by the application. Workspace commits remove old watches before registering the new root. Missing media does not alter playlist records.

## C++ ownership

- `std::unique_ptr<T>` owns objects whose lifetime is controlled by their containing class. PlaylistService owns parentless PlaylistModel instances this way; DecodeStream owns its PCM spool.
- `T&` represents mandatory borrowed dependencies. Injected UiCore settings, filesystem, discovery, and workspace-access dependencies must outlive UiCore. Production-owned platform adapters are released by UiCore.
- `QPointer<T>` observes QObjects that may be independently or asynchronously destroyed, such as the selected PlaylistModel and DecodeStream decoder/source handles.
- Raw pointers are suitable for short-lived borrowed API parameters/returns, not long-lived ownership.
- Never combine QObject parent ownership with a second RAII owner.

## Dependency seams

UiCore and WorkspaceCoordinator accept narrow settings-store and workspace-filesystem interfaces so tests can inject fakes. UiCore also accepts a workspace-discovery provider and a platform-access provider. Production Qt/macOS adapters remain private implementation details; their creation helpers are composition glue, not a general plugin/factory framework.

## Mounted-volume discovery

- `WorkspaceRootDiscovery` is separate from `WorkspaceCoordinator`: it enumerates mounted-volume roots and inspects only the root-level `system.ego` marker. It never searches child directories and never activates a workspace.
- The Qt provider uses `QStorageInfo::mountedVolumes()`. Manual rediscovery executes the read-only discovery provider on a worker thread; provider implementations and their filesystem collaborators must be safe for background read-only use. Candidate structural validation and all workspace activation remain on the UiCore thread. Tests inject a deterministic mounted-volume provider and filesystem marker inspector.
- A regular root-level marker produces a discovery candidate. A missing marker is a readable non-candidate; a non-file/symlink marker is reported as invalid; an unreadable or not-ready volume is reported as inaccessible/unknown.
- Discovery completeness is `Complete` when every listed volume was inspected, `Partial` when some were inspected and some were inaccessible, and `Unavailable` when no listed volume could be inspected. An empty mounted-volume list is a complete empty result.
- Before a candidate is exposed to QML, `WorkspaceCoordinator` performs non-mutating structural validation using the same playlist preparation path as activation. The workspace root must be safe, existing, and readable. A missing `PLAYLIST` directory is valid for an empty workspace; if present, it must be a readable, non-symlink directory. A malformed `PLAYLIST` entry rejects the candidate. A root or playlist directory that becomes unreadable is classified as inaccessible/unknown, not as malformed.
- Validation prepares a temporary playlist snapshot only; it does not change settings, activate models, or mutate workspace files. After the user confirms a candidate through the folder dialog, the existing transactional selection path prepares it again before persistence and activation.
- At startup, UiCore runs discovery only when explicit selection or recovery is required; a valid saved workspace bypasses automatic discovery. The File → Find EgoGIG4 SD card… command can explicitly run discovery at any time, including while a workspace is active. Manual rediscovery runs the mounted-root scan asynchronously and exposes an in-progress state to QML; structural validation is applied after the scan completes. It clears and refreshes the displayed candidates but never switches or deactivates the current workspace. Only an explicit candidate selection enters the normal workspace-switch transaction. Candidates and incomplete-discovery status are exposed to QML.
- Selecting a discovered candidate is an explicit user action. Standalone activates a single validated candidate directly through the normal transactional workspace-selection path; it does not ask the user to grant filesystem permissions or confirm the same folder a second time. When multiple candidates are found, the startup window lists them separately. The App Store build still opens the native system folder panel at the discovered candidate so the user can grant sandbox access. Discovery itself never activates a candidate. The Other action opens the ordinary folder picker in Standalone or the native authorization panel in the App Store build.
- Standalone candidate selection uses the folder dialog and ordinary filesystem access. The App Store build uses an explicit `EgoGIGDistribution=AppStore` bundle marker and a native `NSOpenPanel`; the selected folder is confirmed by the user, converted to an app-scoped security bookmark, and kept active for the selected Workspace lifetime.
- On App Store startup, UiCore resolves the saved bookmark before WorkspaceCoordinator sees a path. A stale bookmark is refreshed and persisted. Missing/unresolvable bookmarks, scope activation failures, and inaccessible selected volumes return to discovery/manual selection; a legacy path without a bookmark is ignored.
- Workspace path and bookmark are persisted together by WorkspaceCoordinator. A pending new security scope is committed only after the workspace transaction succeeds; on cancellation/failure it is discarded while the previous active scope remains. UiCore releases the current scope on destruction.
- The App Store entitlement file includes `com.apple.security.files.bookmarks.app-scope`. The App Store copy's bundle marker is changed before signing; Standalone retains the default `Standalone` marker.
- Automated tests cover bookmark restoration and refresh, refusal to trust an unbookmarked saved path, failed bookmark recovery, authorized folder selection, cancellation preserving the active workspace, and transactional path/bookmark rollback. Real NSOpenPanel interaction, sandbox behavior after relaunch, and SD-card removal/reinsertion still require owner-side macOS validation.

## Service boundaries

- **UiCore:** QML-facing facade and composition root; translates service results into the established QML signals/properties and coordinates the platform workspace-access lifecycle.
- **Workspace access adapter:** obtains/restores macOS security-scoped access and opaque bookmarks; AppKit APIs stay isolated from domain and QML code.
- **WorkspaceCoordinator:** saved-workspace restoration, explicit selection-required startup state, safe-root validation, and two-phase workspace switching.
- **PlaylistService:** playlist discovery/lifecycle, PlaylistModel ownership, workspace-scoped media watches and validity refresh.
- **SdContentModel:** QML-facing media browser and workspace media operations. See [media/import contracts](MEDIA_IMPORT.md).
