# Engineering handoff

> Current engineering checkpoint. Permanent engineering rules live in AGENTS.md; approved remaining work lives in docs/ROADMAP.md.

**Updated:** 2026-12-15  
**Integration branch:** dev  
**Active topic branch:** fix/refresh-playlist-issues-on-check  
**Baseline:** dev at 257792b486f2676a40abe1458db0f4dec110d195; latest integration PR #66 is squash-merged and its CI run #2442 passed.

## Active work

**Refresh playlist issue state after CHECK**

- The CHECK action already reloads playlist records and computes current diagnostics, but it previously returned the diagnostics without updating the loaded model's hasIssues state.
- The implementation updates the existing model only when the check result changes and notifies the playlist tree so its warning role is refreshed without replacing the active model.
- Regression coverage verifies that restoring a missing media file clears the issue state and that repeated unchanged checks do not emit redundant notifications.

## Agreed library contract

The future LIBRARY/ feature stores reusable copies of generated .ego records. Playlist-to-library and library-to-playlist operations are copy-only; neither operation removes or renames its source. Library records use user-defined subfolder and filename names; copies inserted into playlists receive the destination playlist's numeric .ego filename. The backend is to be completed before frontend design. The approved details are recorded in docs/ROADMAP.md.

## Validation and next action

- Follow TDD: add the regression test first, then implement the model/service/tree notifications.
- Run the playlist test target and repository formatting checks through CI.
- Open a PR targeting dev; inspect every required CI job and fix failures on this branch. Do not merge until explicitly requested.
- The subsequent approved task is media-import filename/display compatibility warnings, followed by the .ego library backend.
