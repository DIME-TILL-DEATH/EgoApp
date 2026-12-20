# Engineering handoff

> Current engineering checkpoint. Permanent engineering rules live in `AGENTS.md`; approved remaining work lives in `docs/ROADMAP.md`.

**Updated:** 2026-12-20  
**Integration branch:** `dev`  
**Active topic branch:** `feature/final-polish` (based on `dev`)  
**Latest branch commit:** `45d4e9fc8febc4abbed21678cea51dbbbf20428f` — complete the current logical-grouping pass in the QML-facing workspace facade.  
**Formatter commit:** `6800e99ee0503f2a72b0b8d8f66174d2b06f8d98` — repository formatter output supplied from the owner's local checkout.

## Active work — final source polish

- The formatter pass was pushed to this branch in commit `6800e99`; it changed 55 C++/header/QML/test files. The exact local formatter versions and a separate `--check` run were not retained, so they are not claimed as independently verified.
- Manually grouped declarations and member state by responsibility across application models/managers, workspace controllers, audio, media import, MIDI, playlist/storage, settings, localization, QML-facing facades, and test doubles.
- Grouping uses cohesive declaration order and short responsibility comments. No new access sections were introduced and no public/private boundary was changed. The manual header/test-double commits reorganize declarations and add comments; they do not change method implementations or runtime behavior.
- Added phase spacing to the workspace activation flow in `UiCore::initialize()` and `handleWorkspaceActivated()`. Reviewed the longer Library tree rebuild, SD import, MIDI load/save, MIDI file transfer, and SongLibrary transfer paths: their existing blank lines already separate validation, preparation, main work, and result/commit stages, so no artificial per-statement spacing was added.
- `.clang-format` already sets `SeparateDefinitionBlocks: Always`. `AGENTS.md` and `docs/ROADMAP.md` now explicitly require logical grouping and manual review beyond mechanical formatting.
- The complete diff still needs a final review for unintended changes, and all user-facing text still needs proofreading in every supported language.
- No PR has been opened and `dev` has not been changed.

## Decisions and constraints

- This work is presentation/maintainability-only. Do not change runtime behavior, public contracts, or architecture.
- Do not begin the deferred MVC boundary cleanup as part of this task.
- Keep tests focused on backend behavior and integration; do not add exact UI-copy or translation assertions.
- Group related source and documentation updates into coherent commits, not one commit per file or step.

## Next action

Review the complete formatter and manual-grouping diff, complete supported-language proofreading, then run formatter checks and cross-platform CI before opening a PR to `dev`. No CI checks are currently attached to the latest topic-branch commit. Do not merge without explicit owner approval.
