# Engineering handoff

> Current engineering checkpoint. Permanent engineering rules live in `AGENTS.md`; approved remaining work lives in `docs/ROADMAP.md`.

**Updated:** 2026-12-15  
**Integration branch:** `dev`  
**Active topic branch:** `feature/dependency-constructor-consolidation`  
**Latest integration:** MIDI settings file boundary from PR #65, followed by the MIDI settings validation/build correction from PR #67 (`224574c2c5102c53a11901716807c4d3246f7f4c`).

## Active work

**Dependency-constructor consolidation — PR #66**

- Consolidates injected `UiCore` construction around one `UiCoreDependencies` bundle.
- Settings store and workspace filesystem are mandatory borrowed collaborators; workspace discovery and access are optional borrowed collaborators. All borrowed collaborators must outlive `UiCore`.
- The translator factory is moved into `LocalizationService`; the default production constructor retains ownership of its adapters and production discovery/access objects.
- `WorkspaceStartupController` keeps separate borrowed and owning construction paths because they express distinct lifetime contracts.

## Validation and known risk

- The pre-rebase PR #66 CI run `49496332414` passed formatting, Windows ARM64, Windows x64, Ubuntu Debug/Release, and Windows Release. macOS 15 Intel failed only in the playlist watcher test: the test required exactly one callback, but macOS delivered two filesystem notifications.
- `QFileSystemWatcher` does not promise a fixed notification count for a sequence of filesystem changes. The test now verifies that changes are reported without asserting a platform-specific exact count; production watcher behavior is unchanged.
- The final CI for the rebased PR #66 is pending. Do not treat source inspection or the previous partial CI run as final validation.

## Next action

Review the final CI for PR #66. If all required jobs pass, squash-merge the PR and delete its topic branch.
