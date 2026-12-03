# Roadmap candidates

This file contains proposals and the current next workstream. It is not a promise or release schedule. The active task and acceptance evidence are tracked in [HANDOFF.md](../HANDOFF.md).

## Active next workstream

### Windows ARM64 physical-device validation

The native Windows 11 ARM64 CI path now passes Debug/tests and compiles the architecture-matched Release installer with the verified Microsoft VC++ redistributable bundled. The redistributable's signature, version, SHA-256, and file metadata are recorded in its adjacent manifest. PR #27 is ready for owner review and squash merge; after integration, validate installation, runtime skip/upgrade/reboot behavior, and core application workflows on physical Windows 11 ARM64 hardware before changing the experimental support status. See HANDOFF for current CI evidence and the ordered validation checklist.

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
