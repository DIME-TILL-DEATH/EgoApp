# Engineering handoff

> Current repository state and immediate engineering focus. Repository rules live in `AGENTS.md`; approved future work lives in `docs/ROADMAP.md`.

**Updated:** 2026-12-20  
**Integration branch:** `dev`

## Current engineering focus

Unify application color-scheme selection and palette propagation across Qt Quick Controls and custom QML components. The application must consistently follow the active system light/dark color scheme on supported platforms, with a single application-level source of palette colors. Avoid per-component platform checks or independent system-palette lookups.

The Windows `Qt.labs.platform.MenuBar` fallback is a separate Qt Widgets/native-platform boundary. Preserve the native macOS menu. Change menu styling only if it can be done without compromising native macOS behavior; otherwise keep that work explicitly out of the current implementation.

Next actions:
- Establish the application color scheme before QML engine/component creation and ensure Qt Quick Controls use it consistently.
- Replace component-local/system palette access where it bypasses the application palette; make the application tour card use the same palette as the main window.
- Audit custom QML colors and palette usage for inconsistent sources; retain semantic colors only where they represent status/meaning rather than theme.
- Add focused regression coverage for the application color-scheme/palette contract without asserting static QML layout or exact presentation details.
- Validate on Windows Qt 6.12 and macOS Qt 6.7 through CI; inspect runtime behavior where CI can provide evidence.

The MVC boundary review remains the next separate workstream described in [ROADMAP.md](docs/ROADMAP.md).

## Working constraints

- Preserve user data and existing file-format/path contracts.
- Keep filesystem and domain logic in C++ services/models rather than QML.
- Respect Qt Model/View index and notification contracts.
- Keep selection, expansion, and navigation state in the view/controller layer.
- Keep tests focused on backend invariants, state transitions, model/view contracts, and collaboration between objects. Do not test exact UI wording, translations, formatting, static QML layout, or source-code text.
- Group related changes into coherent commits and follow the repository branch/PR workflow in `AGENTS.md`.
