# Engineering handoff

> Current repository state and immediate next action. Repository rules live in `AGENTS.md`; approved future work lives in `docs/ROADMAP.md`.

**Updated:** 2026-12-30  
**Integration branch:** `dev`

## Current state

Beta testing targets version 1.2.3. The monitoring topic branch supports independent Stereo/Dual Mono settings for both tracks in Playlist and SONGS and exposes them in both main menu implementations.

## Next action

Review the two-track monitoring topic branch, including CI, independent per-source and per-track persistence, menu synchronization, real audio output and the two-, three- and four-fader layouts at the minimum window size in both editors. Check switching modes during playback and after restarting the application. In particular, drag the central splitter to both limits, switch MEDIA/SONGS and enable each Dual Mono mode at the minimum window width; confirm the neighboring editor remains unobstructed and Library-to-Playlist drag-and-drop still works.


For active-playlist duration, verify cold/warm SD access, incomplete media, switching/editing during calculation, and the summary row at minimum window size. Check combined integration CI and formatting/translation generation.

Validate the volume-control layout and tour highlight visually before merging, including both MEDIA and SONGS, the smallest supported window size, and light/dark palettes. Verify volume and channel controls remain usable. Confirm the Library name-entry dialogs remain free of implicit-width binding-loop warnings and changelog scrolling remains correct. The other dialog presentation fixes still need visual verification (MIDI unsaved-changes confirmation, nested playlist dialogs, Library and SD folder dialogs, workspace discovery, and the conversion progress popup). The Windows maximize/restore behavior also needs manual verification unless already confirmed. Continue collecting beta feedback.

## Working constraints

- Preserve user data and existing file-format/path contracts.
- Keep filesystem and domain logic in C++ services/models rather than QML.
- Respect Qt Model/View index and notification contracts.
- Keep tests focused on backend behavior and representative user actions/input with their expected application/backend effects. Do not test presentation details or QML implementation structure.
- Apply TDD to behavior changes and group related changes into coherent commits, following the repository workflow in `AGENTS.md`.
