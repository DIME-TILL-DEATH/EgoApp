# Engineering handoff

> Concise project checkpoint. Permanent engineering rules live in `AGENTS.md`; approved remaining work lives in `docs/ROADMAP.md`.

**Updated:** 2026-12-11  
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

These changes are pending CI validation. Do not describe them as tested until the updated PR checks finish.
