# Engineering handoff

> Current repository state and immediate engineering focus. Repository rules live in `AGENTS.md`; approved future work lives in `docs/ROADMAP.md`.

**Updated:** 2026-12-20  
**Integration branch:** `dev`  

## Current engineering focus

The next planned work is the MVC boundary review described in [ROADMAP.md](docs/ROADMAP.md). The review covers `SdContentModel`, `LibraryContentProxyModel`, `LibraryContentModel`, SD path access, and `PlaylistModel`.

Keep the review focused on existing responsibility boundaries. Preserve current behavior unless a concrete boundary issue justifies a change. For behavior changes, use TDD and update the affected architecture and subsystem documentation in the same logical change.

## Working constraints

- Preserve user data and existing file-format/path contracts.
- Keep filesystem and domain logic in C++ services/models rather than QML.
- Respect Qt Model/View index and notification contracts.
- Keep selection, expansion, and navigation state in the view/controller layer.
- Keep tests focused on backend invariants, state transitions, model/view contracts, and collaboration between objects. Do not test exact UI wording, translations, formatting, static QML layout, or source-code text.
- Group related changes into coherent commits and follow the repository branch/PR workflow in `AGENTS.md`.
