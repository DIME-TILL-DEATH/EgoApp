# Roadmap

## Approved future work

### MVC boundary review and cleanup

Review the model/view/controller boundaries and make only the changes justified by the current architecture. This is a focused architectural cleanup, not a broad rewrite.

Areas to inspect:

- **SdContentModel:** separate filesystem/model responsibilities from import, create/delete orchestration, and view-selection state. Reconsider `selectedPath`, `canSetTrack`, and `currentSelectionChanged()`; selection-derived UI state belongs outside the source model. Keep the model responsible for filesystem entries and their roles, and place operations in the existing application services/managers where appropriate.
- **LibraryContentProxyModel:** keep the proxy focused on filtering and sorting. Revisit `selectedSongPaths()`, `selectedTopLevelPaths()`, `directoryForIndex()`, and `allIndexes()`; selection aggregation and Ctrl+A belong in the view/controller layer, while item attributes such as paths should be exposed through model roles where appropriate.
- **LibraryContentModel:** verify the boundary between tree presentation and `SongLibrary` filesystem/domain operations. Keep model enumeration responsibilities narrow and avoid introducing extra layers without a concrete need.
- **SD path access:** check whether `SDContentManagerView.qml` can obtain paths through an existing `QFileSystemModel` role or a dedicated model role instead of the `pathForIndex()` helper. Keep folder expansion state in QML because expansion/collapse is view state.
- **PlaylistModel:** consider whether filesystem existence checks performed while evaluating roles should be cached and refreshed through model notifications. Treat this as a focused performance/design consideration.

Use the existing architecture as the guide: models expose data and stable roles; proxy models filter and sort; views/controllers own selection, expansion, and navigation state; application services/managers coordinate filesystem and domain commands. Do not remove `Q_INVOKABLE` mechanically—retain appropriate QML-facing commands on a controller/service facade.

Follow TDD for behavior changes: add a focused test first, verify that it fails for the intended reason, implement the change, then run the relevant tests. Cover backend invariants, state transitions, model/view contracts, and interactions between collaborating objects. UI tests are limited to representative user actions/input and their expected application/backend effects; do not test colors, styling, exact text, geometry, layout, decorative-element visibility, or QML implementation details. Avoid duplicating backend rules in UI tests. Update the relevant architecture and subsystem documentation alongside any changes.
