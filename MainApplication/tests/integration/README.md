# Integration tests (T5)

Integration tests exercise real collaborator wiring across application boundaries. Keep focused unit suites in the parent `tests/` directory; do not duplicate their service and facade contracts.

## Current suites

- `workspace_application_integration_tests` constructs the production `UiCore` with its real QSettings and filesystem adapters. It uses isolated temporary settings/workspaces to verify that workspace initialization and switching update `PlaylistService` and `SdContentModel` consistently, that old playlist models are retired, and that a rejected workspace switch preserves the active models and persisted preference.

Tests must not depend on a developer's existing settings/workspace, desktop applications, physical SD cards, or physical audio devices. Use deterministic temporary fixtures and fake audio output where playback is involved.
