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

The earlier MIDI visibility fix was validated against EgoGIG source at `main` (`0de5fa0ed97411b39cc1c98e40972767b7006a4f`): a WAV playlist track can have a same-basename `.mid` sidecar which `MidiPlayer` opens automatically. The SD browser exposes both `.wav` and `.mid`, while keeping MP3 import-only.

The CI run for commit `9e04346c93e5c62538835ea3ac0cea247deeb7b6` exposed a more fundamental regression: the previous edit accidentally replaced the entire `sdcontentmodel_tests.cpp` translation unit with only the new test function. Consequently all four Qt test builds failed because the Qt includes, test class, helpers, and other test cases were missing; the formatting job also failed. The two Release packaging jobs passed, but they do not compile the test target. The test source has now been restored from its parent commit `061951920e01e643bcf4db12ff57751b2889552d`, with only the intended MIDI fixture addition applied. CI must be rerun and all Debug test jobs plus formatting must pass before this change is considered validated.
