# Engineering handoff

> Current repository state and immediate next action. Repository rules live in `AGENTS.md`; approved future work lives in `docs/ROADMAP.md`.

**Updated:** 2026-12-26  
**Integration branch:** `dev`

## Current state

Beta testing of version 1.2.1 is in progress. The active fix branch restores the changelog scrollbar (owner reports the appearance is correct) and addresses implicit-width binding-loop warnings in the Library name-entry dialogs.

## Next action

Validate the Library name-entry dialogs in CI and in a running application before merging: creation, rename and song filename entry must work without implicit-width binding-loop warnings. Confirm changelog scrolling and scrollbar clearance remain correct, including idle visibility and short notes. The other dialog presentation fixes still need visual verification (MIDI unsaved-changes confirmation, nested playlist dialogs, Library and SD folder dialogs, workspace discovery, and the conversion progress popup). The Windows maximize/restore behavior also needs manual verification unless already confirmed. Continue collecting beta feedback.

## Working constraints

- Preserve user data and existing file-format/path contracts.
- Keep filesystem and domain logic in C++ services/models rather than QML.
- Respect Qt Model/View index and notification contracts.
- Keep tests focused on backend behavior and representative user actions/input with their expected application/backend effects. Do not test presentation details or QML implementation structure.
- Apply TDD to behavior changes and group related changes into coherent commits, following the repository workflow in `AGENTS.md`.
