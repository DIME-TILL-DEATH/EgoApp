# EgoApp Architecture

*Architecture baseline verified against `dev` on 2026-11-28; the UiCore QML-facing facade contract and caller map were frozen on 2026-11-30 for T4. Update this document whenever component boundaries, data flow, or public contracts change.*

```mermaid
flowchart TD
 QML[QML UI] --> CORE[UiCore]
 QML --> SOUNDCORE[SoundCore]
 CORE --> COORD[WorkspaceCoordinator]
 CORE --> LOC[LocalizationService]
 LOC --> TR[QTranslator]
 COORD --> SERVICE[PlaylistService]
 COORD --> SD[SdContentModel]
 SERVICE --> REPO[PlaylistRepository]
 SERVICE --> PL[PlaylistModel]
 REPO --> STORAGE[PlaylistStorage]
 PL --> STORAGE
 STORAGE --> EGO[Numbered .ego files]
 SD --> FSM[QFileSystemModel / workspace files]
 SD --> DEC[QAudioDecoder]
 DEC --> WAV[Prepared WAV files]
 SOUNDCORE --> PL
 SOUNDCORE --> PROXY[SdProxyModel]
 SOUNDCORE --> PLAYER[SoundPlayer]
 PLAYER --> DEC1[DecodeStream: Track 1]
 PLAYER --> DEC2[DecodeStream: Track 2]
 DEC1 --> MIX[AudioMixer]
 DEC2 --> MIX
 MIX --> OUT[AudioOutput interface]
 OUT --> SINK[QAudioSink adapter]
 LEGACY[Legacy SoX converter] -. isolated legacy path .-> EGO
```

This is a conceptual diagram, not a complete call graph.

## Source layout
- MainApplication/qml/: QML presentation files compiled into the EgoApp module.
- MainApplication/: C++ entry point, application bridge objects, workspace coordinator, localization service, external-tool launcher/platform adapter, and media model.
- MainApplication/audio/: audio playback module (SoundCore, SoundPlayer, AudioOutput adapter, DecodeStream, and AudioMixer).
- MainApplication/playlists/: playlist feature module (PlaylistService, PlaylistModel, PlaylistRepository, PlaylistStorage, and Song). QML-facing type names and the .ego file format remain unchanged.
- MainApplication/icons/, translations/, and docs/: runtime resources; their resource paths remain unchanged.

## QML module and runtime loading
CMake registers QML sources from MainApplication/qml/ and assigns each source its basename through QT_RESOURCE_ALIAS. This preserves public QML type names and the AppGlobals singleton. The QML module's C++ SOURCES list is intentionally limited to the five QML-registered types: UiCore, SoundCore, SdContentModel, PlaylistModel, and SoundPlayer. Their headers stay in qt_add_qml_module() so Qt processes QML_ELEMENT/QML_SINGLETON metadata and generates type-registration code. Their implementation files, all other application headers/implementations, and generated RCC sources are attached to the same executable with target_sources(); no separate application libraries are introduced by this source-organization boundary. The MainApplication/playlists/ and MainApplication/audio/ directories remain private include paths because Qt's generated registration source includes registered headers by basename and the registered headers include neighboring module headers. Runtime loading remains QQmlApplicationEngine::loadFromModule("EgoApp", "Main"); the application does not load QML from a source-tree filesystem path.

SoundCore publishes the selected playback metadata before starting asynchronous decoding. This ensures an immediate decoder failure can clear the metadata rather than racing ahead of its assignment.

### UiCore workspace transition contract (T4.2)

- Initialization has two externally meaningful states: not initialized (including any failed/retryable attempt) and ready. A failed attempt must not set the idempotence flag, publish `workspaceChanged`, or leave either collaborator configured to a partial workspace.
- A saved workspace path that is lexically unsafe falls back to the default workspace as before. A safe saved path that is missing, is not a directory, or is unreadable fails initialization explicitly; it is not silently replaced with a different workspace.
- Default-workspace creation is checked. The resulting path must be a safe, existing, readable directory before playlist discovery or model publication. A failed creation/validation can be retried by calling `initialize()` again.
- A user-selected workspace is never implicitly created. It must be a safe, existing, readable directory.
- Switching order: `WorkspaceCoordinator` validates the selected root → prepares a complete PlaylistService snapshot without mutating active models → writes and syncs the new preference → commits the prepared PlaylistService snapshot → sets the SdContentModel root. UiCore then resets playlist selection and publishes load diagnostics/`workspaceChanged()`. All fallible validation/loading is completed before persistence; after a successful settings sync, collaborator commits are in-memory operations with no expected failure.
- If preparation fails, neither settings nor collaborators are changed. If settings sync fails, WorkspaceCoordinator restores the previous preference and neither collaborator is changed. Only after both stages succeed are the prepared playlist snapshot and SD root applied.
- `workspaceChanged()` is emitted only after both collaborators have accepted the new workspace. The public QML `setWorkspace(QUrl)` signature remains unchanged; failures are reported through `errorOccured(QString)`.
- QSettings sync failure is reported. If the follow-up sync that restores the previous preference also fails, the error explicitly says restoration could not be confirmed; the application does not claim that persistence is healthy.
- This contract prevents detected preparation/persistence failures from leaving a mixed active workspace. It does not claim crash-atomicity across the settings store and two in-memory Qt models, nor does it restore an in-flight WAV import after a successfully committed workspace switch (SdContentModel intentionally cancels that import).



### Filesystem change observation and playlist media validity

`PlaylistModel` calculates missing-media and MIDI-existence roles from the active workspace, but a filesystem change does not automatically cause QML delegates to re-read those roles. `PlaylistService` owns a workspace-scoped `QFileSystemWatcher`: it watches the workspace root plus all current directories beneath `SONGS`, debounces directory notifications, re-scans the tree to add watches for newly created nested directories and remove stale watches, and refreshes the media-validity roles on every open playlist model. If the platform refuses one or more directory watches, a 2-second fallback reconciliation retries watch registration and refreshes validity.

App-owned deletion is handled separately and synchronously. After `SdContentModel` successfully removes a media item, it emits `mediaFilesystemChanged`; `UiCore` forwards that event to `PlaylistService::refreshMediaValidity()`. Do not rely on asynchronous watcher notifications for operations initiated by the application. Workspace commits remove old directory watches before registering the new workspace, so events from a previous workspace cannot be applied to its replacement. `.ego` paths remain workspace-rooted and playlist records are not modified by a missing-media transition.

Automated coverage includes external deletion/restoration of a media file in a nested `SONGS` directory and immediate playlist refresh after an app-owned delete. Workspace-switch watcher isolation and fallback behavior remain additional owner-side manual checks.

### C++ ownership and pointer policy

Choose the type that expresses the lifetime relationship:

- `std::unique_ptr<T>` owns an object whose lifetime is controlled by the containing class. PlaylistService owns its parentless PlaylistModel instances this way; DecodeStream owns its temporary PCM spool this way.
- `T&` represents a mandatory borrowed dependency. UiCore's injected settings store and workspace filesystem must outlive UiCore; they are references, not nullable observer pointers. Its default constructor owns production adapters before binding those references.
- `QPointer<T>` observes a QObject that may be destroyed independently or via deferred deletion. This applies to UiCore's selected PlaylistModel and DecodeStream's decoder/source handles.
- Raw `T*` remains acceptable for short-lived non-owning parameters and return values where Qt/QML APIs require it. Do not retain such pointers in long-lived fields or owning containers without a documented reason.
- Do not combine QObject parent ownership with a second manual/RAII owner for the same object. PlaylistService-created models have no QObject parent because its unique_ptr container is their sole owner.

### UiCore dependency seams and default adapters

`UiCoreSettingsStore` and `UiCoreWorkspaceFileSystem` are narrow contracts that let UiCore and WorkspaceCoordinator tests inject fakes instead of touching real settings and the host filesystem. They are not intended as a general plugin or runtime factory architecture.

The production Qt implementations (`QSettingsStore` and `QtWorkspaceFileSystem`) live in `uicoredependencies.cpp` and remain private to that translation unit. `uicoredependencies_p.h` declares two private creation functions used only by UiCore's default QML constructor to own those adapters. This small factory seam is composition glue required to keep the implementations out of `uicore.cpp`; tests inject fake implementations through the test constructors and never call the factories. No user-facing workflow or public QML contract depends on them.


## Responsibility areas
- QML: presentation and lightweight coordination.
- UiCore: QML-facing application facade and composition root. Its constructor wires `SdContentModel` and `PlaylistService` error/load signals to the QML-facing signals and constructs WorkspaceCoordinator from the settings/filesystem contracts and both collaborators. `Main.qml` calls `initialize()` from `Component.onCompleted`; UiCore delegates workspace setup/switching, selects the first playlist after successful operations, and applies the saved language. It exposes playlist selection and operations, workspace selection, playlist checks, language selection, and delegates manual/converter launch to ExternalToolLauncher. It retains no duplicate workspace path or startup policy. The normal QML constructor owns the production `QSettings`/Qt-filesystem adapters created through private composition functions; test constructors borrow injected implementations directly, which must outlive UiCore. Those functions are test-seam composition glue, not a general-purpose runtime factory API. UiCore translates coordinator results into the established QML error and notification contract and forwards external-launch failures through `errorOccured`.
- ExternalToolLauncher: non-QML service that resolves manual document names/languages, selects platform-specific resource and executable paths, stages mobile documents, and requests detached process or OS file opening through an injected `ExternalToolPlatform`. It returns a structured success/error result and never emits QML signals. The Qt adapter uses `QSaveFile` for replacement-safe document staging and checks copy/open/process results. Linux Evince is started with `LD_LIBRARY_PATH` removed; Linux `IrConverter` is now actually launched. The Android Java helper has a void JNI contract, so the adapter can detect pending JNI exceptions but cannot verify that an external viewer ultimately displayed the PDF.
- WorkspaceCoordinator: non-QML application service that owns retryable workspace initialization, safe-root/default-directory policy, and two-phase switching. It coordinates the `UiCoreSettingsStore`, `UiCoreWorkspaceFileSystem`, PlaylistService, and SdContentModel through explicit constructor references. It returns a result containing success/error/load diagnostics; UiCore remains responsible for playlist selection and QML-facing signal order. It does not duplicate the active workspace path, which remains owned by PlaylistService.
- PlaylistService: coordinates playlist discovery, creation/removal, model construction, and model lifetimes for the active workspace. It also owns recursive workspace-scoped media directory watches and refreshes missing-media/MIDI-existence roles after external changes or explicit app-owned deletion notifications. It is the sole `std::unique_ptr` owner of its parentless PlaylistModel instances; APIs returning `PlaylistModel*`/`QList<PlaylistModel*>` expose temporary non-owning views only. It also validates an individual playlist by its stable relative path, loading song records through PlaylistRepository/PlaylistStorage and resolving media paths against its workspace root; validation does not inspect PlaylistModel roles or indexes. It is independent of QML and exposes the playlist models to UiCore.
- PlaylistRepository: recursively discovers playlist directories and safely creates/removes slash-separated relative paths under PLAYLIST/. It returns plain PlaylistData records and has no QML or Qt item-model dependency.
- PlaylistStorage: reads and writes numbered .ego files and preserves their existing two-line format (including the optional > marker). The .ego format is immutable for this work.
- PlaylistModel: one playlist’s song state and Qt Model/View contracts. It delegates persistence to PlaylistStorage and does not implement file-format parsing or filesystem discovery. It receives the workspace root explicitly so media links resolve correctly regardless of playlist nesting depth. It also exposes a structural `corrupted` state derived only from `.ego` load, filename, and numbering errors; missing WAV/media files do not set this state. Corrupted playlists are read-only at every model mutation entry point and cannot be played; QML warns on selection and visually dims the selector entry and editor controls.
- SdContentModel: QML-facing workspace media browser built on `QFileSystemModel`, exposing `SdProxyModel`. It owns workspace-rooted browsing, selection/filter state, folder and deletion operations, index/path validation, and QML notifications. A successful media delete emits `mediaFilesystemChanged` so open playlists are refreshed synchronously. `m_workspacePath` is authoritative for filesystem safety checks and is kept separately from `QFileSystemModel::rootPath()`; persistent indexes may remain technically valid after a root change, so operations validate resolved path ownership. Raw stale `QModelIndex` values must not be retained or dereferenced after model changes. The model also currently orchestrates MIDI copying and asynchronous WAV/MP3 preparation; those paths use same-directory `QSaveFile` transactions, preserve sources and previous destinations on failure, and report errors while continuing independent batch items. Workspace changes cancel the active WAV item and discard pending items. `sdcontentmodel_tests` passed 30 cases on Ubuntu/macOS and the complete four-target CTest matrix passed on Windows in [CI run 46415314595](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/46415314595). Six symlink-specific tests are conditionally skipped on Windows when directory-symlink creation is unavailable. T3 is complete. A future `MediaImportService` extraction is a medium-priority candidate, not part of the current UiCore work; see the T3 audit below.
- Audio module (MainApplication/audio/): SoundCore is the QML-facing playback facade; it validates playlist and SD-content playback requests against the exact supplied model indexes, resolves media paths, tracks source-model/row identity for PlayPause, persists playback settings, exposes generic and source-specific playback state, and clears selected-track metadata after natural completion or terminal playback errors (including audio-output failures); natural completion resets both per-track duration signals as well as the combined duration. It depends on playlist/SD models only at the application integration boundary. SoundPlayer owns playback lifecycle, two DecodeStream instances, AudioMixer, and an AudioOutput interface; the production QAudioSinkOutput adapter wraps QAudioSink, while tests inject a fake output to exercise lifecycle behavior without a physical device; DecodeStream decodes one source and spools PCM to a temporary file; AudioMixer mixes PCM independently of the physical output device.
- SoundCore: validates playlist playback requests and resolves stored media paths through the PlaylistModel's workspace-rooted resolver; it resets QML-facing position/duration before invoking `SoundPlayer::play()` so a duration notification emitted during startup is not overwritten; it rejects corrupted playlists and missing/non-file tracks and exposes generic playback state plus separate `egoPlaybackActive` and `sdPlaybackActive` properties so only the active source panel displays Pause. SoundPlayer: coordinates decoder streams, the audio mixer, and QAudioSink state transitions. DecodeStream: decodes one source file; the decoder owns its source QFile, while QPointer fields observe both QObject lifetimes across deferred deletion. DecodeStream owns its temporary PCM spool through std::unique_ptr and reports data arrival, successful completion, duration, and errors. It uses unbuffered QIODevice reads so the temporary-file cursor remains the authoritative consumed position; seek targets may lie beyond the currently decoded extent, while newly decoded PCM is appended without disturbing that target. Duration is derived from decoded PCM size and output format, with decoder-reported duration used when it is larger, so WAV metadata is not required. Each decoder instance is scoped to one playback session; closing invalidates the session before stopping and retiring the decoder so late signals cannot affect a subsequent source. PCM spool growth is capped at one hour per track (44.1 kHz, stereo, signed 16-bit; about 606 MiB). Decoder errors terminate the stream as failures and are not reported as successful completion. Its spool access is mutex-protected because decoder writes and audio-output reads may occur on different threads. AudioMixer: reads and mixes PCM from zero, one, or two streams, applies channel/volume/mute settings, and reports the consumed playback position; it has no audio-device dependency. If either source returns a partial read, it restores both source cursors and leaves the reported position unchanged. Track gains are clamped to 0–1, and non-finite values are treated as zero. Seeking is transactional across active streams: a failed seek restores previous stream positions and leaves the reported mixer position unchanged.
- Audio import: the current primary preparation path uses Qt Multimedia (`QAudioDecoder`) under SdContentModel; SoX is not the primary path.
- SoX: isolated legacy component, not the primary audio path; do not modify third-party internals.

## SdContentModel audit (T3 — complete)

The QML call path is direct for media operations: `Main.qml` and `SdContentEditor.qml` use the exposed SdContentModel for filtering, selection, folder/file operations, import, and decode progress. UiCore supplies the selected workspace in `initialize()` / `setWorkspace()`; SoundCore consumes the SD proxy model at the playback boundary.

### Confirmed findings and resulting contracts

- The proxy exposes only an actual directory named exactly `SONGS` at the workspace root. Foreign proxy indexes are rejected before mapping; successful deletion does not emit `dataChanged` for the removed row.
- `m_workspacePath` is the authoritative selected workspace for filesystem safety checks, independent of `QFileSystemModel::rootPath()`. Missing/unset workspaces are rejected rather than falling back to the process working directory. Persistent indexes may survive a root change; operations validate their resolved path against the active workspace. Raw stale `QModelIndex` values must not be retained or dereferenced.
- Folder creation validates a single path component, resolves empty selection to SONGS and file selection to its parent, and checks canonical containment. Deletion and import require a real SONGS directory beneath the canonical workspace and reject symlink components and out-of-tree targets.
- MIDI files are copied independently through same-directory `QSaveFile` transactions. Source open/read, output open/write, collision, and commit failures cancel the temporary output; the source and any previous destination remain intact.
- WAV/MP3 preparation is sequential and transactional. PCM writes, RIFF alignment/size, final header, flush, and commit are checked. Decoder/output failures cancel the current temporary file and advance the queue. Workspace changes cancel the active item, discard pending items, and emit the terminal completion signal.
- `addContent()` processes MIDI before the WAV queue. Batch partial success is intentional: successful MIDI copies and completed WAV items remain committed when a later item fails; errors are reported and processing continues. A workspace change cancels the active WAV item and drops remaining WAV work.
- The model rejects overlapping import batches while a WAV batch or decoder stop is active.

### Verification

The three-platform Debug CI matrix in [run 46415314595](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/46415314595) passed all four Qt Test targets on Ubuntu 22.04 / Qt 6.12.1, macOS 15 Intel / Qt 6.7.3, and Windows Server 2022 / Qt 6.12.1. `sdcontentmodel_tests` reported 30 passed, 0 failed, 0 skipped on Ubuntu and macOS; Windows CTest passed all four targets. Six symlink-specific cases are conditionally skipped on Windows when directory-symlink creation is unavailable. The matrix verifies the injected MIDI source-read failure after a successful 64 KiB block, MIDI/WAV partial writes and commit failures, decoder failure, workspace cancellation, mixed-batch partial success, and source/destination preservation.

Injected writer failures provide deterministic coverage for output-write/commit failures relevant to low-space conditions, but they do not emulate a physical filesystem returning ENOSPC. Physical SD removal/mount loss requires device-level manual validation. A mount-point directory can remain present after the underlying device is removed, so `QFileInfo::isDir()` alone does not establish media health.

### Responsibility boundary and future extraction

Keep `SdContentModel` as the QML-facing filesystem/model facade: workspace-rooted `QFileSystemModel`, `SdProxyModel`, selection/filter state, index validation, folder/deletion operations, and QML notifications. The model currently also orchestrates MIDI copying and asynchronous WAV decoding.

A separate `MediaImportService` is the medium-priority extraction candidate. If pursued later, migrate in stages: (1) define and unit-test per-file and batch result/cancellation contracts; (2) move MIDI copy and transactional output; (3) move WAV queue/decoder orchestration; (4) leave SdContentModel delegating while preserving the existing QML API and signal behavior. T4 is complete; pursue this only as a separately prioritized workstream, with its own acceptance criteria and tests.

## UiCore boundary audit (T4 — final assessment)

This section preserves the initial source-level findings and records the completed T4 ownership boundaries. The final assessment is based on `MainApplication/uicore.h/.cpp`, all current QML callers, the extracted services, the `uicore_tests` target, and the three-platform CI run for PR #18. It is not a claim of runtime validation on minimum OS versions or mobile devices.

### QML-facing contract and callers

The contract below is taken from `MainApplication/uicore.h` and checked against the compiled QML source files. Names and signatures are compatibility-sensitive; existing misspellings are intentional API spellings until a separately versioned/deprecated replacement is designed.

#### Properties

| QML property | C++ declaration | Caller / purpose | Observable notification |
|---|---|---|---|
| `sdContentModel` | `SdContentModel* sdContentModel READ sdContentModel CONSTANT` | `Main.qml`, `SdContentEditor.qml`, `PlaylistEditor.qml`: media browser/import and track assignment | Constant object identity; its own signals/properties report changes |
| `currentPlaylist` | `PlaylistModel* currentPlaylist READ currentPlaylist NOTIFY currentPlaylistChanged FINAL` | `PlaylistEditor.qml`: selected playlist model | `currentPlaylistChanged` is emitted only when the selected index or model instance changes; UiCore stores a `QPointer`, which becomes null when PlaylistService destroys/rebuilds its models |
| `avaliablePlaylists` | `QStringList avaliablePlaylists READ avaliablePlaylists NOTIFY workspaceChanged FINAL` | `PlaylistEditor.qml`: playlist selector model | `workspaceChanged` after workspace or playlist-list mutation |
| `workspacePath` | `QString workspacePath READ workspacePath NOTIFY workspaceChanged FINAL` | `Main.qml`: selected workspace display | `workspaceChanged` after initialization/switch and successful playlist create/remove |
| `currentPlaylistIndex` | `int currentPlaylistIndex READ currentPlaylistIndex WRITE setCurrentPlaylistIndex NOTIFY currentPlaylistIndexChanged FINAL` | `PlaylistEditor.qml`: selector index | `currentPlaylistIndexChanged` is emitted only when the selected index or model instance changes; empty list maps the index to `-1` |
| `appLanguageCode` | `QString appLanguageCode READ appLanguageCode NOTIFY translatorChanged` | `MainMenu.qml`: language menu checked state | `translatorChanged(languageCode)` only when a catalog is successfully loaded/installed |

#### Invokable and callable methods

| Method | C++ signature | QML caller | Current behavior |
|---|---|---|---|
| `initialize` | `Q_INVOKABLE void initialize()` | `Main.qml`, `Component.onCompleted` | Delegates retryable initialization/default-workspace policy to WorkspaceCoordinator; translates the result to selection, language, diagnostics, and `workspaceChanged` notifications |
| `setWorkspace` | `Q_INVOKABLE void setWorkspace(QUrl workspaceFolderPath)` | `Main.qml`, workspace `FolderDialog` | Delegates validation, persistence, and coordinated switching to WorkspaceCoordinator; on success resets selection and publishes diagnostics/`workspaceChanged`; failure emits `errorOccured` |
| `addPlaylist` | `Q_INVOKABLE void addPlaylist(QString playlistPath)` | `PlaylistEditor.qml`, create dialog | Delegates creation/model reload to PlaylistService; on success publishes `workspaceChanged`, then selects the created playlist. The borrowed selection pointer is automatically nulled when the old model is destroyed |
| `deletePlaylist` | `Q_INVOKABLE void deletePlaylist(quint16 index)` | `PlaylistEditor.qml`, delete action | Resolves the selected relative path, delegates removal/model reload to PlaylistService, publishes `workspaceChanged`, then selects index 0; a failed removal preserves the active model/selection |
| `checkPlaylist` | `Q_INVOKABLE void checkPlaylist(const QString &playlistPath)` | `PlaylistEditor.qml`, check action | Synchronously emits `checkingPlaylistsFinished(results)` with PlaylistService validation output |
| `setLanguage` | `Q_INVOKABLE void setLanguage(QString languageCode)` | `MainMenu.qml`, language actions | Delegates to LocalizationService; failed changes emit `errorOccured` and preserve the previous translator/preference; success retranslates and emits `translatorChanged` once |
| `openManualExternally` | `Q_INVOKABLE void openManualExternally(QString fileName)` | `MainMenu.qml`, manual action | Delegates language selection, resource staging, and platform opening to ExternalToolLauncher; failures emit `errorOccured` |
| `runWavConvertor` | `Q_INVOKABLE void runWavConvertor()` | `MainMenu.qml`, converter action | Delegates executable selection and detached launch to ExternalToolLauncher; unsupported platforms and launch failures emit `errorOccured` |

`sdContentModel()`, `workspacePath()`, `avaliablePlaylists()`, `currentPlaylist()`, `currentPlaylistIndex()`, and `appLanguageCode()` are C++ getters (not invokable methods). The selected `PlaylistModel` is intentionally exposed for direct model operations from QML; `PlaylistEditor.qml` also invokes its model methods and reads its roles. `SoundCore` remains a separate playback facade.

#### LocalizationService contract (T4.4)

`LocalizationService` is a non-QML application service owned by UiCore. It owns supported-language resolution, catalog loading, the active translator lifetime, translator installation/removal, and persistence of the resolved language preference. The production translator adapter wraps `QTranslator`; tests inject a factory and a locale resolver.

A language change is transactional:
1. Validate/resolve the requested language. Manual codes are `en` and `ru`; `autoselect` resolves the system locale to one of those codes and falls back to `en`.
2. Load a separate candidate translator. A missing or corrupt catalog leaves the active translator untouched. A valid empty source-language catalog (English) is accepted as a no-op because the source strings are already English.
3. Install a non-empty candidate while the previous translator remains installed; an empty catalog is activated without registering an empty QTranslator.
4. Persist the resolved language code. If synchronization fails, restore the previous preference and remove the candidate; do not remove the previous translator.
5. After persistence succeeds, remove the previous translator and make the candidate active.
6. UiCore emits `errorOccured` on failure. On a successful change it calls `QQmlEngine::retranslate()` once (when an engine exists) and emits `translatorChanged(resolvedLanguageCode)` once. Repeating the already active language is a no-op.

The QML-facing property, invokable, and signal names/signatures remain unchanged. The signal argument is now consistently the resolved language code for both manual and automatic selection.

### Signals and ordering

| Signal | Current emission/consumer contract |
|---|---|
| `workspaceChanged()` | Emitted after successful `initialize()` and `setWorkspace()`; after successful playlist create/remove it is emitted before the subsequent current-playlist selection signals. QPointer guarantees that a destroyed selected model is already exposed as null during this notification |
| `errorOccured(QString)` | Relays `SdContentModel` and `PlaylistService` errors and UiCore-forwarded failures from WorkspaceCoordinator, LocalizationService, and ExternalToolLauncher; consumed by `Main.qml` |
| `currentPlaylistChanged()` | Emitted before `currentPlaylistIndexChanged()` when the selected index or model instance changes; repeated selection of the same model is a no-op |
| `currentPlaylistIndexChanged()` | Emitted after `currentPlaylistChanged()` when the selected index or model instance changes |
| `checkingPlaylistsFinished(QStringList)` | Emitted synchronously by `checkPlaylist()`; consumed by `CheckResultWindow.qml` |
| `playlistLoadIssuesFound(const QStringList &)` | Directly forwards PlaylistService load diagnostics; consumed by `CheckResultWindow.qml` |
| `translatorChanged(QString)` | Emitted once after a successful language/preference change; always carries the resolved supported language code (`en` or `ru`), including autoselect |

#### Compatibility decisions for T4

- Preserve all current QML property, method, and signal names/signatures during extraction, including `avaliablePlaylists`, `runWavConvertor`, and `errorOccured`. Renaming can be considered separately with an explicit compatibility/deprecation path.
- Preserve successful-path notification ordering unless a documented regression test demonstrates that QML depends on a different contract. In particular: playlist create/remove emits `workspaceChanged` before playlist-selection notifications; the selection setter emits `currentPlaylistChanged` before `currentPlaylistIndexChanged`.
- Empty-playlist index `-1` and the direct exposure of UI-facing model pointers are intentional QML contracts. Repeated notifications for an unchanged selection are not useful and are suppressed; regression tests cover this behavior.
- Failure handling is not frozen as a requirement to retain defects. T4 may intentionally change failure semantics where the current API silently loses state or ignores errors, but must preserve the QML surface or introduce any necessary extension deliberately and cover it with tests.
- The T4.0 baseline set the initialization flag before setup succeeded. T4.2/PR #14 makes setup retryable and reports failures through `errorOccured`; T4.3/PR #15 extracts the policy into WorkspaceCoordinator.
- T4.0 contract inventory and facade regression tests are complete (PR #12). T4.1 established `uicore_tests` and settings/filesystem seams. T4.4 and T4.5 have extracted localization and external-launch policy behind tested services. T4.6 completes the facade audit, including QPointer-based selected-model lifetime tracking and notification regression coverage.


### Responsibility map

| Responsibility | Current owner | Boundary assessment |
|---|---|---|
| QML API, collaborator wiring, selected-playlist pointer/index | UiCore | Appropriate facade/composition-root responsibility |
| Playlist discovery, create/remove, model construction, validation | PlaylistService + repository/storage | Already extracted; keep domain logic out of UiCore |
| Filesystem tree, selection/filter state, media import/decode | SdContentModel | T3 audit is complete; keep the UI-facing browser/import contract here unless a separately scoped MediaImportService extraction is justified |
| Workspace path policy, default path creation, persistence, collaborator switching | WorkspaceCoordinator | Extracted in T4.3; UiCore translates results and preserves QML notification order |
| Language preference, language resolution, QTranslator lifecycle | LocalizationService | Extracted in T4.4; UiCore retains error forwarding and QML retranslation/notification |
| Manual document resolution/opening and legacy converter launch | ExternalToolLauncher + ExternalToolPlatform | Extracted in T4.5; UiCore forwards structured failures through `errorOccured` |
| Playback and playback settings | SoundCore | Separate facade; do not merge into UiCore |

### Initial findings and risks

1. **Workspace initialization failure semantics (addressed in T4.2).** The initial audit found that `initialize()` set `m_initialized` before setup and ignored default-directory creation failure. PR #14 checks creation and root validation, reports failure, and sets the flag only after both collaborators are configured. Failed initialization can be retried.
2. **Workspace switching transaction (addressed in T4.2, with a documented limit).** The initial audit found that `setWorkspace()` mutated collaborators without checking persistence or repository loading. PR #14 validates an existing readable root, checks settings sync, restores the prior preference on failure, and makes PlaylistService retain its old models if candidate loading fails. The public QML method remains `void` and reports errors through `errorOccured`. Validation still does not prove physical mount health or crash-atomicity across settings and in-memory models.
3. **Localization transaction (addressed in T4.4).** LocalizationService prepares and installs a candidate translator while the previous translator remains installed, then persists the resolved language code. Catalog/install/persistence failures preserve the previous active translator; persistence failure also restores the previous preference. UiCore forwards errors and performs one retranslate/notification after success. Autoselect resolves to the supported locale code (`en`/`ru`, with English fallback).
4. **External launch/copy outcomes (resolved in T4.5).** ExternalToolLauncher now owns platform selection, resource staging, file opening, and detached process startup behind an injectable platform contract. Copy/open/start failures return structured errors that UiCore forwards through `errorOccured`; Linux starts `IrConverter` and launches Evince without the application `LD_LIBRARY_PATH`.
5. **UiCore test coverage (completed in T4).** PR #12 added `uicore_tests`; PRs #14–#18 cover workspace coordination, localization, external launching, playlist lifecycle/selection, notification ordering, and failure forwarding. All five CTest targets passed on Ubuntu 22.04, Windows Server 2022, and macOS 15 Intel in [CI run 46465750778](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/46465750778); `uicore_tests` reported 35 passing cases on Ubuntu.

These findings were source-confirmed at the initial audit. T4.2–T4.6 have addressed the identified UiCore ownership and regression-coverage gaps. They are not evidence of a reproduced user-data-loss incident or a validated runtime failure on every platform.

### Final T4.6 assessment — retain UiCore as the QML facade

**Decision: keep UiCore. Do not expose the internal application services directly to QML.**

UiCore is intentionally both the QML-facing application facade and the composition root. It is not a pass-through wrapper for every C++ method: its public surface is the stable application contract used by QML, while its private collaborators own implementation policy.

The current split is appropriate:

- **UiCore** owns the application-level QML contract, collaborator wiring, selected-playlist state, and high-level workflows that span services. It converts service results into the established QML signals and keeps notification order deterministic.
- **WorkspaceCoordinator** owns workspace validation, default-path policy, persistence, and the transactional switch across PlaylistService and SdContentModel.
- **PlaylistService** owns playlist discovery, create/remove, model construction/lifetimes, and validation.
- **LocalizationService** owns language resolution, catalog/translator lifetime, and preference persistence. UiCore only triggers QML retranslation and publishes the resulting language notification.
- **ExternalToolLauncher** owns manual staging/opening and converter process selection. UiCore only forwards failures.
- **SdContentModel**, **PlaylistModel**, and **SoundCore** are deliberately exposed to QML because they are UI-facing model/playback abstractions. QML uses their model roles, properties, and operations as part of the presentation layer.

This means the app already uses direct QML access where it is a good fit: `PlaylistEditor.qml` operates on the selected `PlaylistModel`; the media browser operates on `SdContentModel`; playback UI talks to `SoundCore`. These objects are the UI boundary themselves. In contrast, exposing `PlaylistService`, `WorkspaceCoordinator`, `LocalizationService`, or `ExternalToolLauncher` would make QML aware of application-service internals and encourage multi-service orchestration, persistence ordering, rollback, and platform policy in JavaScript. That would move complexity into a less testable layer rather than remove it.

The remaining UiCore methods are not redundant wrappers: they either preserve a stable QML API, coordinate multiple collaborators, select the current playlist, or translate service outcomes into QML notifications. The selected model is stored as `QPointer<PlaylistModel>` because PlaylistService owns and rebuilds those models; this prevents a dangling pointer from being observed during load/workspace notifications. Re-selecting the same index and model does not emit redundant property notifications.

**Do not split UiCore further now.** If the QML-facing application API grows substantially, consider grouping it into explicit child controllers (for example workspace, playlist commands, and application settings) while retaining one composition root. Do not expose internal services merely to remove short forwarding methods. Keep QML responsible for presentation and UI-level model interaction; keep transactions, domain policy, filesystem operations, and platform effects in C++.

`SoundCore` remains a separate playback facade. T5 should verify the assembled QML-engine/application boundary and real collaborator wiring; it should not duplicate the service-level tests completed in T4.

Use TDD for future behavior changes. Keep this boundary decision under review only when concrete new QML use cases make the current facade unwieldy.

## PlaylistModel Qt Model/View contract
- PlaylistModel is a flat list: `rowCount(parent)` returns zero for a valid parent index.
- `moveSong(from, to)` accepts final row indexes. Internally it translates the target into Qt's `moveRows()` destination-child insertion position, which may equal the pre-move row count when moving an item to the end. `moveRows()` rejects overlapping/no-op destinations and uses Qt's required pre-removal destination-child semantics.
- Updates to one song emit `dataChanged()` with the exact affected roles: PlayNext changes only PlayNextRole; track-link changes notify the path, name, missing-state and (for track 1) MIDI-existence roles.
- `insertRows()` rejects positions outside `[0, rowCount()]` and counts that exceed the representable row range; `removeRows()` checks the requested count against the rows remaining after the starting position, avoiding overflow in `position + count`.
- Every song mutation entry point (`insertRows()`, `removeRows()`, `moveSong()`/`moveRows()`, `setLink()`, and `setPlayNext()`) rejects a corrupted playlist before preparing changes; persistence retains a final defensive guard. `setLink()` and `setPlayNext()` return success, and reject indexes belonging to another model. The unused public `refreshModel()` mutation escape hatch is removed. `moveSong()` returns whether the persistent source-model move succeeded. The QML drag proxy reverts its optimistic visual reorder on failure, and song insertion/removal changes the selection only after a successful model operation.

## Nested playlist directories
A playlist's stable identifier is its path relative to PLAYLIST/, not its basename. For example, Collections/Rock and Live/Rock are distinct playlists even though both have the display name Rock. The backend exposes every directory below PLAYLIST/ as a playlist; directories can contain both their own numbered .ego files and child directories. Existing top-level directories continue to use their existing names as identifiers.

Repository operations reject traversal and symbolic-link components and verify canonical path containment before recursively deleting a playlist directory. Removing a parent directory removes its complete nested subtree. Playlist directory nesting does not change the location, naming, content, or serialization of .ego files.

## Invariants
1. Failed operations must not destroy user source data.
2. Do not truncate an existing .ego file before its replacement is ready; writes use QSaveFile.
3. Propagate file errors and do not report stale-file cleanup failure as success.
4. Keep model data and signals consistent.
5. Keep complex file operations and playlist validation out of QML and Qt item models.
6. Make async-object and temporary-file lifetimes explicit. Decoder starvation while a source is still decoding is not end-of-stream; output starts or resumes when decoded data arrives and playback finishes only after every active decoder has finished, its buffered PCM has drained, and QAudioSink has drained its output queue.
7. Keep audio mixing independent from the physical audio output so it can be tested without an audio device.
8. Never change the existing .ego format when implementing playlist features.

## File operations and recovery
Individual .ego changes use QSaveFile. PlaylistStorage compares old and proposed records and writes only files whose numbered filename or serialized content changed. Multi-file updates first copy every affected existing .ego file into a temporary directory outside PLAYLIST, then replace/create changed records and remove obsolete records. If a write or removal fails, the storage layer attempts to restore every affected file; the reported error distinguishes successful restoration from incomplete restoration and advises checking the SD card. If restoration is incomplete, the temporary backup is deliberately retained and its path is included in the error message for manual recovery. This is rollback after a detected filesystem error, not crash-atomicity: abrupt power loss or process termination during a batch can still leave an intermediate state. Single-record changes do not create a backup directory.

## Errors and tests

CMake test targets are isolated in `MainApplication/tests/CMakeLists.txt`. The root `BUILD_TESTING` option defaults to `OFF`; normal application builds therefore do not create or build test executables. Configure a dedicated test build with `-DBUILD_TESTING=ON`. CI explicitly enables this option for its Debug test matrix and disables it for Release application builds.
Test file-open/read/write/commit failures, malformed and duplicate .ego filenames, out-of-range numbers, invalid UTF-8, incomplete records, stale-file removal failures, empty playlists, numeric file ordering, model index boundaries, reorder boundaries, and cancellation. Nested repository tests should cover recursive discovery, duplicate basenames at different depths, old top-level paths, invalid traversal, symlink rejection, and nested create/remove behavior. Automated playlist tests for storage, repository, service, and Qt Model/View contracts are implemented with Qt Test in `MainApplication/tests/playlist_tests.cpp`. They cover flat parent handling, row boundaries, single-row reorder behavior, and dataChanged role lists; see the test instructions below.

## Audio lifecycle limits and tests
PCM spool files are capped at one hour per track at the fixed 44.1 kHz, stereo, signed 16-bit output format (635,040,000 bytes, approximately 606 MiB). The append check rejects negative or over-limit sizes without arithmetic overflow; closing a DecodeStream removes its temporary spool. Each DecodeStream creates a decoder for one playback session and invalidates that session before retiring the decoder on close. Successful decoder completion and decoder failure are separate terminal outcomes. A spool append is accepted only after a complete write, successful flush, and successful restoration of the consumer cursor; otherwise decoding fails. Natural playback completion resets both per-track duration signals and the combined duration. `audio_tests` covers the mixer with QBuffer fixtures (including clipping and frame alignment), DecodeStream lifecycle and seek-ahead behavior with generated PCM WAV files, and SoundPlayer state transitions using an injected fake AudioOutput, including invalid mode and Track 2-only playback. `soundcore_tests` covers SoundCore integration with PlaylistModel and SdContentModel proxy indexes, SD selection reset, PlayPause source identity, source switching, QML-facing playback state and position updates after simulated output consumption, invalid playlist requests preserving current playback, explicit stop reset, and metadata cleanup after decoder failure or natural completion without a physical output device. The production QAudioSink adapter and QML automation still require manual platform integration checks. Terminal decoder/output errors are forwarded through SoundCore after clearing the selected-track metadata.

## Remaining architecture work and integration-test boundary

The active sequence is T3 (SdContentModel audit) → T4 (UiCore decomposition) → T5 (cross-component integration tests). T1 architecture baseline, T2 audio-core test protection, and T6 CI/build validation are complete and are no longer active plan items.

### T4 — UiCore decomposition sequence

T4 is a multi-step workstream, not a single extraction. Implementation starts after T3 establishes the SdContentModel workspace/media contract.

1. **T4.0 — Facade contract baseline:** inventory every UiCore property, invokable, signal, initialization behavior, and QML caller; capture observable behavior in regression tests and identify intentional compatibility constraints.
2. **T4.1 — Test infrastructure:** add `uicore_tests` to CMake, CTest, and the three-platform Debug CI matrix. Add narrow injectable seams for settings, workspace/filesystem operations, translator/catalog loading, and process launching. Tests use isolated settings and temporary directories.
3. **T4.2 — Workspace contract:** specify retryable initialization and transactional switching. Validate a safe, existing, readable workspace; prepare a complete PlaylistService snapshot without mutation; stage and sync the selected preference; then commit PlaylistService and SdContentModel and publish UiCore notifications. Preparation failures leave settings and collaborators untouched; settings-sync failures restore the prior preference and leave collaborators untouched. Initialization failures remain retryable.
4. **T4.3 — WorkspaceCoordinator:** extract startup/default-workspace policy and switching orchestration. Keep media operations in SdContentModel and playlist lifecycle/path ownership in PlaylistService. UiCore delegates and publishes success only after the switch commits.
5. **T4.4 — LocalizationService:** test valid/invalid/missing catalogs, autoselect, persistence failure, and previous-translator preservation. Extract catalog resolution and translator lifecycle; preserve UiCore's existing QML API and ensure successful language changes retranslate/notify exactly once.
6. **T4.5 — ExternalToolLauncher:** test platform command/argument/path selection, resource-copy errors, and process-start errors through an injected platform adapter. Extract manual/document and converter launching; check every staging/open/launch result and start the Linux `IrConverter` process.
7. **T4.6 — Facade closure:** remove extracted policy from UiCore; retain QML properties, invokables, signals, collaborator wiring, and high-level coordination. Complete facade regression tests, run all test targets across CI, and document final ownership/dependencies.

Each substep has a concrete deliverable and exit criteria in `HANDOFF.md`. Follow TDD within each behavior change: failing test → minimal implementation → focused suite → regression suite. Group commits by logical work, not individual checklist items.

### T4 / T5 test boundary

T4 owns service unit tests, UiCore facade tests, initialization/idempotence, failure semantics, and direct service-to-collaborator contracts. Inject settings, filesystem, catalog, and process-launch dependencies; never rely on user settings or launch desktop applications in CI.

The T4 tests are split by responsibility into `uicore_tests`, `workspacecoordinator_tests`, `localizationservice_tests`, and `externaltoollauncher_tests`. Reusable fake implementations are kept in `MainApplication/tests/support/`; each executable remains a focused unit-test suite. Reserve `MainApplication/tests/integration/` for T5 cross-component tests rather than mixing them into these suites.

The first T5 target, `workspace_application_integration_tests`, lives under `MainApplication/tests/integration/` and exercises UiCore with production settings/filesystem adapters and real workspace, PlaylistService, and SdContentModel collaborators. Keep this assembled-flow coverage separate from the focused T3/T4 unit suites.

T5 owns integration tests across assembled components, not duplicates of T3/T4 tests:
- **QML engine ↔ UiCore:** load the compiled EgoApp module and verify initialization, type/context registration, property/signal bindings, and model exposure.
- **WorkspaceCoordinator ↔ SdContentModel ↔ PlaylistService ↔ filesystem:** use the real collaborators and temporary workspace to verify shared workspace state, missing/unreadable roots, and recovery after media-root removal.
- **WAV import ↔ assignment ↔ playback:** `media_playback_integration_tests` imports a generated PCM WAV through the production `SdContentModel`, verifies the resulting file/model entry, persists `/SONGS/imported.wav` into a real `.ego` record via `PlaylistModel`, then plays it through `SoundCore`/`SoundPlayer` with `FakeAudioOutput`. Import failure/cancellation preservation remains covered by the focused `sdcontentmodel_tests`; physical audio output remains manual.
- **PlaylistModel ↔ SoundCore ↔ SoundPlayer:** verify representative playback, source switching, stop, completion, and terminal error propagation with deterministic fixtures and fake audio output.

T3 must establish SdContentModel import/filesystem semantics before T5 locks in cross-component expectations. T4 tests workspace coordination policy in isolation; T5 tests the real collaborators wired together. The initial T5 suites (`workspace_application_integration_tests` and `uicore_qml_integration_tests`) plus the WAV/playlist playback suite are registered in CI; run [46741817007](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/46741817007) passed all 11 Qt Test targets on Ubuntu 22.04, macOS 15 Intel, and Windows Server 2022. Physical EgoGIG/SD-card/firmware validation is performed in the companion DIME-TILL-DEATH/EgoGIG repository, outside EgoApp's manual acceptance layer. Minimum-OS runtime, desktop audio integration, signing, and packaging remain EgoApp manual checks.

## Media path semantics in .ego
The workspace is the root of the target SD-card content. A media path stored in an .ego record is rooted at that workspace, not at the playlist directory and not at the host OS filesystem root. The current UI generates values such as `/SONGS/Artist/Track.wav`; the leading slash marks the workspace root and resolves to `<workspace>/SONGS/Artist/Track.wav`. Never pass this stored value directly to host absolute-path resolution, resolve it relative to the playlist directory, or anchor it to the application directory/current working directory. Validate path components before joining to the workspace and reject traversal such as `.` and `..` rather than silently cleaning it. A missing leading slash may be accepted for backward compatibility but still means workspace-rooted. The current media-path convention uses forward slashes. Symbolic links on the target device are not a supported scenario and do not require a separate symlink-resolution feature. This media-path contract is distinct from playlist identifiers, which are relative to `PLAYLIST/`.

The nested-playlist UI is planned as a folder tree. Users select/expand a folder and create a child playlist by entering only its name; the creation dialog should not ask users to type a slash-separated path.


## Shared media path resolution
PlaylistService validation and PlaylistModel media roles use the same `MediaPath::resolveWorkspacePath()` helper. Keep resolution behavior centralized; do not reintroduce independent path-joining implementations in either layer.


The shared media resolver treats exactly one leading forward slash as an .ego workspace-root marker, removes that marker, and joins the remaining path to the selected workspace. It never interprets the marker as the host filesystem root. Legacy paths without the marker are also resolved from the workspace root.


The common media resolver validates the stored path before joining it to the workspace: it rejects empty components, repeated or trailing separators, backslashes, colon/drive syntax, control characters, and dot/dot-dot traversal components. A single leading slash remains valid as the workspace-root marker. This is lexical containment plus explicit rejection of existing symlink components; the application does not resolve or follow symlink targets as supported media paths.


PlaylistStorage reads each small .ego record into one byte buffer, checks `QFile::error()` immediately, and only then parses its existing two-line representation. This prevents an I/O failure during an early `readLine()` from being misreported as an empty or incomplete record. An absent/empty second line remains valid; trailing third-line data remains invalid.


### .ego enumeration and concurrent changes
PlaylistStorage excludes symbolic links from the .ego file listing and verifies that the playlist directory remains present/readable after enumeration. It rechecks each listed file before opening, reports open/read errors, and compares file size and modification time before and after reading to catch common concurrent changes or replacement. `QDir::entryList()` does not return a separate enumeration status: a still-readable empty directory is treated as a valid empty playlist, while platform-specific enumeration diagnostics are deferred. Metadata comparison is best-effort and cannot prove that no same-size rewrite with unchanged timestamp occurred.


### Playlist media validation consistency
`PlaylistService::checkPlaylist()` resolves .ego paths with the shared workspace-root resolver, rejects invalid paths, and verifies that the resolved target is an existing regular file. Device filename character validation is applied to the stored SD-card path, never to the host-specific workspace mount path. Diagnostics use the actual `Song::fileNum` .ego number. PlaylistModel missing-file roles use the same resolver and regular-file requirement; MIDI existence is reported only for an existing WAV track with a regular sibling .mid file. No file-extension restriction is added to checkPlaylist without a confirmed device-format requirement.


Media-path resolution checks each existing component beneath the workspace and rejects symbolic links rather than following them. Symlink-backed media paths are unsupported and are treated as unavailable; no symlink traversal or canonical-target feature is provided.


### Playlist playback path resolution
SoundCore must not infer the workspace root by walking upward from a playlist directory: playlist nesting depth is variable. PlaylistModel provides the shared workspace-rooted media-path resolution used by playlist validation and model roles. Before playback, SoundCore validates the model/index and rejects structurally corrupted playlists. A song may have track 1 only, track 2 only, or both; at least one path must be linked. Every non-empty path is resolved from the workspace root and must identify an existing regular file. SoundPlayer opens only linked streams, reports synchronous open failures and asynchronous decoder errors, and uses the longer decoded duration as the playback duration. Once the shorter or absent stream ends, it contributes silence while the longer stream continues.


### Playlist root loading errors
A workspace with no PLAYLIST/ directory is a valid empty workspace. If the workspace is unreadable, or an existing PLAYLIST/ path is a symlink, non-directory, or unreadable, PlaylistRepository returns an explicit load error that PlaylistService forwards through loadIssuesFound. The repository checks the root again after traversal and discards the loaded snapshot if the root disappeared or became unreadable. It does not attempt platform-specific diagnosis of partial enumeration failures in nested directories.


## Playback track selection
A playlist song may link track 1 only, track 2 only, or both. At least one track must be linked. SoundCore resolves and validates every non-empty path against the workspace root and rejects a song with no linked tracks. SoundPlayer opens only linked streams, reports an open failure to SoundCore, and uses the longer decoded duration as the playback duration. Once the shorter or absent stream ends, it contributes silence while the longer stream continues. Track 2 is not conditional on track 1.

## Playlist QML safety
All song-editing controls require an active playlist and a valid selected row. The Play next role binding returns an unchecked state when no row is selected, and a failed persistence operation restores the checkbox from the model. The playlist model intentionally supports moving one song per operation; grouped row moves are rejected.


QML registration note: classes marked with `QML_ELEMENT` and registered as creatable QML types must not be declared `final`, because Qt generates a `QQmlElement<T>` subclass for construction.