# Integration tests (T5)

Integration tests exercise real collaborator wiring across application boundaries. Keep focused unit suites in the parent `tests/` directory; do not duplicate their service and facade contracts.

## Current suites

- `workspace_application_integration_tests` constructs production `UiCore` with real QSettings and filesystem adapters. Isolated temporary settings/workspaces verify initialization, switching, synchronized `PlaylistService`/`SdContentModel` roots, old-model retirement, rejected-switch preservation, and recovery when a previously saved workspace becomes available.
- `uicore_qml_integration_tests` loads the compiled `EgoApp` QML module and verifies the registered `UiCore` singleton, initialization, QML property bindings, signals, and model identity.
- `media_playback_integration_tests` generates a deterministic PCM WAV, imports it through production `SdContentModel`, verifies the imported file and proxy-model entry, assigns its workspace-rooted path to a real persisted `.ego` playlist row, transitions from SD playback to playlist playback, consumes audio through `SoundCore`/`SoundPlayer` using `FakeAudioOutput`, and verifies clean stop. Detailed natural-completion and terminal-output-error cleanup remain covered by `soundcore_tests` to avoid duplicating component lifecycle contracts.

Tests must not depend on a developer's existing settings/workspace, desktop applications, physical SD cards, or physical audio devices. Use deterministic temporary fixtures and fake audio output where playback is involved.
