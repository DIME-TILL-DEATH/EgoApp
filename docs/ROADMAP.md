# Roadmap

This document lists approved work that has not yet been implemented. Completed work is intentionally not repeated here; its implementation and review history remain available in Git commits and pull requests.

## Approved upcoming work

### Final polish and follow-up tasks

- Review all user-facing text for spelling, grammar, and punctuation in every supported language.
- Perform a repository-wide final source-formatting pass:
  - require a blank line between C++ method implementations and between peer QML objects;
  - group class properties, public operations, signals, private helpers, and member state by logical responsibility, without repeatedly alternating access sections;
  - group related operations inside longer methods into meaningful phases (preconditions, preparation, main operation, and state/result updates), separating phases with blank lines while keeping tightly coupled statements together;
  - review the formatter output manually: clang-format/qmlformat provide consistent syntax layout but do not determine logical responsibility.
- Run the repository formatters and the cross-platform build/test CI matrix.

### MVC boundary review and cleanup (deferred)

Return to the model/view/controller boundaries and address the issues identified during the read-only MVC audit. This is a separate deferred follow-up; it is not a request to conduct user testing or to begin a broad architectural rewrite.

Audit findings to revisit:

- **SdContentModel:** separate filesystem/model responsibilities from import, create/delete orchestration, and view-selection state. In particular, reconsider `selectedPath`, `canSetTrack`, and `currentSelectionChanged()`; selection-derived UI state should not be stored in the source model. Keep the model responsible for filesystem entries and their roles, and place operations in the existing application services/managers where appropriate.
- **LibraryContentProxyModel:** remove responsibilities unrelated to filtering/sorting. Revisit `selectedSongPaths()`, `selectedTopLevelPaths()`, `directoryForIndex()`, and `allIndexes()`; selection aggregation and Ctrl+A belong in the view/controller layer, while item attributes such as paths should be exposed through model roles where appropriate.
- **LibraryContentModel:** verify the boundary between tree presentation and `SongLibrary` filesystem/domain operations. Keep model enumeration responsibilities narrow and avoid introducing extra layers without a concrete need.
- **SD path access:** check whether `SDContentManagerView.qml` can obtain paths through an existing `QFileSystemModel` role or a dedicated model role instead of the `pathForIndex()` helper. Preserve the current QML-owned folder expansion state; expansion/collapse is view state and should not be moved into the source model.
- **PlaylistModel:** consider whether filesystem existence checks performed while evaluating roles should be cached and refreshed through model notifications. Treat this as a performance/design follow-up, not a reason for a broad rewrite.

Use the existing architecture as the guide: models expose data and stable roles; proxy models filter and sort; views/controllers own selection, expansion, and navigation state; application services/managers coordinate filesystem and domain commands. Do not remove `Q_INVOKABLE` mechanically—retain appropriate QML-facing commands on a controller/service facade.

Follow TDD for any behavior changes. Add tests for backend invariants, state transitions, model/view contracts, and interactions between collaborating objects; do not add tests that assert exact UI wording or translations. Update the relevant architecture and subsystem documentation as the boundaries are changed.
