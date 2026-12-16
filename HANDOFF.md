# Engineering handoff

> Current engineering checkpoint. Permanent engineering rules live in `AGENTS.md`; approved remaining work lives in `docs/ROADMAP.md`.

**Updated:** 2026-12-16  
**Integration branch:** `dev`  
**Active topic branch:** `feature/library-manager-ui`  
**Latest integration:** PR #70 squash-merged as `c5c10edd71f1aa1cd599ebbbdae9c36b35a1b76e`.

## Completed immediately before this work

**Refresh playlist issue state after CHECK — PR #68**

- Squash-merged to `dev` as `d64556b17372ed6f8d74294e2817b92ac58c3656`.
- CI run #2444 passed repository formatting, Windows x64, Windows ARM64, Ubuntu, and macOS jobs.
- The owner manually confirmed that the repaired-playlist issue state refresh works.

**Media import filename and display compatibility warnings — PR #69**

- Squash-merged to `dev` as `238f7ffe59ac52eb104d16dd640c4e8bdb940b42` (source HEAD `c8ed0d6a9a120fa9305b87a602d1c6a81f170ae4`).
- Reuses the playlist diagnostic display whitelist through a shared media compatibility helper.
- Validates destination names against EgoGIG filesystem constraints and reports display-only compatibility warnings without deleting source files.
- Added regression coverage for WAV/MIDI imports, unsupported characters, FAT-forbidden characters, path length, and mixed success/failure imports.

## Reusable .ego song library backend — PR #70

- Squash-merged to `dev` as `c5c10edd71f1aa1cd599ebbbdae9c36b35a1b76e`.
- Implements workspace-level `LIBRARY/` storage with nested directories and user-defined `.ego` filenames.
- Playlist → Library and Library → Playlist are copy-only. Neither source record is removed or renamed.
- Rejects traversal, symlink components, malformed records, invalid playlist state, and destination filename collisions without overwriting.
- Library-to-playlist insertion uses existing playlist numbering and transactional persistence.
- Successful copies are read back and validated.
- Added backend regression tests for source preservation, insertion position, collisions, traversal, and malformed records.
- Updated `docs/architecture/SONG_LIBRARY.md` and `docs/architecture/PLAYLISTS.md`.
- CI run [49664621828](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/49664621828) passed all seven jobs: repository formatting, Windows x64 Debug/Release, Ubuntu Debug/Release, Windows ARM64 Debug/installer, and macOS Intel Debug.

## Library manager implementation in progress

- Documentation plan PR #71 was squash-merged to `dev` as `b8033faf7862c2fbf476607ca8867f68247c2361`; CI was intentionally not awaited because this was documentation-only work.
- Created `feature/library-manager-ui` from the updated `dev`.
- First TDD increment: added `soundPlayerSupportsDistinctLibraryPlaybackState` and introduced the `PlayLibrary` source state in `SoundPlayer`, with independent track-1/track-2 gain, channel-enable, and mute configuration. The generic two-stream decoder/mixer is reused; no second audio engine was introduced.
- Second TDD increment: added SoundCore Library target identity, explicit play/pause toggling keyed by library identity and both track paths, Library song label, duration/position routing, and cleanup on stop/source switch. Added `libraryPlaybackHasIndependentIdentityAndTogglesOnlyForTheSameSong` to `soundcore_tests`.
- The SoundCore identity/progress increment is implemented. A third increment adds independently persisted Library track-1/track-2 gain, channel-enable, and mute settings, with regression coverage for isolation from playlist EGO settings. These latest changes await CI validation. Library repository/model/controller, navigation context, and QML UI remain to be implemented.

## Current planning work

- Playback architecture was audited on the merged `dev`: `SoundPlayer` currently exposes only `Idle`, `PlaySd`, and `PlayEgo`; `SoundCore` tracks playlist EGO and SD WAV identities; volume state distinguishes two EGO tracks from one SD track; and `EditorNavigationController` has only playlist and SD-tree contexts.
- The two-stream decoder/mixer pipeline is already generic and should be reused. Library needs a third logical playback state/identity plus independent persisted track-1/track-2 volume, channel-enable, and mute settings, without creating a second playback engine.
- The approved UI behavior and implementation phases are in `docs/ROADMAP.md`. Playlist remains single-select; Library alone gets extended selection. Group Library → Playlist copies are partial-success operations; the error report appears only if any item fails. Playlist → Library remains a single-record operation with a per-copy Yes/No overwrite prompt.
- Drag'n'drop in both directions between Library and Playlist is a desired enhancement, subject to an upfront complexity audit of the existing drag'n'drop mechanisms. The explicit copy-arrow controls remain available regardless.
- A priority-0 follow-up is to investigate and fix why dropping items directly into the `SDContentManager` window/pane currently does not work. The roadmap records the investigation scope and regression expectations.
- After Library UI is complete, perform the five follow-up tasks at the end of `docs/ROADMAP.md` (including the priority-0 SDContentManager drag'n'drop investigation).

## Next action

Continue the TDD phases in `docs/ROADMAP.md`, beginning with SoundCore's Library playback target and independent persisted controls, then implement the Library repository/model/controller. Keep all implementation changes on `feature/library-manager-ui`; open a PR to `dev` when the coherent feature is ready for review. CI is not a prerequisite for this documentation-only integration; run the full CI matrix for the implementation PR.
