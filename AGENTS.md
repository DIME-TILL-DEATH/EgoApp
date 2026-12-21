# Instructions for AI Agents

Before working, read `docs/AI_CONTEXT.md`. For architecture work, read `docs/ARCHITECTURE.md`; for build/platform work, read `docs/PLATFORM_SUPPORT.md`. Verify documentation against the current source tree.

## Priorities
1. Preserve user data.
2. Correct behavior and predictable error handling.
3. Compatibility with older target OS and Qt versions.
4. Maintainability.
5. Performance and usability.
Never trade data integrity for convenience or speed.

## Platform constraints
- CMake: 3.25 or newer for every supported Qt configuration.
- macOS: Qt 6.7, minimum macOS 11.
- Windows: Qt 6.11/6.12, minimum Windows 10 1809.
- Linux: Qt 6.11/6.12, minimum OS Ubuntu 22.04.
Avoid APIs unavailable on the minimum target unless a justified fallback exists. Test on the minimum OS.

## Audio and SoX
The primary audio conversion path uses Qt. Treat the SoX converter as legacy. Do not assume SoX is the primary path and do not modify third-party SoX library internals.

## Safe file operations
- Never truncate an existing user file before the replacement is ready.
- Prefer a temporary file beside the destination, validate it, then safely replace the old file.
- Consider `QSaveFile` where appropriate.
- Check open/read/write/close/rename/remove failures.
- Account for partial writes, low disk space, SD removal, and lost access.
- Report success only after completion.
- Do not remove source data before validating output.
- Preserve the previous destination/assignment when import fails.
- Define partial-success behavior for batch operations.

## Qt Model/View and QML
Follow `QAbstractItemModel` contracts, matching `begin...`/`end...` calls, valid indexes, and consistent roles. Check bounds before access. Keep complex business and filesystem logic out of QML. Test reorder at boundaries, self-moves, range moves, and empty models.

## Lifetimes and audio
Use RAII and explicit ownership. Prefer `std::unique_ptr<T>` for owned objects, `T&` for mandatory borrowed dependencies, and `QPointer<T>` for non-owning observers of independently destructible QObjects. Keep raw pointers for short-lived borrowed API parameters/returns; avoid storing them in long-lived fields or owning containers. Do not combine QObject parent ownership with a second owner. Async operations need success/failure/cancelled states and cleanup on every path. Check decoder/player lifetimes, repeated playback, track changes, and buffer growth. Avoid loading large files wholly into memory when streaming is practical.

## Source layout
- Keep QML presentation files in `MainApplication/qml/`, separate from C++.
- Preserve QML file basenames through `QT_RESOURCE_ALIAS` and register `AppGlobals.qml` as a singleton.
- Load with `QQmlApplicationEngine::loadFromModule("EgoApp", "Main")`; never switch to source-relative runtime loading.
- Group C++ sources by stable domain boundaries once defined (for example `workspace/`, `media/`, `playlists/`, and `audio/`); keep QML presentation in `MainApplication/qml/`.

## Documentation policy (mandatory)

Documentation is divided by purpose. Keep this separation strict:

- `docs/ROADMAP.md` is the only place for the approved future-work list. It contains only work that remains to be done and has been explicitly approved. Remove an item when it is no longer future work; do not preserve completed tasks, milestones, phase history, or implementation logs.
- Root `HANDOFF.md` is the only place for the current working handoff: the present repository/workstream state, active focus, relevant unresolved risks, and the immediate next action. Keep it concise and current. Do not turn it into a changelog, completed-work list, decision history, or a duplicate roadmap.
- Every other documentation file is a current-state reference. It must describe only behavior, architecture, interfaces, configuration, constraints, support status, and procedures that are true in the current repository state. Do not put plans, proposals, future tasks, milestones, phases, progress reports, completed-work notes, dated snapshots, historical measurements, or "what was done" narratives in these files. If historical context is essential to explain a current contract, retain only the minimum context needed to understand that contract, without chronology or project-status commentary.

Documentation updates must be targeted, not a repository-wide cleanup ritual:

- Update documentation only when the code/configuration/contract being changed makes a specific documented statement inaccurate, incomplete, or materially misleading, or when the owner explicitly requests a documentation change.
- Before editing docs, identify the exact current-state statement affected and verify it against the implementation/configuration. Change only the relevant source-of-truth document(s) and genuinely dependent references. Do not edit unrelated documentation merely because it contains wording that could be polished, reorganized, or made more uniform.
- Do not add speculative guidance, proposed designs, "consider doing" notes, future improvements, or unverified assumptions to current-state references. Put an approved future task in the Roadmap instead. Do not add planning language to architecture, subsystem, platform, README, or agent-instruction reference material.
- When a statement becomes obsolete, replace or remove it. Do not append dated corrections, status annotations, historical explanations, or contradictory notes.
- Keep claims evidence-based. Distinguish implemented behavior, automated CI coverage, manual validation, and supported targets. Never describe a planned check or unverified OS/distribution as supported or tested.
- Do not add commit hashes or transient branch-head pointers to documentation; they become stale immediately. Use stable links only when they serve a lasting reference purpose.
- Do not update `HANDOFF.md` mechanically for every commit or documentation edit. Update it only when the current focus, material state, relevant risk, or immediate next action changes. Do not copy implementation history into it.
- Do not modify agent-specific instruction files (`CLAUDE.md`, `GEMINI.md`, `QWEN.md`) unless they exist and the specific instruction being changed must remain aligned. Do not create or update duplicate instruction files as a routine documentation step.
- Documentation-only changes do not need a dedicated branch or pull request: commit them directly to the branch currently used for the active work. When documentation accompanies code/configuration changes, include only the affected docs in the same logical change and pull request. Create a documentation-only PR only when the user explicitly requests one.

## QML UI translations (mandatory)
- Whenever adding or changing a user-visible string in a QML file (for example `qsTr()`, `placeholderText`, button text, tooltips, dialogs, or onboarding copy), update the corresponding translation catalog entries in the same change.
- Keep every supported locale catalog in sync; at minimum add/update the Russian translation in `MainApplication/translations/EgoGIG_ru.ts` and preserve the source string in the English/source catalog as required by the project's Qt Linguist setup.
- Verify the translation context matches the current QML component name. Do not rely on a stale context left by a QML rename.
- This rule applies specifically to QML-authored UI strings; it does not impose translation requirements on C++, tests, logs, or internal diagnostics.

## Formatting
- Format C/C++ sources and headers with the root `.clang-format` using clang-format 18.1.8.
- Format QML with `.qmlformat.ini` using Qt 6.7.3 `qmlformat`.
- Formatting is only the mechanical pass: group class declarations and member state by responsibility, avoid needless access-section churn, and separate meaningful phases inside longer methods with blank lines. Do not insert blank lines between every statement; keep tightly coupled checks and updates together.
- Run `python scripts/format_code.py --write` to apply formatting and `python scripts/format_code.py --check` to verify it.
- Update main-application translation catalogs with `cmake --build <build-dir> --target egogig_mainapp_lupdate`; commit the resulting `.ts` changes with the source changes.
- The formatter intentionally excludes generated outputs, deployment payloads, and third-party/vendor trees. Exclusion is only from formatting: never delete, ignore, or untrack these repository assets as part of a formatting task.

## Firmware repository (EgoGIG)

The companion firmware is developed in the public repository [DIME-TILL-DEATH/EgoGIG](https://github.com/DIME-TILL-DEATH/EgoGIG). Its `main` branch is the current development source. EgoApp and EgoGIG are maintained together; when a question depends on device behavior, firmware implementation is a first-class source of truth, not merely the vendor manual.

Before making or documenting a firmware-compatibility claim:
- Inspect the [firmware tags](https://github.com/DIME-TILL-DEATH/EgoGIG/tags) and identify the newest relevant version tag. Use the tagged source when describing behavior of a released firmware version; inspect `main` separately for unreleased development changes. Do not assume the branch head and latest released tag are identical.
- Read `src/options.mk` at the selected ref and verify `FIRMWARE_VER`; cross-check it against the tag name rather than relying only on commit messages or external manuals.
- Inspect the relevant implementation under `src/application/` and configuration under `src/include/`. In particular, `src/include/ffconf.h` is the FatFs configuration; trace the application/UI path as well when the question concerns how names or other data are displayed.
- Cite the exact ref (tag or commit) in investigation notes when a finding is version-sensitive. Re-check tags and source before future decisions; do not treat values recorded here as permanently current.
- Separate filesystem capability from user-visible device behavior. FatFs accepting/storing a name does not by itself prove that the device UI can decode or render it correctly. Do not generalize support for one path component or file type to all names without tracing and testing the relevant code.

## Git history and pull-request workflow
- Treat `dev` as the integration branch and `master` as the release branch.
- Implement features, fixes, tests, and build changes on short-lived topic branches created from `dev`; integrate them through pull requests targeting `dev`.
- Use squash merge by default so each PR becomes one logical commit on `dev`. Avoid merge commits on `dev`; delete the topic branch after a successful merge.
- Direct commits to `dev` are reserved for documentation-only maintenance or explicit owner authorization.
- Never rewrite `master`. Rewrite shared `dev` history only with explicit owner authorization, preserve a backup ref first, and verify that the resulting tree is identical to the pre-rewrite tree unless content changes were separately requested.

## Workflow
Before continuing planned work, read the root `HANDOFF.md` and verify its status against the current branch. Keep it updated with each coherent implementation group. Trace data flow before editing; keep changes local; add tests; test Debug/Release for resource-lifetime changes; update docs. Report changes, checks, and limitations.

## TDD and testing philosophy
- Apply TDD to behavior changes: write a focused test for the expected contract, confirm that it fails for the intended reason, implement the smallest change, then run the relevant tests.
- Tests must protect backend/domain behavior and integration between collaborating objects: persistence, filesystem safety, model/view data contracts, state transitions, ownership/lifetimes, and end-to-end data flow.
- UI tests are deliberately limited to functional behavior. Verify that representative controls accept the relevant user action or input (mouse, keyboard, text entry, selection) and that it triggers the expected application/backend action and resulting state or data change. Test meaningful user workflows, not every control or property.
- Do not test presentation details: exact UI wording/translations, colors/palettes, fonts, dimensions, spacing, alignment, icons, animation, visual styling, or layout. Do not assert the presence/absence/visibility of individual decorative elements, QML object/class names, internal property wiring, or implementation structure unless it is itself a documented functional/accessibility contract.
- Do not duplicate backend rules in UI tests. Test domain logic at the service/model level; use a small number of QML integration tests to prove that user actions reach those services and produce the expected effects.
- Do not add tests for translation-catalog completeness or regeneration mechanics, source formatting, static QML layout/composition, or source-code text. Do not pin implementation source text with substring/whitespace assertions. These checks are brittle and do not protect application behavior.
- Keep runtime integration tests when they verify real behavior across collaborating components; do not test how a view happens to be written or arranged in source.
- For failure paths, assert the failure state and important side effects (for example source/destination preservation), not the exact diagnostic sentence.

## Checklist
- [ ] Source data survives failures.
- [ ] Filesystem errors and media removal are handled.
- [ ] Index bounds and edge cases are checked.
- [ ] Object ownership/lifetimes are sound.
- [ ] Minimum OS/Qt compatibility is preserved.
- [ ] Tests added or omission explained.


## Workspace-rooted media paths in .ego (critical)
- A media path stored in an .ego record is rooted at the selected workspace, which represents the SD-card root. A leading slash is a workspace-root marker, not the host operating system's filesystem root: `/SONGS/Artist/Track.wav` resolves to `<workspace>/SONGS/Artist/Track.wav`.
- Never "fix" this contract by resolving a leading slash against the host filesystem root, the application directory, the playlist directory, or the process working directory.
- Preserve the existing .ego serialization format. Do not remove the leading slash from stored values merely to make them look like ordinary relative paths.
- When validating media paths, validate components and reject traversal (especially `.` and `..`) before joining them to the workspace. Do not silently normalize malformed paths into accepted ones.
- The application currently creates media paths with forward slashes. Do not introduce host-root or drive-root semantics for .ego media paths. Symbolic links on the target device are not a supported scenario; do not add a separate symlink-resolution feature unless explicitly requested.
- Keep playlist-directory identifiers separate from media paths: playlist identifiers are slash-separated paths relative to `PLAYLIST/`, while media paths are rooted at the workspace.


## Remote repository execution workflow (mandatory)
- This project is worked on directly in the remote GitHub repository. A local checkout is not a prerequisite and its absence is never a reason to stop, ask the owner for an archive, or claim that repository writes are unavailable.
- Use the GitHub repository tools to inspect the current branch/tree, create or reuse the approved topic branch, write source/tests/docs to that branch, and group related changes into coherent commits. Prefer Git Trees/Blobs/Commits for multi-file changes so one logical change is one commit; do not create a commit per file or per implementation step.
- Open a pull request from the topic branch to `dev` when the implementation is ready for review. Do not merge unless the owner explicitly asks.
- CI is the validation environment for remote-only work. After opening/updating the PR, inspect the checks/workflow runs and their jobs/logs, fix failures on the same topic branch, and repeat until the relevant required checks pass. Do not report CI as passed until the run is completed successfully.
- Distinguish evidence precisely: source inspection is not a test; a PR being created is not a passing build; pending/running CI is not green CI. Report the PR URL, commit(s), check names/statuses, and any checks that cannot run.
- Never ask the owner to provide a repository archive or local environment merely because no local shell/checkout is exposed when GitHub write, PR, and Actions tools are available. Use those remote capabilities.
- Before any write, verify the target branch and its base. Keep all feature changes on the topic branch; never write implementation commits directly to `dev` or `master`.
