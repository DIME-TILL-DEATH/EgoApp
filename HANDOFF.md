# Engineering handoff

> Current repository state and immediate next action. Repository rules live in `AGENTS.md`; approved future work lives in `docs/ROADMAP.md`.

**Updated:** 2026-12-26  
**Integration branch:** `dev`

## Current state

Beta testing of version 1.2.1 is in progress. The active fix branch addresses the missing changelog scrollbar after the dialog presentation fixes were integrated into dev.

## Next action

Validate the scrollbar fix in CI and visually on Windows in light and dark themes before merging: long localized changelogs must show a draggable scrollbar with clearance from text, including when idle; short changelogs should not show a scrollbar. The other dialog presentation fixes still need visual verification (MIDI unsaved-changes confirmation, nested playlist dialogs, Library and SD folder dialogs, workspace discovery, and the conversion progress popup). The Windows maximize/restore behavior also needs manual verification unless already confirmed. Continue collecting beta feedback.

## Working constraints

- Preserve user data and existing file-format/path contracts.
- Keep filesystem and domain logic in C++ services/models rather than QML.
- Respect Qt Model/View index and notification contracts.
- Keep tests focused on backend behavior and representative user actions/input with their expected application/backend effects. Do not test presentation details or QML implementation structure.
- Apply TDD to behavior changes and group related changes into coherent commits, following the repository workflow in `AGENTS.md`.
