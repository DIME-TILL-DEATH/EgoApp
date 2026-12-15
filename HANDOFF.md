# Engineering handoff

> Current engineering checkpoint. Permanent engineering rules live in `AGENTS.md`; approved remaining work lives in `docs/ROADMAP.md`.

**Updated:** 2026-12-15  
**Integration branch:** `dev`  
**Active topic branch:** `feature/media-import-filename-warnings`  
**Baseline:** `dev` at `d64556b17372ed6f8d74294e2817b92ac58c3656` (PR #68 squash-merged).

## Completed immediately before this work

**Refresh playlist issue state after CHECK — PR #68**

- Squash-merged to `dev` as `d64556b17372ed6f8d74294e2817b92ac58c3656`.
- CI run #2444 passed repository formatting, Windows x64, Windows ARM64, Ubuntu, and macOS Intel jobs.
- The owner manually confirmed that the repaired-playlist issue state refresh works.

## Active work

**Media import filename and display compatibility warnings**

- Apply the existing playlist diagnostic display whitelist to imported destination paths; keep that rule shared rather than duplicating it.
- Validate each destination filename and folder component separately against the companion EgoGIG FatFs configuration.
- Do not copy filesystem-invalid names. Preserve their source files and report the rejected component.
- Copy filesystem-valid files even when their names are outside the device display whitelist. After successful copies, show one warning listing affected workspace-relative paths.
- The Cyrillic warning must state that Cyrillic fonts are planned only for firmware newer than 1.05.xx and that this firmware is not yet available.
- Companion firmware evidence: EgoGIG `main` is commit `0de5fa0ed97411b39cc1c98e40972767b7006a4f`, `FIRMWARE_VER=1.04.08`, `FF_USE_LFN=3`, `FF_MAX_LFN=255`, `FF_CODE_PAGE=866`, and `FF_LFN_UNICODE=0`. No tags are currently published.

## Agreed library contract

The future LIBRARY/ feature stores reusable copies of generated .ego records. Playlist-to-library and library-to-playlist operations are copy-only; neither operation removes or renames its source. Library records use user-defined subfolder and filename names; copies inserted into playlists receive the destination playlist's numeric .ego filename. The backend is to be completed before frontend design. The approved details are recorded in `docs/ROADMAP.md`.

## Validation status and next action

- PR #69 is open against `dev`: https://github.com/DIME-TILL-DEATH/EgoApp/pull/69
- Initial PR CI run #2453 found formatting-only violations in the new C++ helper, model, and tests. Those formatting changes are applied; a fresh full CI run is pending. No build/test result is claimed yet.
- Regression coverage includes successful MIDI and WAV imports with CP866 Cyrillic names, unsupported file and directory components, an already-existing unsupported destination directory, FAT-forbidden characters, the 255 UTF-16-unit limit, and mixed success/failure batches.
- Monitor the full CI matrix, fix any failures on this branch, and update this handoff with the final CI evidence. Do not merge until explicitly requested.
