# Engineering handoff

> Current engineering checkpoint. Permanent engineering rules live in `AGENTS.md`; approved remaining work lives in `docs/ROADMAP.md`.

**Updated:** 2026-12-16  
**Integration branch:** `dev`  
**Active topic branch:** `feature/reusable-ego-library-backend`  
**Latest integration:** PR #69 squash-merged as `238f7ffe59ac52eb104d16dd640c4e8bdb940b42`.

## Completed immediately before this work

**Refresh playlist issue state after CHECK — PR #68**

- Squash-merged to `dev` as `d64556b17372ed6f8d74294e2817b92ac58c3656`.
- CI run #2444 passed repository formatting, Windows x64, Windows ARM64, Ubuntu, and macOS Intel jobs.
- The owner manually confirmed that the repaired-playlist issue state refresh works.

**Media import filename and display compatibility warnings — PR #69**

- Squash-merged to `dev` as `238f7ffe59ac52eb104d16dd640c4e8bdb940b42` (source HEAD `c8ed0d6a9a120fa9305b87a602d1c6a81f170ae4`).
- Reuses the playlist diagnostic display whitelist through a shared media compatibility helper.
- Validates each destination filename and folder component against the companion EgoGIG FatFs configuration; filesystem-incompatible names are rejected without deleting source files.
- Filesystem-compatible paths outside the device display whitelist are copied and reported in a warning. The warning explains that Cyrillic fonts require firmware newer than 1.05.xx, which is not yet available.
- Added regression coverage for MIDI/WAV Cyrillic imports, unsupported CP866 characters in files and directories (including existing destination directories), FAT-forbidden characters, the 255 UTF-16-unit limit, and mixed success/failure imports.
- Updated `docs/architecture/MEDIA_IMPORT.md` and English/Russian translations.
- The owner confirmed that tests are successful.
- CI run #2458 for the final source HEAD was still in progress at the time of merge. An earlier run exposed only clang-format alignment issues; those were corrected in the final branch commit. Do not describe run #2458 as passed until its final conclusion is checked.

## Agreed library contract

The future LIBRARY/ feature stores reusable copies of generated .ego records. Playlist-to-library and library-to-playlist operations are copy-only; neither operation removes or renames its source. Library records use user-defined subfolder and filename names; copies inserted into playlists receive the destination playlist's numeric .ego filename. The backend is to be completed before frontend design. The approved details are recorded in `docs/ROADMAP.md`.

## Active work: reusable .ego song library backend

- Implement the workspace-level `LIBRARY/` backend on `feature/reusable-ego-library-backend`.
- Both transfer directions are copy-only; source playlist/library records remain unchanged.
- Backend implementation and regression tests are in the topic branch. The first CI attempt caught clang-format differences; those have been corrected. Source lookup also preserves support for legacy zero-padded numeric playlist filenames. CI for the latest branch HEAD is pending.
- Frontend design remains out of scope until the backend contract is reviewed and complete.
