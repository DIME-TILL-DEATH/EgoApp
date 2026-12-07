# Roadmap

### Application onboarding and changelog

Implement a lightweight, informational application tour using native Qt Quick/QML capabilities. Prefer a Spotlight-style presentation: dim the application around the current target, highlight the relevant interface area, and show a concise explanatory card. Keep the implementation proportionate; do not add a third-party tour dependency or unnecessary abstractions.

**Tour content and presentation:**
- The tour is informational only. It must not require the user to perform actions, change application state, select a workspace, create playlists, or add media.
- It must remain useful on a first launch when the workspace, playlists, and SD-card content are empty. Highlight persistent interface controls and panels, never individual playlist entries or files whose presence depends on user data.
- Explain the workspace selector and its role.
- Explain the playlist area as the place where songs in the selected playlist are displayed and managed.
- Explain the SD-card area as the place where files and folders are displayed and managed, including adding WAV/MIDI files and folders.
- Explain the audio controls and playback area, and point out the Help menu and available help resources.
- Place a short explanatory heading/label above the highlighted playlist and SD-card areas where practical; use the tour card for the fuller description.
- Use the same content and behavior whether the tour is started automatically or replayed manually. Do not create demo content or otherwise modify user data.

**Qt/QML implementation direction:**
- Build the Spotlight presentation from Qt Quick facilities available at the project's minimum Qt version (Qt 6.7): `Overlay.overlay`, `Popup`, ordinary `Rectangle` items for dimming/highlighting, coordinate mapping such as `mapToItem()`, and standard Qt Quick animations.
- A four-rectangle dimming layer around a rectangular target is preferred for the initial implementation; avoid introducing shader/effect dependencies unless implementation evidence shows they are necessary.
- Keep the tour presentation and step sequence in QML unless source inspection reveals a concrete need for C++ support. Recalculate target geometry when the window layout changes and keep the tour card within the window.

**Onboarding behavior:**
- Show the tour on the first application launch.
- Persist onboarding state and the automatic-tour preference using the existing `QSettings` mechanism.
- Track tour completion separately from the user's preference to disable automatic display; disabling the tour must not be treated as completing it.
- Allow the user to disable automatic display at any time.
- Keep manual tour launch available at all times through **Help → Start Tour**, including after the tour has been completed or automatic display has been disabled.
- A manual replay must not silently re-enable automatic display or reset the completion state.

**Changelog behavior:**
- Persist the last acknowledged application version using `QSettings`.
- On startup, compare the stored version with the current application version.
- Show the changelog when a previously acknowledged version is older than the current version.
- Update the stored version only after the changelog has been acknowledged, not merely when the application starts.
- Handle missing version information (first installation), equal versions, and version downgrades explicitly. A first installation should use the onboarding flow rather than presenting an upgrade changelog.

Before implementation, inspect the existing application settings and startup lifecycle. Define the meaning of dismissing an unfinished tour, the changelog content source and presentation, and the interaction between onboarding and version-update notifications.

Use TDD for state transitions, startup decisions, and any geometry/visibility behavior that can be tested reliably. Update relevant documentation alongside implementation.

### Меню настройки MIDI

Изучить, какие настройки MIDI доступны в устройстве, и разработать отдельное окно, позволяющее их настроить. В окне должно быть предупреждение, начиная с какой версии прошивки доступны эти настройки.

### macOS App Store workspace authorization

The App Store sandbox build needs an explicit user-selected external workspace and persistent security-scoped bookmark access. A path string alone is not authorization. The converter's file/destination access must be handled in the same design; inherited helper UI must not be assumed to receive the parent's file-panel permissions.

Before implementation, define first-run and missing-bookmark behavior, bookmark lifetime across workspace switches, converter process/file access, and Standalone-vs-App-Store policy. Add TDD coverage for selection, bookmark persistence/resolution, stale/revoked access, failed scope activation, and rollback.

### Firmware-aware naming and capabilities

Investigate filename/folder constraints and feature capabilities against the relevant released EgoGIG firmware tag and current `main`. Do not infer visible UI character support from FatFs configuration alone. Keep folder names distinct from WAV/MIDI basename rules and define conservative behavior for unknown/newer firmware versions.


### Remaining review candidates not covered by the approved stages

The following performance concerns are deliberately kept outside the current execution sequence. Validate them against current code and measure before proposing an implementation; they are not approved work packages.

#### Performance follow-up

- **Filesystem work in playlist `data()`:** media-presence roles perform filesystem checks while data is queried. Measure the impact on realistic long playlists and slower/removable SD media before selecting a cache strategy. Any cache must be invalidated on workspace changes and filesystem watcher events, and must not make stale availability state authoritative.
- **Audio callback allocations and locking:** the review reports two `QByteArray` allocations and a mutex in `AudioMixer::readData()`. Treat this as a real-time-path concern, but profile and inspect the callback contract before redesigning it. Prefer bounded/preallocated buffers and a synchronization design that avoids blocking the audio callback.

New feature work is scoped when requested. Before implementation, agree on the goal, user-visible behavior, acceptance criteria, compatibility constraints, and validation strategy. Use TDD for new behavior and update the relevant subsystem documentation in the same coherent change.

Keep this file focused on future approved work only. Completed implementation plans, historical stage details, CI evidence, and session checkpoints belong in Git history or the current [engineering handoff](../HANDOFF.md), not in the active roadmap.
