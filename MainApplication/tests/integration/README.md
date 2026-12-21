# Integration tests (T5)

Integration tests exercise real collaborator wiring across application boundaries. Keep focused unit suites in the parent `tests/` directory; do not duplicate their service and facade contracts.

## Current suites

- `workspace_application_integration_tests` constructs production `UiCore` with real QSettings and filesystem adapters. Isolated temporary settings/workspaces verify initialization, switching (including a destination with no playlists), synchronized `PlaylistService`/`SdContentModel` roots, old-model retirement, rejected-switch preservation, recovery when a previously saved workspace becomes available, immediate playlist refresh after an app-owned media deletion, and external playlist-directory discovery without replacing the active model or invalidating its persistent song index.
- `uicore_qml_integration_tests` loads the compiled `EgoApp` QML module and covers representative functional flows: playlist activation by double-click, workspace discovery, MIDI mapping reload and unsaved-change decisions, and propagation of workspace changes into the models. It deliberately avoids assertions about colors, layout, styling, exact UI copy, and QML implementation details.
- `media_playback_integration_tests` generates a deterministic PCM WAV, imports it through production `SdContentModel`, verifies the imported file and proxy-model entry, assigns its workspace-rooted path to a real persisted `.ego` playlist row, and plays it through `SoundCore`/`SoundPlayer` using `FakeAudioOutput`.

Tests must not depend on a developer's existing settings/workspace, desktop applications, physical SD cards, or physical audio devices. Use deterministic temporary fixtures and fake audio output where playback is involved.
