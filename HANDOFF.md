# Engineering handoff

> Current engineering checkpoint. Permanent engineering rules live in `AGENTS.md`; approved remaining work lives in `docs/ROADMAP.md`.

**Updated:** 2026-12-20  
**Integration branch:** `dev`  
**Active topic branch:** `feature/final-polish` (based on `dev`)  
**Latest branch commit:** `3c791b94e936d86ae94c5e2a78fb7181c0a32724` — grouped class interfaces, member state, and test doubles by responsibility.  
**Formatter commit:** `6800e99ee0503f2a72b0b8d8f66174d2b06f8d98` — repository formatter output supplied from the owner's local checkout.

## Active work — final source polish

- The formatter pass was pushed to this branch in commit `6800e99`; it changed 55 C++/header/QML/test files. The exact local formatter versions and a separate `--check` run were not retained, so they are not claimed as independently verified.
- Manually grouped declarations and state by responsibility across the application interfaces: models/managers, workspace controllers, audio, media import, MIDI, playlist/storage, settings, localization, and QML-facing facades. Test doubles were grouped by configured behavior and captured interactions.
- Grouping is expressed through cohesive declaration order and short responsibility comments. No new access sections were introduced and no public/private boundary was changed. The manual commits only reorganize declarations and add comments; no method implementation or runtime behavior was changed in those commits.
- The formatter configuration already requires blank lines between C++ method definitions via `SeparateDefinitionBlocks: Always`. The roadmap and agent instructions now also require meaningful phase separation inside longer methods and manual review of formatter output.
- The longer import, MIDI load/save, workspace startup, and model operations still need a full pass against the complete diff to confirm that their internal phases are consistently separated without splitting tightly coupled statements.
- Still required: inspect the complete diff for behavior changes; review all user-facing text in supported languages; run format checks and cross-platform CI.
- No PR has been opened and `dev` has not been changed.

## Decisions and constraints

- This work is presentation/maintainability-only. Do not change runtime behavior, public contracts, or architecture.
- Do not begin the deferred MVC boundary cleanup as part of this task.
- Keep tests focused on backend behavior and integration; do not add exact UI-copy or translation assertions.
- Group related source and documentation updates into coherent commits, not one commit per file or step.

## Next action

Review the complete formatter and manual-grouping diff, finish the method-body phase review and supported-language proofreading, then run formatter checks and cross-platform CI before opening a PR to `dev`. Do not merge without explicit owner approval.
