# Engineering handoff

> Current repository state and immediate engineering focus. Repository rules live in `AGENTS.md`; approved future work lives in `docs/ROADMAP.md`.

**Updated:** 2026-12-20  
**Integration branch:** `dev`

## Current engineering focus

The main application uses Fusion for both Qt Widgets and Qt Quick Controls. Fusion follows the active system palette, and custom QML components use the palette of their containing `ApplicationWindow` or control rather than independent `SystemPalette` instances. The application tour card and its controls receive the main window palette explicitly; the Library drag preview and playlist selection states use their owning control palette.

The Windows `Qt.labs.platform.MenuBar` fallback is rendered through Qt Widgets and therefore uses the Fusion Widgets style. The native macOS menu remains platform-rendered.

A QML integration test verifies that the application tour background and text colors track live changes to the owning window palette.

Next actions:
- Review the Windows Qt 6.12, macOS Qt 6.7, and Linux CI results; resolve any build or integration-test failures.
- Verify light and dark appearance on Windows, especially the inactive MEDIA / SONGS tab, menu bar fallback, and application tour.
- If the Windows menu fallback still does not follow the application palette consistently, isolate that platform boundary without changing the native macOS menu.

The MVC boundary review remains the next separate workstream described in [ROADMAP.md](docs/ROADMAP.md).

## Working constraints

- Preserve user data and existing file-format/path contracts.
- Keep filesystem and domain logic in C++ services/models rather than QML.
- Respect Qt Model/View index and notification contracts.
- Keep selection, expansion, and navigation state in the view/controller layer.
- Keep tests focused on backend invariants, state transitions, model/view contracts, and collaboration between objects. Do not test exact UI wording, translations, formatting, static QML layout, or source-code text.
- Group related changes into coherent commits and follow the repository branch/PR workflow in `AGENTS.md`.
