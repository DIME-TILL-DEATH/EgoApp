# Engineering handoff

> Current repository state and immediate next action. Repository rules live in `AGENTS.md`; approved future work lives in `docs/ROADMAP.md`.

**Updated:** 2026-12-21  
**Integration branch:** `dev`

## Current state

A beta-test version of EgoApp is being released. The current development cycle is paused while users run the beta and report their results.

## Next action

Resume development after the user test runs have been completed and their feedback has been reviewed. Use the findings to determine and prioritize the next implementation work.

## Working constraints

- Preserve user data and existing file-format/path contracts.
- Keep filesystem and domain logic in C++ services/models rather than QML.
- Respect Qt Model/View index and notification contracts.
- Keep tests focused on backend behavior and representative user actions/input with their expected application/backend effects. Do not test presentation details or QML implementation structure.
- Apply TDD to behavior changes and group related changes into coherent commits, following the repository workflow in `AGENTS.md`.
