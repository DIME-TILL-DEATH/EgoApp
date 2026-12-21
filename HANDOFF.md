# Engineering handoff

> Current repository state and immediate engineering focus. Repository rules live in `AGENTS.md`; approved future work lives in `docs/ROADMAP.md`.

**Updated:** 2026-12-21  
**Integration branch:** `dev`

## Current engineering focus

Implement persistence of the last active playlist independently for each workspace. The saved value is the playlist's workspace-relative identifier, scoped by the normalized absolute workspace path. Startup and successful workspace switches restore the saved playlist when it still exists and otherwise select the first available playlist.

Next actions:
- Complete the focused UiCore regression tests and implementation.
- Open a PR to `dev` and validate it with GitHub Actions.

## Working constraints

- Preserve user data and existing file-format/path contracts.
- Keep filesystem and domain logic in C++ services/models rather than QML.
- Respect Qt Model/View index and notification contracts.
- Keep selection, expansion, and navigation state in the view/controller layer.
- Keep tests focused on backend invariants, state transitions, model/view contracts, and collaboration between objects. Do not test exact UI wording, translations, formatting, static QML layout, or source-code text.
- Group related changes into coherent commits and follow the repository branch/PR workflow in `AGENTS.md`.
