# Roadmap

### Application onboarding and changelog

Implement a lightweight application onboarding experience, preferably as an interactive step-by-step tour using native Qt/QML capabilities. Keep the implementation and architecture proportionate to the feature; avoid heavyweight dependencies and unnecessary abstractions.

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

Before implementation, inspect the existing application settings and startup lifecycle. Define the onboarding steps, the meaning of dismissing an unfinished tour, the changelog content source and presentation, and the interaction between onboarding and version-update notifications.

Use TDD for state transitions and startup decisions. Update relevant documentation alongside implementation.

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
