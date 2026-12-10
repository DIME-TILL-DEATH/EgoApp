# Architecture

This document describes the current high-level structure. Detailed contracts are split by subsystem; historical audits and completed task plans are intentionally kept out of the active architecture reference.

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

- `MainApplication/qml/` — QML presentation, compiled into the `EgoApp` module; `EditorNavigationController` centralizes playlist/audio-tree context and key routing. Selection remains independent from playback; the active delegate shows a separate keyboard-focus outline.
- `MainApplication/` — application entry point and QML-facing facade.
- `MainApplication/workspace/` — startup controller, workspace coordinator/discovery, and platform access adapters.
- `MainApplication/media/` — SD content model, media output transactions, streaming MIDI copies, WAV decoding queue, and shared SONGS directory preparation.
- `MainApplication/playlists/` — playlist service, model, repository, storage, and song domain.
- `MainApplication/audio/` — playback orchestration, decoding, mixing, and output abstraction.
- `MainApplication/tests/` — isolated Qt Test targets and shared test support.
- `WavHeader/` — SoX-independent static PCM WAV-header writer shared by the main application and legacy converter.
- `WavConverterLib/` and `WavConverterShell/` — isolated legacy SoX-based converter path.

## Runtime and QML boundary

- QML is compiled into the `EgoApp` module; load it with `QQmlApplicationEngine::loadFromModule("EgoApp", "Main")`. Do not load source-tree QML paths at runtime.
- QML source basenames are preserved with `QT_RESOURCE_ALIAS`; `AppGlobals.qml` remains a singleton.
- QML-registered C++ types are UiCore, SoundCore, SdContentModel, PlaylistModel, and SoundPlayer.
- UiCore is the QML-facing application facade and composition root. It owns the QML-facing models and delegates workspace startup, discovery, and platform access to `WorkspaceStartupController`; playlist operations remain coordinated through `PlaylistService`. Localization and external-tool workflows remain separate collaborators. Keep internal services and filesystem policy in C++ rather than exposing them to QML merely to remove short delegations.
- The primary audio path uses Qt Multimedia. SoX-based conversion remains an isolated legacy path.
- Both `MediaImportService` and the legacy converter use `WavHeader`; WAV header serialization does not depend on SoX.

## Responsibility map

| Component | Responsibility |
|---|---|
| UiCore | QML facade, collaborator composition, playlist presentation, high-level QML-facing signals |
| WorkspaceStartupController | Saved-workspace startup, security-bookmark lifecycle, asynchronous discovery, candidate validation, selection flow, and coordination of activation |
| WorkspaceCoordinator | Structural validation and transactional workspace switching (including path/bookmark persistence) |
| Platform workspace-access adapter | macOS App Store native folder authorization, security-scoped bookmark restore/refresh, and scope lifetime; isolated from domain logic |
| PlaylistService | Playlist lifecycle, model ownership, media-validity refresh |
| PlaylistRepository | Playlist directory discovery and safe create/remove operations |
| PlaylistStorage | Numbered `.ego` persistence and format compatibility |
| PlaylistModel | One playlist's song state and Qt Model/View contract |
| SdContentModel | Workspace media browser, path/destination validation, selection, QML-facing import state |
| WavImportQueue | Sequential WAV decoder and batch lifecycle, cancellation, and structured per-file outcomes |
| MediaImportService | Safe WAV/MIDI output transactions and shared SONGS directory preparation |
| WavHeader | Shared, SoX-independent PCM WAV header serialization |
| SoundCore | QML playback facade, playback-target identity, and source/model validation |
| EditorNavigationController | Active playlist/audio-tree context, Tab switching, and routing Up/Down/Space to the focused editor |
| SoundPlayer | Decoder, mixer, and audio-output lifecycle |

## Detailed subsystem contracts

- [Workspace lifecycle and ownership](architecture/WORKSPACES.md)
- [Playlist format, paths, and model contracts](architecture/PLAYLISTS.md)
- [Media browsing and import safety](architecture/MEDIA_IMPORT.md)
- Concurrent creation of an import destination between collision checks is theoretically possible but considered unlikely in the sequential, single-instance workflow. No additional no-clobber mechanism is currently justified; see the [media import contract](architecture/MEDIA_IMPORT.md).
- [Audio playback lifecycle](architecture/AUDIO.md)

Update this document when component boundaries or runtime loading change. Put implementation details in the corresponding subsystem document rather than expanding this overview.
