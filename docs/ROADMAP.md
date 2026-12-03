# Roadmap candidates

This file contains proposals and the current next workstream. It is not a promise or release schedule. The active task and acceptance evidence are tracked in [HANDOFF.md](../HANDOFF.md).

## Active next workstream

### Windows ARM64 installer and runtime

Native ARM64 compilation and Qt tests pass in CI. The ARM64 VC++ redistributable is now tracked; CI has been extended to verify its Microsoft signature/version and compile the architecture-matched installer with the runtime bundled. The first CI run and binary manifest are pending, followed by native-device installation/runtime validation. See HANDOFF for the ordered execution plan.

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
