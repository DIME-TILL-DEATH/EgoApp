# Engineering handoff

> Current engineering checkpoint. Permanent engineering rules live in `AGENTS.md`; approved remaining work lives in `docs/ROADMAP.md`.

**Updated:** 2026-12-15  
**Integration branch:** `dev`  
**Active topic branch:** `feature/workspace-startup-discovery-cleanup`  
**Base:** current `dev` at branch creation.

## Active work

**Workspace startup discovery and rollback cleanup**

- Startup now uses the same asynchronous mounted-volume discovery path as manual rediscovery when a saved workspace cannot be activated or no saved workspace exists.
- Saved App Store workspace recovery clears the path and bookmark through one helper before entering selection-required mode when bookmark restoration, validation, or persistence fails.
- Candidate validation remains on the controller thread after the read-only mounted-volume scan; selection and activation continue through the existing workspace transaction.
- Automated regression tests cover asynchronous startup discovery, candidate validation, and saved-bookmark cleanup.

## Validation status

- Source and tests updated on the topic branch.
- CI has not yet run; validation will be reported after the pull request workflow completes.
- Real App Store sandbox relaunch and NSOpenPanel behavior remain owner-side macOS checks.

## Next action

Run repository formatting and inspect the required CI jobs on the pull request. Fix failures on this branch before requesting review.
