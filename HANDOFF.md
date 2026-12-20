# Engineering handoff

> Current engineering checkpoint. Permanent engineering rules live in `AGENTS.md`; approved remaining work lives in `docs/ROADMAP.md`.

**Updated:** 2026-12-20  
**Integration branch:** `dev`  
**Active topic branch:** `feature/final-polish` (based on `dev`)  
**Latest reviewed implementation commit:** `ad30ad8ef58d09ae65712f67d07149227a9c93a9` — align localized onboarding tours with the current English tour.  
**Formatter commit:** `6800e99ee0503f2a72b0b8d8f66174d2b06f8d98` — repository formatter output supplied from the owner's local checkout.

## Active work — final source polish

- The formatter pass changed 55 C++/header/QML/test files. The exact local formatter versions and a separate `--check` run were not retained, so formatting is not independently verified. The project requires clang-format 18.1.8 and Qt 6.7.3 `qmlformat`.
- Reviewed the large `LibraryManagerView.qml` and `librarycontentmodel.cpp` formatter diffs. The observed changes are layout, line wrapping, and spacing; no intended behavior change was found.
- Compared the manually reorganized application headers and test doubles against the `dev` baseline after removing comments and whitespace. No declarations were lost or added. The temporary `explicit` change to the `WorkspaceCoordinator` constructor was reverted in commit `bb2f8082eb8e286c12763b669f3ee9c87ff35c3b`; the constructor contract is unchanged.
- Manually grouped declarations and member state by responsibility across application models/managers, workspace controllers, audio, media import, MIDI, playlist/storage, settings, localization, QML-facing facades, and test doubles. No new access sections or public/private boundary changes were introduced.
- Added phase spacing to the workspace activation flow in `UiCore::initialize()` and `handleWorkspaceActivated()`. Reviewed the longer Library tree rebuild, SD import, MIDI load/save, MIDI file transfer, and SongLibrary transfer paths; existing spacing already separates meaningful phases, so no artificial per-statement spacing was added.
- Reviewed populated English, Russian, Italian, and German Qt catalog entries and all four localized tour/changelog resources. Corrected product-name capitalization, Russian diagnostic/workspace wording, the Italian Discard action, and the German legacy-converter label. Updated Italian and German tour copy to reflect MP3 folder import and per-editor playback volume; the Russian tour now uses consistent product capitalization. All four tour JSON files parse and contain six steps.
- Completed the Italian and German Qt catalogs: all 161 previously unfinished entries in each catalog are now translated. Both files contain 257 messages, with no unfinished or empty translations. Placeholder checks found no missing or altered `%1`/`%2`-style arguments. The catalog files were re-fetched from GitHub after the updates; XML structure and message/translation counts were checked.
- Changelog HTML was reviewed in all four languages; no content changes were needed.
- `AGENTS.md` and `docs/ROADMAP.md` retain the logical-formatting and manual-review requirements. The roadmap's final checks remain open until formatter verification and CI complete.

## Translation completion evidence

- `MainApplication/translations/EgoGIG_it.ts`: completed in commit `1f2abadae836a7b053ac09c157da7371c87ab772`.
- `MainApplication/translations/EgoGIG_de.ts`: completed in commit `bd2c356562e5b1eaa057f41ca533d8a2512ea95f`.
- Both catalogs were re-fetched from `feature/final-polish`; each has 257 source messages, 257 translations, zero unfinished entries, and zero empty translations. Placeholder multisets were checked against the source strings.
- This completes catalog coverage, not the separate editorial proofreading of all user-facing copy in every supported language.

## Validation and CI

- Source/API review only; no local build, test, or formatter `--check` was run in this remote session.
- The CI workflow triggers on pull requests and includes repository tooling tests, Ubuntu/macOS/Windows Debug build-and-test jobs, Linux/Windows Release builds, and Windows ARM64 validation. It does not currently run the repository formatter check.
- PR [#76](https://github.com/DIME-TILL-DEATH/EgoApp/pull/76) is open against `dev`; `dev` has not been changed.
- The first PR CI run exposed brittle static QML layout assertions in `scripts/tests/test_qml_manager_layout.py`. Those presentation-only checks and the translation incremental-regeneration test have now been removed from the test suite. The macOS universal-bundle checker test remains because it validates a real packaging safety contract. Backend/domain and runtime integration tests remain enabled.
- A fresh CI run is expected from this update; inspect its result before squash merging.

## Decisions and constraints

- This work is presentation/maintainability-only. Do not change runtime behavior, public contracts, or architecture.
- Do not begin the deferred MVC boundary cleanup as part of this task.
- Keep tests focused on backend behavior and runtime integration. Do not test translation wording/catalog mechanics, formatting, static QML layout, or source-code text.
- Keep related work grouped; do not create a commit for every review step.

## Next action

Run `python scripts/format_code.py --check` with the required formatter versions. Do not run formatter checks as tests. Inspect the refreshed PR CI, fix only genuine backend/build/runtime failures, and squash merge PR #76 once the required checks pass.
