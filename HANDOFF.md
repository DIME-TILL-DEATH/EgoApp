# Engineering handoff

> Concise project checkpoint. Permanent engineering rules live in `AGENTS.md`; subsystem contracts live in `docs/`.

**Updated:** 2026-12-09  
**Integration branch:** `dev`  
**Active topic branch:** `feature/midi-settings-window` (created from `dev` at `0c50b90bb773214f39646b4e2de2c3f9ff431e8b`)  
**Active PR:** [#51 — feat: add MIDI settings window](https://github.com/DIME-TILL-DEATH/EgoApp/pull/51) (draft; target `dev`)

## Current state

- Current task: implement the approved MIDI settings window on `feature/midi-settings-window`; work directly in the remote GitHub repository, open a PR to `dev`, and validate/fix through GitHub Actions CI. Do not request a local checkout or archive when remote repository and CI tools are available. This workflow is mandatory in `AGENTS.md`.
- User-confirmed requirements: place the entry in the top-level main menu alongside File/Interface/Tools/Help; open a separate `MidiSettingsWindow`; always show the warning: “Настроенные MIDI-команды выполняются только на прошивках EgoGIG версии 1.04.01 и новее.” Firmware compatibility 1.04.01+ is confirmed by the firmware author; do not reopen this question.
- Implementation is now present on the topic branch: `MainApplication/midi/midi_settings.{h,cpp}`, a separate `MidiSettingsWindow.qml`, top-level MIDI menu integration, UiCore workspace wiring, translations, tests, and architecture/roadmap updates.
- The controller reads the two firmware files from the active workspace root. Missing files use in-memory zero defaults and are only created when their respective Save action is used. Existing files must be exact-size valid regular files; reserved bytes are retained. Channel and Program Change values are stored zero-based but presented one-based to match the firmware UI (channels 1–16; Program Change 1–128). Each file is written independently with sibling `QSaveFile`; the two-file pair is not cross-file atomic.
- Added `midi_settings_tests` for the binary layouts, reserved-byte preservation, defaults, malformed/truncated data, one-based UI conversion, setter ranges, dirty-state handling, and non-file save destination. The target is included in the CI build target list.
- UI follow-up requested by the owner: one main-window Save action for both files; replace the 99-row song list with an editable song-number spin box (1–99) and a single reactive mapping editor; reload both files on every open; prompt Save/Discard/Cancel on close when dirty; center and enlarge the permanent compatibility notice.
- Implemented that UI follow-up on the same PR. Added controller reload tests for externally changed files, discarding unsaved in-memory edits on reopen, and invalidating stale state when a reload fails. The window now saves all dirty files from one main Save button; the close confirmation is a separate standard dialog.
- CI validation passed on the latest implementation head: run `48345212109` is green across Ubuntu 22.04 / Qt 6.12, Windows x64 / Qt 6.12, Windows ARM64 / Qt 6.12, macOS 15 / Qt 6.7.3, both Release build jobs, and repository formatting. Each platform test job passed all 20 tests. The QML integration test now resolves the first dynamic Repeater delegate via `itemAt(0)`, checks the content layout, and confirms the window remains within the 520 px compactness limit.
- Latest UI follow-up: size `MidiSettingsWindow` from the content's implicit height, remove the expanding bottom spacer, and keep a regression assertion that the window stays compact. The macOS Qt 6.7.3 integration-test failure is caused by invoking a nonexistent `Button.click()` method; tests now invoke the `clicked` signal directly.
- macOS QML warning investigation: the deprecated implicit `index` parameter in the command ComboBox handler shadowed the Repeater delegate index and could write the selected command type into the wrong command slot. The delegate now aliases its Repeater index as `commandIndex`; ComboBox handlers use explicit JavaScript function parameters. The QML integration test captures engine warnings and verifies the deprecation is absent, and exercises command 0's type update. The test now obtains the first delegate through the named Repeater's `itemAt(0)` before finding its ComboBox.
- The separate `TSMSendMessageToUIServer` messages originate from macOS Text Services Manager via the Cocoa platform layer, rather than the QML engine. Similar reports occur in unrelated Qt-based macOS applications; don't mask them with broad log suppression or remove editable controls absent a reproducible application-level cause. They appear to be platform/input-service diagnostics, not evidence of a MIDI settings failure.

- PR [#50](https://github.com/DIME-TILL-DEATH/EgoApp/pull/50) — workspace startup controller extraction and source-domain layout refactor — was squash-merged into `dev`; CI passed.
- PR [#49](https://github.com/DIME-TILL-DEATH/EgoApp/pull/49) — localization and converter maintenance — was squash-merged into `dev`.
- Main-app translations use the explicit `egogig_mainapp_lupdate` CMake target, with CI invocation, discoverable wrapper strings, and Russian coverage for the current C++/QML sources.
- Translated dynamic strings use `%1` placeholders instead of concatenation.
- SoX cancellation interrupts the active effects flow through its callback; the unused blocking availability probe is removed.
- Removed the unused `WavUtils` forwarding wrapper. Legacy settings migration now names the previous application identifier explicitly.
- Linux manuals use the desktop default PDF handler; Russian locale detection accepts regional variants; the About dialog year is dynamic.
- Roadmap contains only approved future work. Completed implementation history remains in Git/PRs.

## Validation

- PR #51 run `48333687683` (head `553e5bef`) failed on all four test platforms at `uicore_qml_integration_tests::midiSettingsWindowReloadsMappingsAndConfirmsUnsavedClose`: `findChild("midiCommandType0")` from the window did not find the dynamically instantiated Repeater delegate child. `midi_settings_tests` passed (13/13); all other 19/20 Ubuntu tests passed; Linux and Windows Release builds passed. Formatting reported only the C++ test and two QML handler spacing differences.
- Fixes are grouped in commits `3eb3df0`, `f839439`, `c412f0c`, `1cee7ba`, and `86adb05`; the CI-confirmed code/documentation head is `eb0dfc0`. Run `48345212109` completed successfully: formatting passed, all four platform test matrices passed 20/20 tests, and both Linux/Windows Release builds passed.
- PR #50 CI passed (run `48304707334`); squash merge commit: `b9ddf7ae01996bd4068307f2075f396941225c72`.
- PR #49 CI passed: repository formatting, translation catalog synchronization/`lupdate`, Debug/test matrix (Ubuntu, Windows x64, Windows ARM64, macOS), and Release build checks.
- Merge commit: `067f08d10dd21697f2a9f3ee6c640f7ce7ef2747`.

## Project invariants

- Preserve user data and the existing numbered `.ego` format.
- `.ego` media paths are rooted at the selected workspace; a leading slash is a workspace-root marker, never a host-filesystem root.
- Qt Multimedia is the primary audio path; SoX is legacy. Do not modify third-party SoX implementation.
- `WavHeader` is a SoX-independent shared library used by both the main application and legacy converter.
- New behavior follows TDD. Keep tests and affected documentation in the same coherent change.
- Use short-lived topic branches from `dev`, PRs targeting `dev`, and squash merge by default.
- Windows x64 minimum: Windows 10 1809; Windows ARM64 remains experimental. Linux baseline: Ubuntu 22.04.
- CMake minimum: 3.25 for all supported Qt configurations.

## Next action

PR #51 validation is complete and the change is ready for the owner's squash merge into `dev`. Do not merge without the owner's explicit instruction. After merge, verify the `dev` baseline and update the handoff; then continue with the deferred roadmap. After the MIDI PR is merged, resume the deferred refactors. The next planned refactor is item 4: `PlaylistStorage::loadSongs`, `PlaylistModel::insertRows`, and `SoundCore::playEgo`, in that order. Item 5 is automatic playlist-model refresh when directories are created externally under the workspace playlist root, following the event-driven filesystem-watch approach used by `SdContentModel`. Settings abstraction and adapter organization remains item 3; external-tool and localization source layout remains unchanged for now.
