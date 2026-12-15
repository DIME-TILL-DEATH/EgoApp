# Engineering handoff

> Current engineering checkpoint. Permanent engineering rules live in `AGENTS.md`; approved remaining work lives in `docs/ROADMAP.md`.

**Updated:** 2026-12-15  
**Integration branch:** `dev`  
**Working branch:** `feature/midi-settings-file-boundary`  
**Base:** `aa115c1cfa5b7b2a2bd155b43178bd56a549858b`

## Current status

- The latest integration change is present on `dev`.
- Required CI jobs for the latest pull request completed successfully: repository formatting, Windows 11 ARM64, macOS 15 Intel, Windows Server 2022, and Ubuntu 22.04.
- The release-build job was skipped by the workflow.
- MIDI settings binary-format extraction is implemented in [PR #65](https://github.com/DIME-TILL-DEATH/EgoApp/pull/65) on `feature/midi-settings-file-boundary`.
- Repository formatting passed in CI run `2410`; platform build and test jobs are still running. The PR has not been merged.

## Next action

Finish the platform build and regression-test jobs for PR #65 and fix any failures on the topic branch. Wait for owner approval before merging; then choose the next approved item from `docs/ROADMAP.md`.
