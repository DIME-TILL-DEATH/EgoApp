# Engineering handoff

> Concise project checkpoint. Permanent engineering rules live in `AGENTS.md`; subsystem contracts live in `docs/`.

**Updated:** 2026-12-10  
**Integration branch:** `dev`  
**Active topic branch:** `refactor/playlist-functions`  
**Active PR:** [#52](https://github.com/DIME-TILL-DEATH/EgoApp/pull/52)

## Current state

- Active implementation: roadmap item 3, refactoring playlist loading, row insertion, and playlist playback request handling. PR #52 targets `dev`.
- MIDI Settings Window is complete and squash-merged via [PR #51](https://github.com/DIME-TILL-DEATH/EgoApp/pull/51) into `dev`.
- Squash merge commit: `47952324ddabc5ad3419f5174d0882f06e028c37` (`feat: add MIDI settings window (#51)`).
- The feature adds a top-level MIDI menu and dedicated `MidiSettingsWindow`; it reads/writes firmware `ctrl.ego` (32 bytes) and `midi_map.ego` (256 bytes) in the active workspace root.
- The controller validates exact file layouts and defined values, preserves reserved bytes, rejects symlinks/malformed files, uses in-memory zero defaults for missing files, and saves each file independently through sibling `QSaveFile` transactions. The pair is not cross-file atomic.
- The UI has one Save action, song selector 1–99, reactive mapping controls, reload-on-open behavior, Save / Discard / Cancel close confirmation, and a permanently visible centered firmware compatibility notice for EgoGIG 1.04.01+.
- Regression coverage includes binary layout/persistence and QML interaction/reload/unsaved-close behavior. The QML integration test resolves the dynamic Repeater delegate through `itemAt(0)`.
- The last full CI run before merge, [48351684483](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/48351684483), passed: Ubuntu 22.04, Windows x64, Windows ARM64, and macOS 15 each passed all 20 tests; Linux and Windows Release builds and repository formatting passed.
- The deprecated implicit QML `index` handler warning was fixed and regression-tested. macOS `TSMSendMessageToUIServer` diagnostics were assessed as Cocoa/Text Services Manager messages without evidence of an application-level MIDI failure; do not mask them globally.
- Roadmap item 1 (MIDI settings window) has been completed and removed from `docs/ROADMAP.md`; remaining approved work is renumbered there.

## Validation

- PR #51: all four platform test matrices passed 20/20 tests; formatting and both Release build jobs passed in CI run `48351684483`.
- Squash merge verified: PR #51 is closed with `merged=true`; merge commit `47952324ddabc5ad3419f5174d0882f06e028c37`.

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

Finish review and CI for PR #52, then squash-merge it into `dev` after all required checks pass. The completed refactor separates `PlaylistStorage::loadSongs` into focused enumeration/name/read/parse helpers, isolates temporary row-insertion planning from model notifications and persistence, and separates `SoundCore::playEgo` request validation/path resolution from playback-state mutation. Existing public APIs, numbered `.ego` format, and workspace-rooted media-path contract remain unchanged.

The next playlist task is roadmap item 3: event-driven refresh when directories are created externally under the workspace playlist root or nested playlist directories, following the `SdContentModel` watcher approach. Settings abstraction and adapter organization remains roadmap item 2 and is not included in PR #52. External-tool and localization source layout remains unchanged for now.
