# Engineering handoff

> Concise project checkpoint. Permanent engineering rules live in `AGENTS.md`; approved remaining work lives in `docs/ROADMAP.md`.

**Updated:** 2026-12-14  
**Integration branch:** `dev`  
**Active topic branch:** `feature/application-tour`  
**Active PR:** [#59 — Application tour and changelog](https://github.com/DIME-TILL-DEATH/EgoApp/pull/59)

## Latest fix in progress

The active PR additionally fixes:
- Folder imports whose source URL ends with a path separator by normalizing the source path before deriving its folder name.
- SD browser filtering: only WAV files appear in the proxy tree; MP3/MIDI remain available through Add/import workflows.
- Workspace playlist/load issue notifications are connected centrally in Main.qml and displayed in CheckResultWindow.
- Changelog is extracted to ChangelogDialog.qml with bounded rich-text width, wrapping, and scrolling.
- The full SD TreeView accepts drops. Delegate drops retain directory targeting; drops in empty tree space import to SONGS root and display an add-to-SONGS cursor indicator.

CI run `48787512933` failed. Formatting identified two QML layout differences; all platform test jobs failed in `sdcontentmodel_tests` because `QFileSystemModel` can still yield source indexes for MP3/MIDI paths despite `setNameFilters()`. The proxy filter is being hardened to reject non-WAV files explicitly. The WAV-only regression tests already cover both browser/tree access paths. Re-run CI after this correction; do not describe the changes as tested until the updated PR checks finish.
