# Engineering handoff

> Concise project checkpoint. Permanent engineering rules live in `AGENTS.md`; approved remaining work lives in `docs/ROADMAP.md`.

**Updated:** 2026-12-14  
**Integration branch:** `dev`  
**Active topic branch:** `feature/application-tour`  
**Active PR:** [#59 — Application tour and changelog](https://github.com/DIME-TILL-DEATH/EgoApp/pull/59)

## Latest fix in progress

The active PR additionally fixes:
- Application tour volume guidance separates the two playlist playback controls from the SD-library preview control, highlighting each group independently. The SD browser is described as the SD-card file library.
- Player panels display the player name and current work on separate lines; the work-name line is empty while idle, with more vertical space reserved for the player panel.
- Folder imports whose source URL ends with a path separator by normalizing the source path before deriving its folder name.
- SD browser filtering: WAV tracks and their MIDI sidecar files (`.mid`) appear in the proxy tree; MP3 remains an import-only source format and is converted to WAV.
- Workspace playlist/load issue notifications are connected centrally in Main.qml and displayed in CheckResultWindow.
- Changelog is extracted to ChangelogDialog.qml with bounded rich-text width, wrapping, and scrolling.
- The full SD TreeView accepts drops. Delegate drops retain directory targeting; drops in empty tree space import to SONGS root and display an add-to-SONGS cursor indicator.

CI runs `49240889165` and `49240897149` failed in `sdcontentmodel_tests`: four tests that operate on `.mid` files could not obtain proxy indexes because the previous WAV-only filter hid MIDI sidecars. Repository formatting and both Release builds passed. The firmware source at EgoGIG `main` (`0de5fa0ed97411b39cc1c98e40972767b7006a4f`) confirms that a WAV playlist track has a same-basename `.mid` sidecar which `MidiPlayer` opens automatically. There are no published tags/releases in the firmware repository at the time of this check, so this finding is tied to the inspected `main` commit. The SD browser now exposes both `.wav` and `.mid`, while keeping MP3 import-only. Regression tests assert WAV+MIDI visibility and MP3 exclusion. Re-run CI; do not describe the changes as tested until the updated PR checks finish.
