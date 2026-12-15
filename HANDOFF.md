# Engineering handoff

> Current engineering checkpoint. Permanent engineering rules live in `AGENTS.md`; approved remaining work lives in `docs/ROADMAP.md`.

**Updated:** 2026-12-15  
**Integration branch:** `dev`  
**Active topic branch:** `feature/dependency-constructor-consolidation`  
**Latest integration:** MIDI settings file boundary, squash-merged from PR #65 as `6d9edcedbea2b422ba17522e9c07b1efb12e3d30`.

## Active work

**Dependency-constructor consolidation — PR #66**

- Consolidates injected `UiCore` construction around `UiCoreDependencies`.
- Mandatory settings/filesystem collaborators and optional discovery/access collaborators are borrowed and must outlive `UiCore`; the translator factory is moved into `LocalizationService`.
- Production adapter ownership is unchanged. `WorkspaceStartupController` retains distinct borrowed and owning construction paths because they represent different lifetime contracts.
- Architecture and roadmap documentation are updated on the PR branch. The roadmap contains only approved work not yet implemented; completed MIDI work is intentionally absent.

## Validation status

- PR #66 CI run `49496332414`: repository formatting, Ubuntu Qt 6.12.1, Windows Qt 6.12.1, Windows Release, and Windows ARM64 jobs passed. macOS 15 Intel failed in the pre-existing `playlist_tests::directoryTreeWatcherCoalescesFilesystemEvents` test: the watcher emitted two notifications where the test expected one. The same test failed on the MIDI PR's macOS run; PR #66's `uicore_tests` passed (38/38), as did workspace startup/controller tests.
- PR #65 MIDI-specific tests passed (13/13). The full PR #65 workflow also reported unrelated playlist watcher and platform Release-build failures; those are not MIDI settings test failures. PR #65 was squash-merged after owner approval.
- Re-run/inspect the macOS watcher test separately if a fully green aggregate workflow is required; do not attribute that failure to the dependency-constructor change without further evidence.

## Next action

Investigate the macOS watcher test's duplicate notification behavior and verify PR #66 after any required fixes. Before merging PR #66, refresh its branch against the updated `dev` so it includes the MIDI integration and resolves shared documentation changes. Do not merge without owner approval.
