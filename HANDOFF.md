# Engineering handoff

> Current repository state and immediate next action. Repository rules live in `AGENTS.md`; approved future work lives in `docs/ROADMAP.md`.

**Updated:** 2026-12-26  
**Integration branch:** `dev`

## Current state

Beta testing of version 1.2.1 is in progress. The active fix branch separates editor volume controls from neighboring content and keeps the volume-control tour highlight clear of adjacent editor elements.

## Playlist duration feature (topic branch)

Active focus: `feature/playlist-duration` implements active-playlist duration and song count with RIFF PCM metadata, workspace-memory caching, sequential asynchronous reads and no changes to `.ego`. The metadata provider is independent of playlists, and the duration controller owns the cache and asynchronous worker. Song count and duration inputs have separate notifications. CI for the refactored revision and manual validation are outstanding.

Next action: review CI for parser, cache and service tests; fix failures, check formatting and translation generation, then manually verify cold/warm SD access, incomplete media, switching/editing during calculation, and the summary row at minimum window size. Preserve the existing beta validation work below.

## Next action

Validate the volume-control layout and tour highlight visually before merging, including both MEDIA and SONGS, the smallest supported window size, and light/dark palettes. Verify volume and channel controls remain usable. Confirm the Library name-entry dialogs remain free of implicit-width binding-loop warnings and changelog scrolling remains correct. The other dialog presentation fixes still need visual verification (MIDI unsaved-changes confirmation, nested playlist dialogs, Library and SD folder dialogs, workspace discovery, and the conversion progress popup). The Windows maximize/restore behavior also needs manual verification unless already confirmed. Continue collecting beta feedback.

## Working constraints

- Preserve user data and existing file-format/path contracts.
- Keep filesystem and domain logic in C++ services/models rather than QML.
- Respect Qt Model/View index and notification contracts.
- Keep tests focused on backend behavior and representative user actions/input with their expected application/backend effects. Do not test presentation details or QML implementation structure.
- Apply TDD to behavior changes and group related changes into coherent commits, following the repository workflow in `AGENTS.md`.
