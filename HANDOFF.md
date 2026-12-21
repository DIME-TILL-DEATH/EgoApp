# Engineering handoff

> Current repository state and immediate engineering focus. Repository rules live in `AGENTS.md`; approved future work lives in `docs/ROADMAP.md`.

**Updated:** 2026-12-21  
**Integration branch:** `dev`

## Current engineering focus

The legacy WAV converter uses the same Fusion-based system-palette path as the main application: Qt Widgets and Qt Quick Controls both use Fusion, so standard controls and palette-aware QML surfaces follow the active light/dark palette.

The main application uses Fusion for both Qt Widgets and Qt Quick Controls. Fusion follows the active system palette, and custom QML components use the palette of their containing `ApplicationWindow` or control rather than independent `SystemPalette` instances. The application tour card and its controls receive the main window palette explicitly; the Library drag preview and playlist selection states use their owning control palette.

The application uses the native `Qt.labs.platform.MenuBar` on macOS and the Qt Quick Controls `MenuBar` on Windows and Linux. The non-macOS menu is attached through `ApplicationWindow.menuBar` and uses the same Fusion palette path as the rest of the Quick Controls UI.

A QML integration test verifies that the main menu is attached to the appropriate window API on each platform. Another test verifies that the application tour background and text colors track live changes to the owning window palette.

Next actions:
- Review CI results for the platform-specific menu split.
- Verify light and dark appearance on Windows, including the menu bar and its popup menus; confirm that the native macOS menu remains unchanged.

The MVC boundary review remains the next separate workstream described in [ROADMAP.md](docs/ROADMAP.md).

## Working constraints

- Preserve user data and existing file-format/path contracts.
- Keep filesystem and domain logic in C++ services/models rather than QML.
- Respect Qt Model/View index and notification contracts.
- Keep selection, expansion, and navigation state in the view/controller layer.
- Keep tests focused on backend invariants, state transitions, model/view contracts, and collaboration between objects. Do not test exact UI wording, translations, formatting, static QML layout, or source-code text.
- Group related changes into coherent commits and follow the repository branch/PR workflow in `AGENTS.md`.
