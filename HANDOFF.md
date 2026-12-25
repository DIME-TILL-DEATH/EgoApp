# Engineering handoff

> Current repository state and immediate next action. Repository rules live in `AGENTS.md`; approved future work lives in `docs/ROADMAP.md`.

**Updated:** 2026-12-25  
**Integration branch:** `dev`

## Current state

Beta testing is in progress. The active fix branch addresses the reported disabled Windows main-window maximize button and prepares version 1.2.1.

## Next action

Validate the fix in CI and manually on Windows, including maximizing and restoring the main window. Continue collecting beta feedback.

## Working constraints

- Preserve user data and existing file-format/path contracts.
- Keep filesystem and domain logic in C++ services/models rather than QML.
- Respect Qt Model/View index and notification contracts.
- Keep tests focused on backend behavior and representative user actions/input with their expected application/backend effects. Do not test presentation details or QML implementation structure.
- Apply TDD to behavior changes and group related changes into coherent commits, following the repository workflow in `AGENTS.md`.
