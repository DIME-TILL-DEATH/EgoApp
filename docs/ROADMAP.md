# Roadmap candidates

This file contains proposals and the current next workstream. It is not a promise or release schedule. Active tasks and acceptance evidence are tracked in [HANDOFF.md](../HANDOFF.md).

## Active next workstream

### Windows Release output staging and build cleanup

Move generated Windows Release staging from the build directory into the existing repository-level `deploy_windows` layout without disturbing tracked installer resources or redistributables, fix the Windows 10 application window icon, and remove the ignored `QtConcurrent::run()` result warning. Linux Release artifact staging through `deploy_linux` is already implemented and is not part of this workstream. See HANDOFF for the concise task list.

## Unscheduled candidates

### macOS App Store workspace authorization

The App Store sandbox build needs an explicit user-selected external workspace and persistent security-scoped bookmark access. A path string alone is not authorization. The converter's file/destination access must be handled in the same design; inherited helper UI must not be assumed to receive the parent's file-panel permissions.

Before implementation, define first-run and missing-bookmark behavior, bookmark lifetime across workspace switches, converter process/file access, and Standalone-vs-App-Store policy. Add TDD coverage for selection, bookmark persistence/resolution, stale/revoked access, failed scope activation, and rollback.

### Firmware-aware naming and capabilities

Investigate filename/folder constraints and feature capabilities against the relevant released EgoGIG firmware tag and current `main`. Do not infer visible UI character support from FatFs configuration alone. Keep folder names distinct from WAV/MIDI basename rules and define conservative behavior for unknown/newer firmware versions.

## Planning rules

- Candidates require explicit owner approval before implementation.
- Inspect current source and relevant firmware tags before making compatibility claims.
- Preserve the existing `.ego` format.
- Implement approved behavior through TDD and update the subsystem source of truth.
