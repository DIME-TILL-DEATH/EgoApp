# Engineering handoff

> Current engineering checkpoint. Permanent engineering rules live in `AGENTS.md`; approved remaining work lives in `docs/ROADMAP.md`.

**Updated:** 2026-12-15  
**Integration branch:** `dev`  
**Active corrective branch:** `fix/midi-settings-validation-build` (PR #67)  
**Parallel feature branch:** `feature/dependency-constructor-consolidation` (PR #66)  
**Latest integration:** MIDI settings file boundary, squash-merged from PR #65 as `6d9edcedbea2b422ba17522e9c07b1efb12e3d30`.

## PR #67 — MIDI settings build follow-up

- Fixed both save-path validation-message calls to use the `MidiSettingsController` instance method.
- Centralized the MIDI settings source list for UiCore-related test targets and ensured `midi_settings_file_tests` is built by CI.
- CI run `49525654567` passed repository formatting, Windows ARM64, Windows x64, macOS 15 Intel, and Ubuntu 22.04. The Release matrix was skipped by workflow conditions.
- The branch must be synchronized with the latest `dev` before its separate squash merge.

## PR #66 — Dependency-constructor consolidation

- Consolidates injected `UiCore` construction around `UiCoreDependencies`.
- Mandatory settings/filesystem collaborators and optional discovery/access collaborators are borrowed and must outlive `UiCore`; the translator factory is moved into `LocalizationService`.
- Production adapter ownership is unchanged. `WorkspaceStartupController` retains distinct borrowed and owning construction paths because they represent different lifetime contracts.
- PR #66 remains independent from the MIDI correction and must be refreshed against `dev` after PR #67 is integrated.
- Last known CI run `49496332414`: formatting and all non-macOS jobs passed. macOS 15 Intel failed in `playlist_tests::directoryTreeWatcherCoalescesFilesystemEvents` because two watcher notifications arrived where the test expected one. UiCore and workspace-specific tests passed.

## Next actions

- Synchronize PR #67 with `dev`, verify its diff, then squash-merge it separately.
- Refresh PR #66 onto the resulting `dev`, verify that its diff contains only dependency-constructor changes, and rerun CI.
- Investigate the macOS watcher test failure separately; do not change watcher behavior as part of the MIDI fix.
- Do not merge PR #66 until its refreshed CI is green. After integration, the feature branches can be deleted.
