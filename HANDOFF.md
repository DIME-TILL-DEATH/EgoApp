# Engineering handoff

> Concise project checkpoint. Permanent engineering rules live in `AGENTS.md`; approved remaining work lives in `docs/ROADMAP.md`.

**Updated:** 2026-12-11  
**Integration branch:** `dev`  
**Active topic branch:** `feature/application-tour`  
**Active PR:** [#59 — Application tour and changelog](https://github.com/DIME-TILL-DEATH/EgoApp/pull/59)

## Current state

The recent integration/verification batch is complete. The owner confirms all three items below have been checked on their target platforms and integrated:

- **WAV import progress — PR #56:** merged into `dev`. Uses one real decode progress bar and changes the status text to file saving during synchronous WAV header finalization/flush/atomic commit. The extra save progress bar and worker-thread/QObject-affinity machinery were removed because QSaveFile exposes no meaningful save percentage. A slow filesystem commit can briefly block the UI.
- **Native platform menu — PR #57:** merged into `dev`. Uses `Qt.labs.platform.MenuBar` with `QApplication` for the Widgets fallback; the application UI remains QML. macOS and Linux runtime behavior has been manually verified.
- **macOS Universal App Checker:** integrated directly into `dev` in commit [`305ac4d`](https://github.com/DIME-TILL-DEATH/EgoApp/commit/305ac4d4e8672f1865bac546dfc052ba30afa7dc). `scripts/check_macos_universal_app.py` recursively checks Mach-O images and embedded static archives in an `.app` bundle for both `arm64` and `x86_64`. Unit tests use mocked `file`/`lipo` commands; the owner confirms the checker was also run successfully against a real packaged macOS app.

The latest `dev` CI run for the universal-app-checker commit is [#48753365961](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/48753365961). At the time this handoff was refreshed, formatting had passed, the four platform test jobs were still running, and the optional Release build matrix job was skipped by workflow configuration. Do not describe that run as green until GitHub reports completion.

## Previously completed work

- MIDI Settings Window — [PR #51](https://github.com/DIME-TILL-DEATH/EgoApp/pull/51), including binary layout/persistence and QML interaction/reload/unsaved-close regression coverage. CI run [#48351684483](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/48351684483) passed all four platform test matrices (20/20 tests each), formatting, and both Release build jobs.
- Playlist refactor — [PR #52](https://github.com/DIME-TILL-DEATH/EgoApp/pull/52).
- External playlist directory discovery — [PR #53](https://github.com/DIME-TILL-DEATH/EgoApp/pull/53).
- External playlist rename/deletion reconciliation — [PR #54](https://github.com/DIME-TILL-DEATH/EgoApp/pull/54), including preservation of unchanged models and active selection/model state. CI run [#48553969951](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/48553969951) passed macOS 15 Intel, Ubuntu 22.04, Windows Server 2022, Windows 11 ARM64, and repository formatting.
- Playlist-manager double-click activation — [PR #55](https://github.com/DIME-TILL-DEATH/EgoApp/pull/55). Single-click remains selection; double-click and the Select button share the activation path. CI run [#48576406507](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/48576406507) passed.

## Remaining approved roadmap

See [`docs/ROADMAP.md`](docs/ROADMAP.md) for the full specifications and acceptance criteria. The remaining large workstreams are:

1. **Onboarding and release communication:** implement the informational first-run application tour and version-aware changelog. This includes first-run/upgrade decision logic, tour completion versus auto-display preference, manual replay through Help, unfinished-tour dismissal semantics, and notification precedence.
2. **Settings abstraction and adapter organization:** isolate settings persistence behind a dedicated settings module while preserving all existing QSettings identifiers, keys, values, startup behavior, workspace rollback policy, and localization behavior.

The roadmap's external-playlist-directory refresh item is complete and has been moved into the completed section. Do not treat it as outstanding work.

## Project invariants

- Preserve user data and the existing numbered `.ego` format.
- `.ego` media paths are rooted at the selected workspace; a leading slash is a workspace-root marker, never a host-filesystem root.
- Qt Multimedia is the primary audio path; SoX is legacy. Do not modify third-party SoX implementation.
- `WavHeader` is a SoX-independent shared library used by both the main application and legacy converter.
- New behavior follows TDD. Keep tests and affected documentation in the same coherent change.
- Use short-lived topic branches from `dev`, PRs targeting `dev`, and squash merge by default.
- Windows x64 minimum: Windows 10 1809; Windows ARM64 remains experimental. Linux baseline: Ubuntu 22.04.
- CMake minimum: 3.25 for all supported Qt configurations.

## Application tour implementation checkpoint

The approved behavior is now fixed:
- First automatic launch shows the tour even though **Don’t show automatically** defaults to checked.
- Tour completion and the automatic-display preference are stored independently in QSettings.
- Closing before the final step does not mark completion; a later automatic launch restarts from step one.
- Help → Start application tour always works. Manual replay does not reset completion or alter the checkbox preference.
- The tour is informational and does not create/select workspaces or change playlists/media. It is activated before the first-run workspace discovery window is allowed to appear, so a new user can see the tour before selecting a workspace.
- The spotlight target bounds react to target geometry changes and window resizing. The workspace card is positioned immediately below its selector; the playback step highlights all three volume controls (T1, T2, and WAV).
- The changelog is deferred while the tour is active or remains incomplete; dismissing the tour cannot cause the changelog to jump ahead of it.
- A missing changelog acknowledgement baseline makes the current release notes eligible on both clean first launch and upgrade. Once the tour is completed, the changelog appears even if workspace selection is still pending; workspace discovery waits until the changelog is acknowledged or dismissed.
- An acknowledged older application version triggers the changelog. The stored version advances only when the user acknowledges the changelog. If both tour and changelog are due, the tour is shown first and changelog remains pending.

The tour copy contains no reminders that actions are unavailable during the overview. The playback spotlight covers all three volume controls, and the workspace card is placed directly below its selector. The final tour card is centered in the application window. Tour descriptions and localized changelog bodies are stored as JSON/HTML Qt resources under `MainApplication/resources/onboarding/`, loaded by `OnboardingContent`, and covered by `onboardingcontent_tests`. The first tour message explicitly introduces the tour. The changelog dialog now uses a highlighted border and scrollable rich text. The 1.2.0 release notes are included in English and Russian; a missing acknowledgement baseline now makes them eligible after the tour. The default main-window size is 75% of the available screen in each dimension. The SD browser displays only WAV files; the Add dialogs and recursive folder drops can still import WAV/MP3/MIDI while preserving subfolder layout.

Implementation is being developed on `feature/application-tour` and reviewed in [PR #59](https://github.com/DIME-TILL-DEATH/EgoApp/pull/59). The first CI attempt identified formatting-only failures in the new C++/QML files; formatting was corrected in commit `34b681d`. The first complete CI run exposed two integration issues: the QML singleton class was declared final (Qt's generated QQmlElement subclasses it), and onboardingpolicy_tests was registered with CTest but omitted from the CI build target list. Both are corrected in the current head. Windows incremental-build failure was a consequence of the same QML compile error. A fresh complete CI run is required. A subsequent startup-order fix is included in commit `a7e6632`, and target-geometry tracking in `f6a9e52`; the final head must be validated. Runtime/manual validation is also outstanding.

## Next action

Verify the latest PR #59 head with a complete CI run, fix any compile/test/formatting failures on the same branch, and manually validate first-run, dismissal, Help replay, and changelog behavior on desktop platforms. Do not merge without owner approval.
