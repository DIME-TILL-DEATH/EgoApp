## Completed architecture work and test boundaries

T3 (SdContentModel audit) and T4 (UiCore decomposition) are complete. T4.7 ownership cleanup and T4.8/T4.9 adapter and test-suite organization are also merged. The owner-directed macOS bundle/CMake cleanup and the minimal QML-module source classification refactor (PRs #21 and #22) are now merged. T5 cross-component integration testing is complete and merged in PR #23. The T1–T6 engineering plan and PRs #21–#23 are complete. A new active workstream is underway on `fix/release-packaging-reliability-verified` (PR #25): Windows/Linux release packaging, media validity refresh after filesystem changes, and empty-workspace QML refresh. These changes are not merged; see `HANDOFF.md` for current CI and owner-manual validation status.

For new features, follow TDD: first add a failing test that captures the intended behavior, implement the smallest change, run focused tests, then run the broader regression suite. Group changes into logical commits and keep documentation current.

### T4 vs T5 test boundary

T4 owns service unit tests, UiCore facade tests, initialization/idempotence, failure semantics, and direct service-to-collaborator contracts. Inject settings, filesystem, catalog, and process-launch dependencies; tests must not use real user settings or launch desktop applications.

T5 must not duplicate T3/T4 unit tests. It verifies assembled flows using temporary workspaces, deterministic media fixtures, and fake audio output. The first suite, `workspace_application_integration_tests`, uses UiCore's production QSettings/filesystem adapters and real PlaylistService/SdContentModel collaborators to cover workspace initialization, switching, model lifetime, and rejected-switch preservation:
- QML engine ↔ UiCore: load the compiled EgoApp module and verify initialization, type/context registration, property/signal bindings, and model exposure.
- WorkspaceCoordinator ↔ SdContentModel ↔ PlaylistService ↔ filesystem: verify real collaborators share one workspace and recover coherently from missing/unreadable roots or media removal.
- WAV import ↔ assignment ↔ playback: verify audited import results reach the model/playback path and source/prior-destination preservation holds on failure/cancellation.
- PlaylistModel ↔ SoundCore ↔ SoundPlayer: verify representative playback, source switching, stop, completion, and terminal error propagation.

T4 tests workspace policy in isolation; T5 tests the real collaborators wired together. Existing SoundCore tests already provide component-level coverage with fake audio output; T5 should extend this to assembled application flows. EgoGIG physical device, SD-card, and firmware integration validation is performed in the companion DIME-TILL-DEATH/EgoGIG repository, not as part of EgoApp's manual checklist. EgoApp's remaining manual validation concerns desktop audio integration, minimum-OS runtime, signing, and packaging.

# EgoApp Project Context

EgoApp is AMT's desktop application for AMT EgoGig4 users. It manages playlists and prepares media on an SD card or local folder for later transfer.

## Documentation maintenance
Documentation is part of every implementation change. Keep the architecture, project context, platform support, agent rules, and `HANDOFF.md` synchronized in the same coherent change. State clearly whether a behavior is implemented, automatically tested, manually validated, or only planned. Do not promote an unverified platform or distribution to a supported target.

Documentation-only changes are committed directly to the branch currently used for the active work; do not create a separate branch or PR solely for documentation. When docs accompany code/configuration changes, keep them in the same logical change and PR. Create a documentation-only PR only when explicitly requested by the user.

## Constraints
- User-data preservation is critical.
- The numbered .ego file format is a compatibility contract and must never be changed as part of playlist refactoring or nested-folder support.
- macOS: Qt 6.7, minimum macOS 11.
- Windows: Qt 6.11/6.12, minimum Windows 10 1809.
- Linux: Qt 6.11/6.12; minimum Ubuntu 22.04.
- Primary audio conversion uses Qt.
- SoX converter is legacy; do not modify third-party SoX library internals.

## Companion firmware source of truth

EgoApp's target firmware is maintained in [DIME-TILL-DEATH/EgoGIG](https://github.com/DIME-TILL-DEATH/EgoGIG), default branch `main`. Consult this repository whenever behavior depends on the EgoGIG device: SD/FatFs handling, media and playlist formats, file/folder naming, display rendering, playback, device settings, or firmware-version compatibility.

For version-sensitive investigations, inspect [firmware tags](https://github.com/DIME-TILL-DEATH/EgoGIG/tags) first. Use the newest relevant tag to establish released behavior, and compare it with `main` for unreleased changes. Read `src/options.mk` at that ref to verify `FIRMWARE_VER`; then trace implementation in `src/application/` and configuration in `src/include/`. The FatFs configuration is `src/include/ffconf.h`. Record the exact tag/commit in findings and re-check it later—do not assume `main` always equals the latest released firmware.

**Observed firmware baseline, 2026-11-29:** EgoGIG `main` at `0de5fa0ed97411b39cc1c98e40972767b7006a4f` reports `FIRMWARE_VER=1.04.08` in `src/options.mk`. Its `src/include/ffconf.h` sets `FF_USE_LFN=3`, `FF_MAX_LFN=255`, `FF_CODE_PAGE=866`, and `FF_LFN_UNICODE=0`. This means LFN is enabled with CP866 as the configured OEM code page, while the FatFs application API is not configured for UTF-8. Do not call this full Unicode support. Always distinguish on-disk/FatFs filename support from the encoding conversions and glyph rendering used by the device UI; trace both before claiming that a name is supported.

## Candidate features for the next planning phase

Potential feature candidates to evaluate during the next planning phase (not yet approved or scheduled):
- mandatory workspace selection in App Store builds: block access to the main window until a workspace is selected, exit the whole application if the mandatory dialog is closed without a selection, and show the same dialog when the previously saved workspace is missing; persist external access with a read/write security-scoped bookmark;
- warnings when folder or media-file names use characters unsupported by the selected EgoGIG firmware, with folder-name rules kept distinct from WAV/MIDI basename rules;
- firmware-version awareness and an extensible version-to-capabilities profile so EgoApp exposes or restricts functionality according to the device firmware's verified capabilities.

Before implementation, inspect the newest relevant EgoGIG release tag and compare it with main; trace actual filename decoding/rendering and feature implementations. Determine a reliable firmware-version source, otherwise provide an explicit version/profile selection and conservative unknown-version behavior. Do not assume Cyrillic support for folders also applies to WAV/MIDI filenames. The warning scope, version source, capability matrix, and unknown/newer-version policy remain open design decisions. Add TDD coverage and keep the .ego compatibility contract unchanged.

### Current reported defects and next implementation work

The current defect/packaging queue and owner validation states are maintained in `HANDOFF.md`. PR #25 merged the Windows/Linux packaging fixes and reported workspace/media UI fixes into `dev` as `b1b330855b5946975049866886285749e0310db8`. The active branch is now `feature/windows-arm64-native` (PR #26), which carries the native ARM64 feasibility pipeline. Owner-side manual installation and UI rechecks remain pending; distinguish CI evidence from physical-device/manual validation.

- **Windows clean-checkout packaging:** the owner added the pinned official Microsoft redistributable at `deploy_windows/release/VC_redist.x64.exe`; retain `EGOGIG_VC_REDIST_PATH` as an override. Windows CI verified Authenticode status `Valid`, Microsoft Corporation signer, file version `14.44.35211.0`, and SHA-256 `CC0FF0EB1DC3F5188AE6300FAEF32BF5BEEBA4BDD6E8E445A9184072096B713B`; see `deploy_windows/release/VC_redist.x64.manifest.md`. Windows Release CI has verified the tracked binary and compiled `EgoGIG_Setup-x64.exe` with the redistributable embedded. Manual validation remains for offline installation, runtime skip/upgrade/reboot behavior, and the Windows 10 1809 minimum OS. The installer detects an equal/newer installed v14 runtime, uses documented switches, and identifies its target architecture in the filename.
- **Linux Release packaging:** the owner reported missing `EgoGIG.tar.gz` and `EgoGIG.deb`. Root cause identified: `LINUX` was introduced in CMake 3.25, while the root project minimum is 3.21.1 (effective Qt requirements may be higher). The Linux target selection/deployment guards now use `CMAKE_SYSTEM_NAME STREQUAL "Linux"`; Release packaging explicitly discovers `cqtdeployer`, Qt `qmake`, `tar`, and `dpkg-deb` with `find_program(... REQUIRED)`. CI now builds with packaging enabled and verifies the TAR/DEB contents plus DEB metadata (`Package: egogig`, `Architecture: amd64`). The latest PR CI run [46870317524](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/46870317524) passed all five jobs, including Linux TAR/DEB contents and metadata assertions. W2 implementation/CI validation is complete; owner-side Linux installation and launch checks remain pending.
- **Media deletion and playlist validity:** implemented on this branch. PlaylistService recursively watches workspace `SONGS` directories, debounces/reconciles changes, re-registers watches, and uses a fallback poll when watch registration fails. Successful app-owned deletes synchronously refresh playlist validity through UiCore. Tests cover external deletion/restoration and app-owned deletion; owner-side manual recheck remains.
- **Empty-workspace switch:** fixed on this branch. A premature current-playlist index reset suppressed `currentPlaylistChanged` when the destination had no playlists; the reset was removed and a QML integration regression test verifies the binding becomes null.
- **Windows platform scope:** Windows 7, Windows 8/8.1, and Windows 10 earlier than 1809 are explicitly out of scope. Windows 10 1809 remains the x64 minimum. Native Windows ARM64 feasibility work is in progress on PR #26. The branch now has architecture-aware SoX selection, a pinned SoX 14.4.2 ARM64 source builder, and a tested Visual Studio resolver that selects the installed IDE's CMake generator while explicitly using the MSVC v143 toolset required by Qt's `win64_msvc2022_arm64` package. The first corrected CI attempt has passed the resolver tests, ARM64 Qt installation, and native host/toolchain checks; the SoX archive build and subsequent application/test builds are still running and must pass before compile feasibility is claimed. Keep compile/package validation separate from physical Windows ARM64 runtime validation.

Follow TDD for each behavior fix. For packaging, add reproducible configure/build/package validation rather than testing only source text. If a manual check was performed and failed, keep its execution record but require a new passing run after the fix; see the `FAIL — RECHECK` markers in `HANDOFF.md`.


## Source map
Verify paths against the current tree.
| Area | Files |
|---|---|
| Playlist feature | MainApplication/playlists/playlistservice.cpp/.h, playlistmodel.cpp/.h, playlistrepository.cpp/.h, playliststorage.cpp/.h, song.cpp/.h |
| SdContentModel | MainApplication/sdcontentmodel.cpp/.h |
| UiCore and application services | MainApplication/uicore.cpp/.h, uicoredependencies.h, workspacecoordinator.cpp/.h, localizationservice.cpp/.h, externaltoollauncher.cpp/.h, externaltoolplatform.cpp |
| Audio subsystem | MainApplication/audio/soundcore.cpp/.h, soundplayer.cpp/.h, decodestream.cpp/.h, audiomixer.cpp/.h |
| QML UI | MainApplication/qml/*.qml, compiled as the EgoApp module |
| Entry point | MainApplication/main.cpp |
| Legacy resampler | WavConverterLib/resampler.cpp/.h |
| Legacy shell | WavConverterShell/CMakeLists.txt |

## QML boundary and UiCore facade

UiCore is intentionally the stable QML application facade and composition root, not a pass-through wrapper for every C++ method. It owns the QML-facing contract, collaborator wiring, selected-playlist state, and high-level workflows spanning services. Keep WorkspaceCoordinator, PlaylistService, LocalizationService, and ExternalToolLauncher private to the C++ application layer; they own transaction, domain, persistence, and platform policy that should not move into QML JavaScript.

Direct QML access is appropriate for UI-facing abstractions: PlaylistEditor operates on the selected PlaylistModel, the media browser operates on SdContentModel, and playback UI uses SoundCore. These are model/playback boundaries rather than internal application services. Do not expose the internal services solely to remove short UiCore delegations. If the public QML API grows materially, consider explicit child controllers while retaining a composition root.

UiCore stores the selected PlaylistModel as QPointer because PlaylistService owns and rebuilds playlist models. The pointer automatically becomes null when the selected model is destroyed; repeated selection of the same index and model does not emit redundant property notifications. The QML API names and signatures remain unchanged.

## Data paths
**Playlists:** QML → UiCore → PlaylistService → PlaylistModel / PlaylistRepository. PlaylistService owns the active workspace path, playlist discovery, creation/removal, and model construction. It validates playlists by stable slash-separated paths relative to PLAYLIST/, using PlaylistRepository/PlaylistStorage and the service-owned workspace root; validation must not query PlaylistModel roles or indexes. PlaylistRepository recursively discovers playlist directories and safely creates/removes relative paths. PlaylistModel owns per-playlist song state and Qt Model/View behavior; PlaylistStorage preserves the numbered .ego two-line format. Loading validates numeric filenames, duplicate/out-of-range numbers, UTF-8 record contents, and file-read errors; invalid records are skipped and reported. PlaylistRepository carries per-playlist load diagnostics to PlaylistService. Playlists with read errors are read-only to prevent a later save from deleting records that could not be loaded. A playlist with .ego loading, filename, or numbering errors exposes its `corrupted` state to QML; selecting it shows a warning, editing/playback controls are disabled, and the selector entry is dimmed. Missing WAV/media files are validation issues only and do not mark a playlist corrupted.

**Workspace:** QML → UiCore → WorkspaceCoordinator → PlaylistService + SdContentModel. UiCore is the QML facade/composition root; its constructors wire collaborator errors/load diagnostics and construct WorkspaceCoordinator from explicit references to the settings store, workspace filesystem, PlaylistService, and SdContentModel. WorkspaceCoordinator owns retryable initialization, safe-root/default-directory policy, and the two-phase switch (prepare playlist snapshot → persist/sync preference → commit PlaylistService and SdContentModel). It returns structured results without emitting QML signals. UiCore preserves the existing QML contract: it translates failures to `errorOccured`, updates playlist selection after a successful commit, emits load diagnostics, and then publishes `workspaceChanged`. The selected PlaylistModel is held as a QPointer because PlaylistService rebuilds model objects; the pointer becomes null immediately when its model is destroyed. PlaylistService remains the only owner of the active workspace path; UiCore and WorkspaceCoordinator do not cache a duplicate path. The default QML constructor owns production Qt adapters created through private composition functions declared in `uicoredependencies_p.h` and implemented in `uicoredependencies.cpp`; these functions are only the glue needed to keep concrete adapters out of `uicore.cpp`, not a general runtime factory mechanism. Tests inject fake settings/filesystem dependencies directly through the test constructors; they do not call the creation functions, and injected dependencies must outlive UiCore. PlaylistService is the sole `std::unique_ptr` owner of parentless PlaylistModel objects; its raw-pointer/list APIs are non-owning views. DecodeStream uses `QPointer` for its decoder and decoder-owned source QFile because the decoder is retired with `deleteLater()`, and `std::unique_ptr` for its owned PCM spool. `uicore_tests`, `workspacecoordinator_tests`, `localizationservice_tests`, and `externaltoollauncher_tests` keep facade and service contracts in focused CMake/CTest targets. Shared fake collaborators live under `MainApplication/tests/support/`; the suites remain unit tests, separate from T5 integration coverage. SdContentModel remains responsible for browser/import behavior; do not move media browsing or playlist lifecycle into WorkspaceCoordinator.

LocalizationService loads and installs a candidate translator before removing the active translator, persists the resolved supported language code, and rolls back the candidate and preference on failure. UiCore preserves the previous translator on failure and performs exactly one QML retranslate/translatorChanged notification after success; autoselect resolves to en/ru with an English fallback. ExternalToolLauncher now owns platform-specific manual staging/opening and converter process selection. Its injected platform contract makes file-copy, URL-open, and detached-process outcomes observable; UiCore forwards failures through `errorOccured`. Linux manual opening uses Evince with `LD_LIBRARY_PATH` removed, and the Linux legacy converter now starts `IrConverter` rather than merely constructing a process. PlaylistService remains the authority for workspace path and owns playlist lifecycle; the T3 SdContentModel audit is complete, and SdContentModel remains responsible for browser/import behavior. Once initialization completes, UiCore emits workspaceChanged so QML bindings refresh. Playlist load diagnostics are delivered directly through playlistLoadIssuesFound, without a startup buffer. Playlists with read errors are made read-only to prevent a later save from deleting records that could not be loaded. Keep Qt Model/View concerns out of storage and repository code, and keep filesystem lifecycle logic and playlist validation out of UiCore. A playlist with .ego loading, filename, or numbering errors exposes its `corrupted` state to QML: selecting it shows a dedicated warning, editing and playback controls are disabled, and the selector entry is dimmed. Missing WAV/media files are validation issues only; they do not mark the playlist corrupted or disable it. Playlist-check/loading diagnostics wrap within the results window, and long combined track names in the playlist editor are middle-elided to stay within the row width.

**Nested playlist directory rules:**
- A playlist path is a slash-separated relative path under PLAYLIST/, e.g. Collections/Rock. It is the stable playlist identifier; the final path component is the display name.
- Every directory below PLAYLIST/ is exposed as a playlist. A directory may itself contain .ego files and child playlist directories.
- Existing top-level playlists remain valid without migration. Their identifiers remain their directory names.
- Absolute paths, empty path components, dot/dot-dot components, hidden components, drive-qualified paths, backslashes, control characters, and symbolic-link traversal are rejected.
- PlaylistModel receives the workspace path explicitly; it must not infer it by walking upward from its playlist directory because playlists may be nested. Every song mutation entry point rejects corrupted playlists before preparing changes; the persistence layer retains a final guard. `setLink()` and `setPlayNext()` report success, and row indexes must belong to the receiving model.
- The playlist UI is planned as a folder tree: users select a folder, expand it to inspect nested playlists, and create a child playlist by entering only its name. Do not require users to type a slash-separated path in the creation dialog. Removing a directory removes its entire nested subtree.

**Qt Model/View contract:**
- PlaylistModel is a flat list and returns zero rows for a valid parent index.
- moveSong() uses final row indexes; its implementation translates them to Qt moveRows() destination-child insertion positions. Moving to the end is supported.
- dataChanged() notifications specify the roles affected by each song update.
- insertRows() accepts only positions from zero through rowCount() inclusive and rejects counts that would overflow the model's int row range; removeRows() validates count against the remaining rows without adding position and count.
- moveSong() reports success. PlaylistEditor.qml restores the DelegateModel visual ordering when the source-model move fails, and adjusts the selected row only after successful insertion/removal.

**SD content and import:** `SdContentModel` is the QML-facing workspace media model. It combines the `QFileSystemModel`/`SdProxyModel` browser, workspace and selection/filter state, folder/deletion operations, MIDI copying, asynchronous Qt Multimedia (`QAudioDecoder`) WAV preparation, and QML progress/error/completion signals. `m_workspacePath` is authoritative for filesystem safety checks, independent of `QFileSystemModel::rootPath()`; operations validate resolved index paths against the active workspace, because persistent indexes may survive a root change. Raw stale `QModelIndex` values must not be retained or dereferenced. The model validates exact SONGS-root identity, rejects foreign indexes, path traversal, symlink components, and out-of-tree destinations. MIDI and WAV outputs use same-directory `QSaveFile` transactions. MIDI source-read/write/commit failures and WAV decoder/write/finalization failures cancel temporary output, preserving source files and prior destinations. Import batches process MIDI first and WAV items sequentially; committed items remain on later failure, while errors are reported and the queue advances. Workspace changes cancel the active WAV item, drop pending WAV items, and emit terminal completion. The complete three-platform Debug matrix passed in [CI run 46415314595](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/46415314595): 30 `sdcontentmodel_tests` passed on Ubuntu/macOS; Windows CTest passed all four targets, with symlink-specific cases conditionally skipped where directory-symlink creation is unavailable. Injected writer failures cover low-space-like write/commit failures; physical SD removal/mount loss remains device-level validation. T3 is complete. A future `MediaImportService` is a medium-priority extraction candidate with a staged plan in `docs/ARCHITECTURE.md`; do not combine it with T4 UiCore decomposition.
**Playback:** `SoundCore` validates workspace-backed media paths, selects the requested source, and exposes playback state to QML. It resets the QML-facing position and duration before calling `SoundPlayer::play()`, because decoder notifications can arrive during the start call and must not be overwritten afterward. It also publishes the requested playback metadata before starting asynchronous decoding, so an immediate decoder error cannot race ahead of metadata assignment and leave a stale song/source label. Its `PlayPause(mode, index)` method starts a new source when the selected item differs from the active one and toggles pause/resume when it matches. The generic `playbackActive` and `playbackPaused` properties expose the SoundPlayer lifecycle; `egoPlaybackActive` and `sdPlaybackActive` identify which source panel owns the active playback so the inactive panel always shows Play. `SoundPlayer` coordinates decoder streams and an injectable `AudioOutput` interface; the production `QAudioSinkOutput` adapter owns the physical `QAudioSink`, while tests inject a fake output without requiring an audio device; `DecodeStream` decodes one file and spools PCM to a temporary file so seeking does not require retaining the complete decoded audio in RAM. The stream is opened unbuffered so QIODevice prefetching cannot desynchronize the spool cursor from byte-availability accounting; seeking beyond the currently decoded extent is supported while later decoder buffers append at the end without moving the read cursor. It derives a progressively increasing duration from the decoded PCM byte count and output format, while also accepting a larger duration reported by the decoder; this avoids relying on optional WAV duration metadata. Access to the spool and mixer state is serialized because decoder callbacks and the QAudioSink pull path may run on different threads. `AudioMixer` is a hardware-independent `QIODevice` that mixes two PCM streams, applies per-track channel/volume/mute settings, and reports consumed playback position. If either source returns a partial read, it rolls both source cursors back and does not advance the mixer position. Track gains are constrained to the UI's 0–1 range; non-finite gains are treated as zero. Seeking updates both streams transactionally: if either stream rejects the target, already-moved streams are restored to their previous positions and no new playback position is published. The position signal chain is `AudioMixer::positionUpdated` → `SoundPlayer::positionUpdated` → `SoundCore::trackPositionChanged` → `qmlTrackPositionChanged`; QML binds `PlayerPanel.value` to the corresponding SoundCore position property. Each DecodeStream decoder instance belongs to one playback session; closing invalidates that session before stopping and retiring its decoder, so delayed callbacks from an old source cannot mutate a new session. Decoder errors are terminal failures, distinct from successful decoding completion. Spool writes require a complete write, successful flush, and successful restoration of the consumer cursor; failures terminate decoding. Natural playback completion resets both per-track duration signals and the combined duration. PCM spooling is capped at one hour per track (44.1 kHz, stereo, signed 16-bit; about 606 MiB per track); exceeding the cap is reported as a decoding/storage error. The append-size check validates both the existing spool size and incoming block size without overflowing, and closing a stream removes its auto-removing temporary spool. Decoder data arrival and successful completion are explicit signals; temporary buffer starvation is not end-of-track. While both tracks are still decoding, mixing waits for data from both to preserve synchronization; a completed shorter track contributes silence while the longer track continues. A `QModelIndex` supplied by `SdProxyModel` is transient: callers must obtain a fresh index for each action and must not retain it across proxy/source model updates or resets. `SoundCore::PlayPause()` validates the proxy source model before mapping the index. The `audio_tests` target exercises the mixer, decoder lifecycle, and `SoundPlayer` state transitions through a fake `AudioOutput`, without requiring a physical audio device. Re-check decoder/stream ownership, track switching, stop, pause/resume, natural drain, output/decode errors and their propagation to SoundCore, metadata cleanup after decoder errors, audio-output errors, or natural completion, teardown, seek during decoding, and long-file buffering.

## Previous static-audit areas
These are areas to re-check, not confirmed defects in current HEAD:
- Failure-safe multi-file .ego updates and rollback.
- Preserving previous destination on failed import.
- Import queue terminal state after errors.
- Player/decoder lifetime and memory growth.
- T3 SdContentModel filesystem/import audit is complete. T4 UiCore decomposition is active from T4.0: the facade API and QML caller inventory are recorded in `docs/ARCHITECTURE.md`; regression tests and explicit compatibility decisions are the remaining T4.0 work. Do not begin broad extraction until the relevant tests and failure contracts are defined.
- Automated playlist tests for storage, repository, service, and Qt Model/View behavior are implemented with Qt Test in `MainApplication/tests/playlist_tests.cpp`; see the test instructions below.


**Media paths stored in .ego (critical path invariant):**
- The workspace is the root of the target SD-card content. Media paths in .ego records are rooted at this workspace, not at the playlist directory and not at the host operating system's filesystem root.
- The existing UI writes paths such as `/SONGS/Artist/Track.wav`. The leading slash is a workspace-root marker: resolve it as `<workspace>/SONGS/Artist/Track.wav`.
- Never change this behavior by passing the stored leading-slash path directly to host filesystem absolute-path resolution, resolving it relative to the playlist directory, or anchoring it to the application/current working directory.
- Validate path components before joining to the workspace. Reject traversal components (`.`, `..`), malformed/empty components, drive-qualified paths, control characters, and unsupported separators rather than silently cleaning them into a different path. Do not reject the leading slash solely because it is present.
- For backward compatibility, a path without the leading slash may be interpreted from the workspace root too; it must never be interpreted from the playlist directory.
- The app currently generates forward-slash paths. Symbolic links on the target device are not a supported media-path scenario; do not add a dedicated symlink feature without an explicit requirement.
- Keep this distinct from playlist identifiers: playlist identifiers are relative to `PLAYLIST/`; media paths are rooted at the workspace.


**Shared media path resolution:** PlaylistService and PlaylistModel use the common `MediaPath::resolveWorkspacePath()` helper so both layers interpret stored media paths consistently. Validation policy is kept separate from path resolution.


**Workspace-root marker implementation:** the shared resolver removes exactly one leading forward slash from an .ego media path and joins the remainder to the workspace directory. It does not pass the stored leading-slash path to host absolute-path resolution. Paths without the marker are also interpreted from the workspace root for compatibility.


**Media path component validation:** the common resolver rejects empty paths, repeated/trailing separators, backslashes, drive/colon syntax, control characters, and `.`/`..` components before joining to the workspace. It deliberately accepts one leading slash as the workspace-root marker. This combines lexical validation with a simple rejection of existing symbolic-link components; symlink targets are never followed as supported media paths.


**.ego read strategy:** each numbered record is read in one `QFile::readAll()` operation. The I/O error is checked immediately before classifying empty/incomplete content or decoding UTF-8. The byte buffer is then parsed using the existing two-line format; an absent/empty second line remains valid and extra data after the second line remains an error.


**.ego filesystem race handling:** directory enumeration uses `QDir::NoSymLinks` and checks that the playlist directory remains present/readable after listing. Each listed file is rechecked before opening; open failures are reported with the file error. Size and modification time are compared before and after reading to detect common concurrent replacement/modification cases. Qt's `QDir::entryList()` does not expose a reliable enumeration error status, so an empty result from a directory that remains readable is treated as an empty playlist; detecting partial native directory-enumeration failures would require platform-specific APIs. Metadata comparison is best-effort and cannot detect every same-size/same-timestamp rewrite.


**Playlist media validation:** `checkPlaylist()` resolves stored media paths through the shared workspace resolver, verifies that resolved targets exist and are regular files, and applies the device's Latin-character filename rule to the stored .ego path rather than the host mount path. Diagnostics identify the actual .ego file number (`Song::fileNum`), not the current row. PlaylistModel missing-file roles use the same resolver and regular-file check. MIDI-existence checks are limited to an existing WAV track and a regular sibling .mid file. No additional extension restriction is imposed by checkPlaylist until the device's accepted media formats are explicitly confirmed.


Media path resolution also refuses a path if any existing component below the workspace is a symbolic link. Such paths are treated as unavailable; the application does not follow or otherwise process media symlinks on the target device.

**Playlist playback path contract:** SoundCore validates the supplied PlaylistModel/index, rejects structurally corrupted playlists, and resolves every non-empty stored track path through the model's workspace-rooted MediaPath resolver. A song may contain only track 1, only track 2, or both; at least one linked track is required. Each linked track must resolve to an existing regular file. SoundPlayer reports both synchronous stream-open failures and asynchronous decoder errors. Playback duration is the longer decoded track duration, and the shorter or absent stream contributes silence after it ends. Playback never derives the workspace root from the playlist directory depth.

**Playlist root availability:** a missing PLAYLIST/ directory is treated as a valid empty workspace. An unavailable/unreadable workspace or an existing PLAYLIST/ path that is not a supported readable directory is reported through playlist load diagnostics. If the root becomes unavailable during tree loading, the partial snapshot is discarded. Platform-specific diagnosis of partial directory enumeration remains out of scope.


**Playlist persistence strategy:** PlaylistModel supplies the previous and proposed song lists plus the affected row interval to PlaylistStorage. Storage compares serialized records and touches only changed numbered `.ego` files. Single-record edits use per-file `QSaveFile`; multi-file updates back up affected existing files beside the playlist and attempt rollback if a write or removal fails. Errors report whether the previous state was restored and recommend checking the SD card. This rollback handles detected failures, not sudden power loss or process termination during a batch.

- Removing songs renumbers the remaining suffix contiguously from the unchanged prefix; PlaylistStorage writes only records whose serialized content or numbered filename changed and removes obsolete files after the replacement records are written.
- `insertRows()` persists from the insertion row through the affected suffix; `moveRows()` persists only the interval between source and destination. The storage API receives this row interval and does not rewrite records outside it.
- Multi-file save backups are kept in the host's temporary directory, outside PLAYLIST, so an interrupted operation cannot leave a temporary backup directory that playlist discovery mistakes for a user playlist.
- If multi-file rollback cannot fully restore the previous playlist, the temporary backup is retained instead of being deleted, and its filesystem path is included in the error shown to the user for possible manual recovery.




### QML module source organization

In `MainApplication/CMakeLists.txt`, keep only the five QML-registered C++ type headers in `qt_add_qml_module(SOURCES ...)`: `uicore.h`, `audio/soundcore.h`, `sdcontentmodel.h`, `playlists/playlistmodel.h`, and `audio/soundplayer.h`. Their implementations and every other application C++ source/header, along with generated RCC sources, belong to the same executable via `target_sources()`. This is a CMake source-classification boundary only: do not split AudioEngine, PlaylistCore, or ApplicationServices libraries, move files, change ownership/responsibilities, or alter the QML API/runtime behavior. `SoundPlayer` remains registered because QML uses its `PlayEgo` and `PlaySd` enum values. Preserve the private `audio/` and `playlists/` include paths required by generated QML registration code and registered-header dependencies.

QML registration note: classes marked with `QML_ELEMENT` and registered as creatable QML types must not be declared `final`, because Qt generates a `QQmlElement<T>` subclass for construction.


## Automated playlist and audio tests (Qt Test)
The `playlist_tests` target covers playlist storage, repository, service, and Qt Model/View behavior. The `audio_tests` target covers AudioMixer behavior with in-memory QBuffer streams and DecodeStream lifecycle using generated PCM WAV fixtures: decoder starvation, Track 2-only playback, shorter-stream draining, channel/volume/mute routing, signed-16-bit clipping, frame-aligned reads, spool cursor accounting, seek-ahead during decoding, synchronized two-track seeking, consumed position, the one-hour PCM spool limit, missing-source handling, stop/restart session isolation, invalid playback-mode rejection, output/decode errors, and decoder-error completion semantics. SoundPlayer tests use an injected fake AudioOutput and cover delayed decoded-data arrival, pause before data, pause/resume, stop/restart with a different source, failed second-track startup rollback followed by a successful restart, output/decode errors, short-track drain, and output-buffer drain. DecodeStream tests use Qt's decoder backend but do not require a physical audio output device. QAudioSink hardware integration and QML automation remain manual integration checks.

The eleven Qt Test targets are defined in `MainApplication/tests/CMakeLists.txt`, separate from the application target definition. The root `BUILD_TESTING` option defaults to `OFF`, so ordinary Debug and Release application builds do not configure or build test targets. CI explicitly opts in for the Debug test matrix and opts out for the Release application build.

Build and run all eleven Qt Test targets:

```sh
cmake -S . -B build-tests -DBUILD_TESTING=ON -DCMAKE_PREFIX_PATH="/path/to/Qt/6.7.x/macos"
cmake --build build-tests --target playlist_tests audio_tests soundcore_tests sdcontentmodel_tests externaltoollauncher_tests localizationservice_tests workspacecoordinator_tests uicore_tests workspace_application_integration_tests uicore_qml_integration_tests media_playback_integration_tests
ctest --test-dir build-tests --output-on-failure
```

Mixer tests use QBuffer fixtures; decoder lifecycle tests use generated PCM WAV files and do not construct QAudioSink. The `soundcore_tests` target exercises SoundCore integration with PlaylistModel and SdContentModel proxy indexes, source switching, PlayPause model identity, SD selection-path synchronization, QML-facing playback-state and playback-position properties, invalid playlist requests preserving an active source, explicit stop reset, and metadata cleanup after decoder failure, audio-output failure, or natural completion through a fake output. `workspace_application_integration_tests` exercises production UiCore workspace initialization/switching, model lifetime replacement, failure preservation, and recovery with isolated settings/filesystem fixtures. `uicore_qml_integration_tests` loads the compiled EgoApp QML module and checks singleton exposure, property bindings, and model identity. `media_playback_integration_tests` imports a generated WAV through SdContentModel, validates the imported file, plays it through SoundCore with FakeAudioOutput, assigns the workspace-rooted path to a persisted .ego playlist record, and exercises SoundCore's playlist playback path. The `sdcontentmodel_tests` target exercises workspace SONGS deletion/import containment, folder-creation destination/name rules, MIDI import destination semantics/collision reporting, injected MIDI source-read and output-write/commit failures, WAV decoder-failure destination preservation and queue completion, injected WAV output-write/commit failures, stale workspace-index handling, and successful WAV output/header validation. Physical output-device integration and full QML automation still require a separate platform integration setup.


## GitHub Actions CI

The workflow in `.github/workflows/ci.yml` runs on every push and pull request. It builds and runs all eleven Qt Test targets (`playlist_tests`, `audio_tests`, `soundcore_tests`, `sdcontentmodel_tests`, `externaltoollauncher_tests`, `localizationservice_tests`, `workspacecoordinator_tests`, `uicore_tests`, `workspace_application_integration_tests`, `uicore_qml_integration_tests`, and `media_playback_integration_tests`) with this pinned matrix:

| Runner | Qt | Kit |
|---|---:|---|
| Ubuntu 22.04 | 6.12.1 | `linux_gcc_64` |
| macOS 15 Intel | 6.7.3 | `clang_64` |
| Windows Server 2022 | 6.12.1 | `win64_msvc2022_64` |

The Debug workflow verifies the installed Qt version, configures and runs the eleven Qt Test targets, and uploads configure/build/CTest logs for 14 days even when a job fails. Ubuntu installs the VA-API runtime libraries required by the Qt Multimedia linker dependencies. Debug CI configures with `EGOGIG_BUILD_CONVERTER=OFF`; the standalone converter is not part of those test jobs, while normal application builds keep it enabled by default.

A separate `release-build` job runs only for pull requests targeting `master` and pushes to `master`. It builds the full application and converter targets in Release mode on Ubuntu 22.04 and Windows Server 2022 with Qt 6.12.1, with `BUILD_TESTING=OFF`. It passes `EGOGIG_ENABLE_RELEASE_PACKAGING=OFF` to skip deployment, installer, and signing post-build commands and uploads configure/build logs for 14 days. The option is defined at the repository root, defaults to `ON`, and gates packaging hooks in `MainApplication`, `WavConverterShell`, and `WavConverterLib`.

Release CI does not run on macOS and does not publish packages. macOS signing/package generation remains a local owner step. MainApplication and WavConverterShell generate their Windows icon resources from tracked templates in the build tree; clean-checkout full-app configuration must not depend on generated source-tree resources. Windows Server 2022 build success does not prove runtime compatibility with Windows 10 1809; Ubuntu build success does not replace runtime validation of audio, QML, or removable-media behavior. The initial PR-to-`master` run passed Ubuntu Release but exposed a missing WavConverterShell resource script on Windows. The tracked `.rc.in` template and configure-time generation fixed the clean-checkout configuration; rerun [45987374794](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/45987374794) passed full Release builds on Ubuntu 22.04 and Windows Server 2022, plus all three Debug test suites on Ubuntu, macOS, and Windows.


## Active architecture work and test boundaries

The active engineering sequence is T3 (SdContentModel audit) → T4 (UiCore decomposition) → T5 (cross-component integration tests). Completed T1 (architecture baseline), T2 (audio-core test protection), and T6 (CI/build validation) are historical outcomes, not active work.

### T4 — ordered UiCore decomposition tasks

T4 implementation follows T3 so workspace coordination is designed against the audited SdContentModel contract. The detailed checklist, deliverables, and exit criteria are maintained in HANDOFF.md.

- **T4.0 Facade baseline:** inventory and test UiCore properties, invokables, signals, initialization behavior, QML callers, and observable notification ordering.
- **T4.1 Test infrastructure:** add `uicore_tests` to CMake/CTest and the three-platform Debug CI matrix. Add narrow injectable seams for settings, workspace/filesystem, translator/catalog, and process-launch side effects. Use temporary fixtures and isolated settings.
- **T4.2 Workspace semantics:** define startup states and transactional workspace switching (validation, prepare/apply, persistence, commit/rollback, retry). Failure must not leave SdContentModel and PlaylistService on different roots or overwrite the previous persisted/active workspace. Add failing tests first.
- **T4.3 WorkspaceCoordinator:** extract startup/default-workspace policy and switching orchestration. Keep media operations in SdContentModel and playlist lifecycle/path ownership in PlaylistService; UiCore remains the facade.
- **T4.4 LocalizationService:** complete and merged in PR #16; direct tests cover catalog replacement/failure, unsupported language, autoselect/fallback, translator-install failure, settings rollback, repeated selection, and UiCore notification/error behavior. The exact PR head passed all five test targets on Ubuntu, Windows, and macOS in [CI run 46454539236](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/46454539236).
- **T4.5 ExternalToolLauncher:** complete and merged in PR #17. Fake-backed tests cover Android localized/common resource selection, iOS staging/copy failure, Linux Evince invocation and `LD_LIBRARY_PATH` removal, platform converter executable selection, unsupported platforms, and process-start failure. All five test targets passed on Ubuntu, Windows, and macOS in [CI run 46459698706](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/46459698706).
- **T4.6 Facade closure:** implementation, tests, and architecture documentation are complete on PR #18. UiCore retains the stable QML facade/composition-root role; `QPointer` protects selected PlaylistModel lifetime across service reloads; redundant selection notifications are suppressed. Five CTest targets passed on all three platforms in [CI run 46465750778](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/46465750778). Owner squash-merge approval remains.

Use TDD for each behavior change: failing test → minimal implementation → focused suite → regression suite. Group commits by logical work; do not commit every checklist item separately.

### T4 vs T5 test boundary

T4 owns service unit tests, UiCore facade tests, initialization/idempotence, failure semantics, and direct service-to-collaborator contracts. Inject settings, filesystem, catalog, and process-launch dependencies; tests must not use real user settings or launch desktop applications.

T5 must not duplicate T3/T4 unit tests. It verifies assembled flows using temporary workspaces, deterministic media fixtures, and fake audio output:
- QML engine ↔ UiCore: load the compiled EgoApp module and verify initialization, type/context registration, property/signal bindings, and model exposure.
- WorkspaceCoordinator ↔ SdContentModel ↔ PlaylistService ↔ filesystem: verify real collaborators share one workspace and recover coherently from missing/unreadable roots or media removal.
- WAV import ↔ assignment ↔ playback: verify audited import results reach the model/playback path and source/prior-destination preservation holds on failure/cancellation.
- PlaylistModel ↔ SoundCore ↔ SoundPlayer: verify representative playback, source switching, stop, completion, and terminal error propagation.

T4 tests workspace policy in isolation; T5 tests the real collaborators wired together. Physical SD/audio hardware, minimum-OS runtime, signing, and packaging remain separate manual acceptance checks.

## Git history and pull-request workflow
- `dev` is the integration branch; `master` is the release branch.
- Work on short-lived topic branches from `dev`, open PRs targeting `dev`, and squash-merge each logical task. Do not add merge commits to `dev` during normal feature work.
- Delete topic branches after successful merge. Keep direct commits to `dev` for documentation-only maintenance or explicit owner-approved exceptions.
- Do not rewrite `master`. Rewriting `dev` requires explicit owner approval, a backup ref, and verification that the resulting tree preserves the pre-rewrite content.
