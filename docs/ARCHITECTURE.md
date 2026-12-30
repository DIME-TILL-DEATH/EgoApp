# Architecture

This document describes the current high-level structure. Detailed contracts are split by subsystem.

```mermaid
flowchart TD
 QML[QML UI] --> CORE[UiCore facade]
 QML --> SOUNDCORE[SoundCore]
 CORE --> STARTUP[WorkspaceStartupController]
 STARTUP --> COORD[WorkspaceCoordinator]
 CORE --> SERVICE[PlaylistService]
 COORD --> SERVICE
 COORD --> SD[SdContentModel]
 SERVICE --> REPO[PlaylistRepository]
 SERVICE --> PL[PlaylistModel]
 SERVICE --> DURATION[PlaylistDurationController]
 DURATION --> CALC[PlaylistDuration]
 CALC --> META[MediaFileInfoProvider]
 SERVICE --> META
 PL --> META
 REPO --> STORAGE[PlaylistStorage]
 PL --> STORAGE
 STORAGE --> EGO[Numbered .ego files]
 SD --> FSM[Workspace filesystem]
 SD --> IMPORT[MediaImportService]
 SD --> WAVQUEUE[WavImportQueue]
 WAVQUEUE --> IMPORT
 WAVQUEUE --> DEC[QAudioDecoder]
 SOUNDCORE --> PLAYER[SoundPlayer]
 PLAYER --> STREAM[DecodeStream × 2]
 STREAM --> MIX[AudioMixer]
 MIX --> OUT[AudioOutput / QAudioSink]
```

The diagram is conceptual, not a complete call graph.

## Source layout

- `MainApplication/qml/` — QML presentation, compiled into the `EgoApp` module; localized onboarding tour copy and changelog bodies are maintained separately as JSON/HTML Qt resources in `MainApplication/resources/onboarding/` and exposed to QML by `OnboardingContent`; `EditorNavigationController` centralizes playlist/audio-tree context and key routing. `MediaManager` hosts persistent MEDIA and SONGS views; the Library manager has its own extended selection and player while the playlist remains single-select. The Library source model supplies explicit model roles for the entry name and directory state; its TreeView has one name column. SD TreeView drag-and-drop uses a viewport-sized background DropArea behind the TreeView; delegate DropAreas remain above it for row targets, while blank viewport drops import into the SONGS root. The SD source model supplies independent roles for filename, size, file type, modified date, and directory state; its TreeView retains four columns. Its proxy applies case-insensitive substring filtering to WAV/MIDI filenames and folder names, retaining ancestor folders when a descendant matches; this follows the Library proxy's recursive subtree-matching approach. Both use collision-resistant role names to avoid overriding FINAL properties on Qt's `TreeViewDelegate`. A `QSortFilterProxyModel` applies recursive Library filtering, directory-first sorting, and proxy/source index mapping; the SD proxy sorts directories before files and names within each group. Both trees reserve a separate right-hand scrollbar gutter and use the shared `ManagerTreeScrollBar` with an opaque palette text-colored thumb on a palette base-colored track. Their uniform row height and flattened visible row count determine the content height, so the attached scrollbar reflects the viewport-to-content ratio, subject to a minimum usable thumb length. The scrollbar is shown whenever content exceeds the viewport height. Both trees use the shared `ManagerTreeViewDelegate` for full-width alternating rows, emphasized directory labels, and consistent keyboard-focus treatment. QML retains only interaction state and dialog orchestration. Selection remains independent from playback; the active delegate shows a separate keyboard-focus outline.
- `MainApplication/` — application entry point and QML-facing facade.
- `MainApplication/settings/` — application-wide settings-store contract and QSettings adapter; no workspace or localization policy.
- `MainApplication/workspace/` — startup controller, workspace coordinator/discovery, and platform access adapters.
- `MainApplication/media/` — SD content model, media output transactions, streaming MIDI copies, WAV decoding queue, and shared SONGS directory preparation, workspace media paths and media metadata inspection.
- `MainApplication/midi/` — pure `MidiSettingsFile` binary-format component plus the MIDI settings controller and safe persistence for firmware `ctrl.ego` and `midi_map.ego` files.
- `MainApplication/playlists/` — playlist service, model, repository, storage, and song domain.
- `MainApplication/audio/` — playback orchestration, decoding, mixing, and output abstraction.
- `MainApplication/tests/` — isolated Qt Test targets and shared test support.
- `WavHeader/` — SoX-independent static PCM WAV-header reader and writer shared by the main application and legacy converter.
- `WavConverterLib/` and `WavConverterShell/` — isolated legacy SoX-based converter path.

## Runtime and QML boundary

The main window keeps workspace selection in a dedicated full-width row above the editors. Playlist track-volume controls are hosted by `PlaylistManagerView` along its left edge; the WAV volume control is hosted by `SDContentManagerView` along its right edge; and the independent Library track-volume controls occupy that same right-edge area in `LibraryManagerView`. In Playlist and Library, the shared `TrackVolumeControl` composes one stereo or two mono faders for each track according to its independent monitoring mode. Both platform menu implementations expose the same mode settings in the Interface → Audio monitoring submenu. Each editor exposes a minimum width calculated from its control layout, faders and insets. The horizontal SplitView uses those minima for the playlist and active MEDIA/SONGS view; the window minimum includes both panes, the divider and the outer margins. Editor content layouts clip overflow without clipping the Library drag proxy. Because these controls belong to their views, switching MEDIA / SONGS also switches the visible volume controls. `MediaManager` uses a `TabBar` for the two modes and keeps both managers instantiated in a `StackLayout` so view state survives switching.

- QML is compiled into the `EgoApp` module; load it with `QQmlApplicationEngine::loadFromModule("EgoApp", "Main")`. Do not load source-tree QML paths at runtime.
- QML source basenames are preserved with `QT_RESOURCE_ALIAS`; `AppGlobals.qml` remains a singleton.
- QML-registered C++ types are UiCore, SoundCore, SdContentModel, LibraryManager, PlaylistModel, and SoundPlayer. `LibraryContentModel` remains a C++ item model exposed through `LibraryManager.contentModel`; its role constants are re-exported by `LibraryManager` for QML use.
- The application uses the native `Qt.labs.platform.MenuBar` on macOS. Windows and Linux use the Qt Quick Controls `MenuBar`, attached through `ApplicationWindow.menuBar`, so the menu follows the application window palette and Quick Controls style. The application uses `QApplication` because Qt Labs Platform uses Qt Widgets as its fallback on platforms without a native menu implementation; Qt Widgets and Qt Quick Controls both use Fusion. Custom QML components use the containing `ApplicationWindow` or control palette rather than creating independent system-palette sources. In-window application dialogs share `AppDialog`: an opaque palette-based surface with a contrasting outline, plus a palette-adaptive scrim for modal dialogs. Qt Quick Controls stacks the scrim below each modal popup; modeless dialogs retain their existing interaction semantics. Workspace discovery, a separate application-modal window, dims the main window's content while open. Platform/Qt Quick Dialogs file and message dialogs retain their platform presentation.
- The main window queues playlist-check/load results, damaged-playlist warnings, and UiCore/SoundCore error dialogs until startup is ready and the onboarding tour and changelog are closed. Queued diagnostics are presented one at a time in arrival order. Dismissing a tour preserves its completion setting but permits an eligible changelog to open before diagnostics.
- UiCore is the QML-facing application facade and composition root. It owns the QML-facing models and delegates workspace startup, discovery, and platform access to `WorkspaceStartupController`; playlist operations remain coordinated through `PlaylistService`. Tests inject borrowed collaborators through one `UiCoreDependencies` bundle: settings store and filesystem references are mandatory, while discovery and platform access are optional borrowed pointers. Those collaborators must outlive `UiCore`; the translator factory is moved into `LocalizationService`. The default production constructor retains ownership of its settings/filesystem adapters and production discovery/access objects. Localization and external-tool workflows remain separate collaborators. Keep internal services and filesystem policy in C++ rather than exposing them to QML merely to remove short delegations.
- `UiCoreSettingsStore` is an application-wide persistence port in `settings/`; `QtSettingsStore` is its production QSettings adapter. Workspace path/bookmark transaction and rollback policy belongs to `WorkspaceCoordinator`, while language preference policy belongs to `LocalizationService`. Neither feature subsystem owns or constructs QSettings directly. The default adapter uses Qt's existing organization/application identifiers and platform storage location; existing keys and stored QVariant types remain compatibility contracts.
- The primary audio path uses Qt Multimedia. SoX-based conversion remains an isolated legacy path.
- Both `MediaImportService` and the legacy converter use `WavHeader`; WAV header serialization does not depend on SoX.

`PlayerPanel` is a reusable visual component with a fixed 80 px height in Playlist, SD Content, and Library views. Its root remains enabled so palette and frame rendering stay consistent between player instances. The `controlsEnabled` property gates only transport buttons and the seek slider; callers must retain domain guards in playback handlers as well.

## Responsibility map

| Component | Responsibility |
|---|---|
| UiCore | QML facade, collaborator composition, playlist presentation, high-level QML-facing signals |
| UiCoreSettingsStore / QtSettingsStore | Narrow key/value persistence contract and QSettings-backed adapter; no feature-specific key or transaction policy |
| WorkspaceStartupController | Saved-workspace startup, security-bookmark lifecycle, asynchronous discovery, candidate validation, selection flow, and coordination of activation |
| WorkspaceCoordinator | Structural validation and transactional workspace switching (including path/bookmark persistence) |
| Platform workspace-access adapter | macOS App Store native folder authorization, security-scoped bookmark restore/refresh, and scope lifetime; isolated from domain logic |
| PlaylistService | Playlist lifecycle, model ownership, media-validity refresh, active-playlist duration requests and application of results |
| PlaylistDuration | Playlist duration aggregation |
| PlaylistDurationController | Sequential asynchronous duration requests, cancellation, workspace cache ownership |
| MediaFileInfoProvider | Read-only workspace media inspection, RIFF duration lookup and cache revalidation |
| PlaylistRepository | Playlist directory discovery and safe create/remove operations |
| PlaylistStorage | Numbered `.ego` persistence and format compatibility |
| PlaylistModel | One playlist's song state, derived duration state and Qt Model/View contract |
| LibraryContentModel | Read-only hierarchical view of `LIBRARY/` directories and `.ego` records; delegates enumeration/path safety to SongLibrary |
| SdContentModel | Workspace media browser, explicit per-column Qt Model/View roles, path/destination validation, selection, QML-facing import state |
| WavImportQueue | Sequential WAV decoder and batch lifecycle, cancellation, and structured per-file outcomes |
| MediaImportService | Safe WAV/MIDI output transactions and shared SONGS directory preparation |
| WavHeader | Shared, SoX-independent PCM WAV header serialization and duration parsing |
| SoundCore | QML playback facade, playback-target identity, and source/model validation |
| EditorNavigationController | Active playlist/audio-tree context, Tab switching, and routing Up/Down/Space to the focused editor; the audio-tree context delegates to the active MEDIA or SONGS manager |
| SoundPlayer | Decoder, mixer, and audio-output lifecycle |

## Detailed subsystem contracts

- [Workspace lifecycle and ownership](architecture/WORKSPACES.md)
- [Playlist format, paths, and model contracts](architecture/PLAYLISTS.md)
- [Reusable .ego song library](architecture/SONG_LIBRARY.md)
- [Media browsing and import safety](architecture/MEDIA_IMPORT.md)
- Concurrent creation of an import destination between collision checks is theoretically possible but considered unlikely in the sequential, single-instance workflow. No additional no-clobber mechanism is currently justified; see the [media import contract](architecture/MEDIA_IMPORT.md).
- [Audio playback lifecycle](architecture/AUDIO.md)

Update this document when component boundaries or runtime loading change. Put implementation details in the corresponding subsystem document rather than expanding this overview.


## MIDI settings persistence

`MidiSettingsController` is owned by `UiCore` and uses the active workspace directory as the SD-card root. It delegates binary layout, validation, field access, and Program Change value conversion to the pure `MidiSettingsFile` component; the controller retains workspace file I/O, atomic persistence, and user-facing error presentation. It reads the firmware's `ctrl.ego` (32 bytes) and `midi_map.ego` (256 bytes) files directly; no USB settings protocol is assumed.

- `ctrl.ego`: byte 1 is the MIDI channel; bytes 2–11 contain five message-type/value pairs in Play, Pause, Stop, Next song, Previous song order. Byte 0 and bytes 12–31 are preserved.
- `midi_map.ego`: bytes 0–197 contain 99 message-type/value pairs for song numbers 1–99. Bytes 198–255 are preserved.
- Message types are Program Change (0), Control Change (1), and Note (2). The binary channel and Program Change values are zero-based; the UI presents them one-based to match the firmware menu (channels 1–16 and Program Change values 1–128). Control Change and Note values remain 0–127.
- A missing file is represented by the firmware's zero-initialized defaults in memory and is not created until its own Save action. Existing files must have exact lengths and valid defined fields; reserved bytes are retained unchanged.
- Each file is saved independently using a sibling `QSaveFile` with direct-write fallback disabled. A successful save means that file's replacement committed. The two files are intentionally separate transactions, not a cross-file atomic pair.
- The window always shows the compatibility notice for EgoGIG firmware 1.04.01 and newer; it is not gated by firmware discovery.
- The song-mapping editor selects one song (1–99) with an editable spin box and displays only that song's message type/value controls. The selected values are derived from the controller's mapping list.
- A single main-window Save action persists whichever of the two files are dirty. Closing with unsaved edits opens a Save / Discard / Cancel confirmation. Every transition from hidden to visible reloads both files from the active workspace; failed reloads invalidate stale in-memory settings.
