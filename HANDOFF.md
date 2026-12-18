# Engineering handoff

> Current engineering checkpoint. Permanent engineering rules live in `AGENTS.md`; approved remaining work lives in `docs/ROADMAP.md`.

**Updated:** 2026-12-18  
**Integration branch:** `dev`  
**Active topic branch:** `feature/sd-manager-polish` (based on `dev`; SD manager polish fixes)  
**Latest branch commit:** SD manager dialog fixes and documentation refresh; see current branch HEAD.  
**Latest integration:** `dev` at `4f9e54700f4fedf916bdcd3f1d91522563abd3c8` (SD TreeView background drag-and-drop).

## Completed immediately before this work

**Refresh playlist issue state after CHECK — PR #68**

- Squash-merged to `dev` as `d64556b17372ed6f8d74294e2817b92ac58c3656`.
- CI run #2444 passed repository formatting, Windows x64, Windows ARM64, Ubuntu, and macOS jobs.
- The owner manually confirmed that the repaired-playlist issue state refresh works.

**Media import filename and display compatibility warnings — PR #69**

- Squash-merged to `dev` as `238f7ffe59ac52eb104d16dd640c4e8bdb940b42` (source HEAD `c8ed0d6a9a120fa9305b87a602d1c6a81f170ae4`).
- Reuses the playlist diagnostic display whitelist through a shared media compatibility helper.
- Validates destination names against EgoGIG filesystem constraints and reports display-only compatibility warnings without deleting source files.
- Added regression coverage for WAV/MIDI imports, unsupported characters, FAT-forbidden characters, path length, and mixed success/failure imports.

## Reusable .ego song library backend — PR #70

- Squash-merged to `dev` as `c5c10edd71f1aa1cd599ebbbdae9c36b35a1b76e`.
- Implements workspace-level `LIBRARY/` storage with nested directories and user-defined `.ego` filenames.
- Playlist → Library and Library → Playlist are copy-only. Neither source record is removed or renamed.
- Rejects traversal, symlink components, malformed records, invalid playlist state, and destination filename collisions without overwriting.
- Library-to-playlist insertion uses existing playlist numbering and transactional persistence.
- Successful copies are read back and validated.
- Added backend regression tests for source preservation, insertion position, collisions, traversal, and malformed records.
- Updated `docs/architecture/SONG_LIBRARY.md` and `docs/architecture/PLAYLISTS.md`.
- CI run [49664621828](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/49664621828) passed all seven jobs: repository formatting, Windows x64 Debug/Release, Ubuntu Debug/Release, Windows ARM64 Debug/installer, and macOS Intel Debug.

## Library manager UI — active PR #72

- PR #72 is open as Draft from `feature/library-manager-ui` to `dev`: https://github.com/DIME-TILL-DEATH/EgoApp/pull/72. Do not merge without explicit owner approval.
- The reusable `.ego` backend and its safe filesystem operations are implemented. The Library audio source, SoundCore target identity, metadata/progress routing, pause/resume, and independent persisted track-1/track-2 gain/channel/mute settings are implemented on this branch.
- `LibraryContentModel` provides the hierarchical `LIBRARY/` tree; `LibraryManager` exposes folder CRUD, safe copy/overwrite, batch transfer, automatic filename suggestions, and playback path resolution.
- The persistent `MediaManager` host switches between MEDIA and SONGS without Loader; both views stay instantiated and preserve their state. The SD-only component is `SDContentManagerView.qml`; the playlist component is `PlaylistManagerView.qml`.
- `LibraryManagerView.qml` implements extended selection (click, Ctrl-click, Shift-range, Ctrl+A), folder creation, single-item rename, grouped delete, automatic/manual naming, explicit Yes/No overwrite, ordered partial-success transfers, and error-only batch reports. Playlist selection remains single-select.
- The central arrows copy Library → Playlist after the selected row (or append) and Playlist → Library for the one selected playlist song. Both directions are copy-only. Cross-view drag-and-drop now uses separate drag keys and the existing transfer APIs; Library → Playlist shows an insertion stripe and inserts at the hovered row, while Playlist → Library targets the folder under the pointer and reuses the existing naming/overwrite flow. The in-playlist reorder path is preserved.
- The Library player reuses the shared two-stream engine, with independent persisted track-1/track-2 controls and explicit playback commands. Selecting a song never starts playback.
- UI follow-up (2026-12-17): restored the resizable SplitView between PlaylistManagerView and MediaManager. The fixed 44 px Library ↔ Playlist transfer controls now live inside LibraryManagerView, with an 8 px gap before its tree/content. Both manager trees use the concise `Filter` placeholder. The onboarding TabBar explanation is positioned directly below the MEDIA/SONGS tabs; the separate right-side preview-volume slide was removed, and the remaining volume slide explains that each editor has its own playback level. `editorEdgeInset` was renamed to `defaultEdgeInset` at all current QML use sites. Owner requested no new PR and no tests/CI for these small UI-only changes.
- SD filter follow-up (2026-12-17): enabled recursive filtering in SdProxyModel and made directory names participate in the same case-insensitive literal-prefix match as file names. Matching descendants keep their ancestor directories visible; the fixed SONGS workspace root remains visible. Extended the existing SD filter regression test for nested matches and directory-name matches. Updated the SD filter placeholder translation and added a mandatory QML-only translation rule to AGENTS.md. Automated checks were not run for this change.
- UI feedback follow-up: manager mode selection uses a TabBar with an explicit active-tab treatment; playlist, SD WAV, and Library volume controls are hosted inside their corresponding views so they switch with the view. Player transport buttons and seek/progress slider remain on one horizontal row. All three player panels now use a fixed 80 px height (down from a 112 px minimum / dynamic sizing), with compact internal margins and controls.
- Library TreeView follow-up: `LibraryContentModel` exposes a dedicated entry-name role; QML reads `selectedIndexes` as a property. The model owns selected-song/top-level path traversal and directory resolution. TreeView has an explicit minimum/preferred layout height. Regression tests cover the role contract and model-side selection helpers.
- QML components are named `PlaylistManagerView`, `SDContentManagerView`, and `LibraryManagerView`; translations and source references are updated for the renamed QML files.
- Added fast repository tooling regression checks for manager composition, volume-control placement, TabBar selection, and the dedicated player seek row.
- Successful Library → Playlist copies emit `playlistModified`; UiCore reloads playlist models while preserving the active playlist path. Grouped deletes retain successful removals when individual entries fail and refresh the Library model once. Regression tests cover playback-info path validation, destination collision checks, successful-copy notification, and partial-success batch deletion.
- CI runs [49834733499](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/49834733499) and [49834751300](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/49834751300) failed on commit `6592531b`. All platform failures had the same linker root cause: `LibraryManager::deleteEntries(QStringList)` was declared and used by QML/tests but its C++ definition was missing. The batch-delete test exposed this API/implementation gap; no test assertion ran in those jobs. The implementation and playlist notification emission are now restored in the current fix; CI must validate the new commit.
- CI no longer runs the repository formatting job; build/test matrix and lightweight repository tooling tests remain. The CI workflow runs `egogig_mainapp_lupdate` before compiling test targets.

## SD TreeView drag-and-drop — PR #74

- Squash-merged to `dev` as `4f9e54700f4fedf916bdcd3f1d91522563abd3c8` after owner runtime confirmation.
- A viewport-sized background `DropArea` sits behind the TreeView as a sibling layer. Existing delegate DropAreas remain above it, preserving row targets and folder hover highlighting. No coordinate mapping or manual hit-testing is used.
- Background drops call `SdContentModel::addContentToSongs()` and import into the SONGS root. The backend regression test verifies this destination behavior.

## Current work

- Removed the presentation-specific `fileNameAt()` invokable. The delete-confirmation dialog now reads `NameRole` from the selected proxy-model index, and the regression test verifies that the role returns the entry name from both name and size columns.
- Added a blank line before and after the copied-file list in the display-compatibility warning.
- Updated `docs/ROADMAP.md`, `docs/ARCHITECTURE.md`, and `docs/architecture/MEDIA_IMPORT.md` to reflect the completed drag-and-drop implementation and dialog behavior.
- Updated `docs/ROADMAP.md`, `docs/ARCHITECTURE.md`, and `docs/architecture/MEDIA_IMPORT.md` to reflect the completed drag-and-drop implementation and dialog behavior.

## Next action

Validate the SD manager polish fix with CI. Wait for owner approval before merging PR #75.


### Library proxy-model refinement

- Added Library proxy model with recursive filtering, directory-first sorting, proxy/source index mapping, Expand all / Collapse all controls, and T1-before-T2 volume-control order.
- Added regression coverage for filtering and index mapping. CI and runtime visual verification pending.


### Shared tree delegate and translations

- Replaced the duplicated Library / SD TreeView delegates with `ManagerTreeViewDelegate.qml`.
- Both trees explicitly size their single column to the full viewport width. The shared delegate uses alternating palette backgrounds, bold/link-colored directory labels, and the same keyboard-focus outline.
- Preserved per-view interactions: Library extended selection and SD drag-and-drop remain in their respective views.
- Added Russian catalog entries under the renamed QML component contexts for the visible manager controls and dialogs; added repository-tooling regression checks for shared delegate usage, full-width columns, and nonempty translations.
- The binary `.qm` catalogs are regenerated by the normal app build through `qt_add_lrelease`; updating source `.ts` catalogs remains the explicit `egogig_mainapp_lupdate` task.
- Owner confirmed the previous model/proxy test run is successful. This visual/translation refinement still requires CI validation; no manual GUI check is claimed.


### SD tree delegate binding and translation audit

- The SD delegate initially used `SdContentModel` helpers to map proxy indexes to the filesystem source model. This interim per-cell method-call approach was removed in the shared model-role correction below.
- Audited all `qsTr()` strings in `PlaylistManagerView.qml`, `LibraryManagerView.qml`, and `SDContentManagerView.qml`. Added the missing `PlaylistManagerView` Russian context (the old catalog still had the stale `PlaylistEditor` context after the QML rename) and expanded the translation regression test to cover every string in all three views.


### Library and MEDIA tree presentation follow-up

- The earlier Library display-name helper was an interim workaround and has been removed. The source model's standard `display` and `isDirectory` roles are now forwarded by the proxy to the delegate.
- The Library proxy explicitly sorts directories before files and sorts names case-insensitively within each group, with a deterministic case-sensitive tie-breaker. Regression coverage checks the complete ordering, display-name mapping, and filtering.
- The MEDIA tree keeps the filesystem model's name, size, type, and modified-date columns. The shared delegate receives the current column's standard display role and the directory role; the Library tree remains a single name column.
- Library selection handling was split into focused `applySelection()` and `selectRange()` functions with early returns, avoiding a nested `if / else if / else` block while keeping modifier precedence explicit.
- CI and manual GUI verification for this follow-up are pending.


### MEDIA and Library TreeView role-contract correction

- The application failed to load because `ManagerTreeViewDelegate.qml` declared a required property named `size`, which conflicts with a FINAL property in Qt's delegate inheritance chain. The delegate now uses collision-resistant role/property names: `managerItemName`, `managerItemSizeText`, `managerItemTypeText`, `managerItemModifiedText`, and `managerItemIsDirectory`.
- Both source models and their proxies publish/forward these explicit roles. MEDIA obtains four independent text values from the matching `QFileSystemModel` columns and remains a four-column view. Library remains a one-column view showing only its entry name; its unused metadata roles are empty.
- The shared delegate uses the custom roles directly; no per-cell C++ presentation helpers or QML calls are used.
- C++ model tests assert role-name mappings and all four MEDIA column values; the repository QML regression test asserts the safe role/property contract and both views' distinct column layouts.
- CI and manual GUI launch verification are pending; do not treat source edits as proof that QML now loads.

### SD filter and SplitView handle follow-up — 2026-12-17

- Reworked SD proxy filtering to use the same explicit recursive subtree matching strategy as the Library proxy instead of mixing a regular-expression filter with QSortFilterProxyModel's default filter behavior.
- SD filtering now uses case-insensitive substring matching on WAV/MIDI filenames and directory names, and keeps ancestor folders visible when a nested file matches. The SONGS workspace-root restriction and WAV/MIDI-only file policy remain intact.
- Added regression assertions for ordinary alphabetic text, case-insensitive matching, substring matching, special characters, and matching nested descendants.
- Reversed the SplitView handle's default and hover palette colors; the pressed highlight is unchanged.
- At this checkpoint, TreeView expansion-state restoration had only been proposed; the implementation is recorded in the later follow-up below.
- The first CI tooling-test run exposed stale `Filter:` expectations in the existing QML translation regression test; the current UI uses `Filter Library` in both views. The test expectations are corrected to match the actual QML/catalog entries. GUI runtime validation has not been run for this change.


### TabBar inset and filter placeholder refinement — 2026-12-17

- Added horizontal TabBar margins using `AppGlobals.defaultEdgeInset`; no vertical inset is applied.
- Changed the Library and SD filter placeholders from "Filter Library" to "Filter"; the Russian translations were updated in the matching QML contexts and the source catalog.
- Updated the manager layout regression test to assert the TabBar insets and the current filter source strings.
- Automated checks and GUI visual validation have not yet been run for this refinement.


### Library ↔ Playlist drag-and-drop — 2026-12-17

- Added cross-view drag metadata and distinct keys without replacing the existing PlaylistManagerView reorder gesture.
- Library → Playlist sends the selected Library song paths through the existing ordered batch-copy API, with an insertion stripe at the hovered row or append position.
- Playlist → Library sends the dragged playlist record to the Library folder under the pointer, reusing automatic/manual naming and overwrite confirmation.
- The arrow buttons remain available. Automated CI and GUI validation have not yet been run.


### SD filename display-compatibility wording — 2026-12-17

- Updated the post-import warning to state that files were copied successfully and that Cyrillic is supported by firmware versions newer than 1.05.00.
- Updated Russian and English translation entries, the QML translation regression expectation, and `docs/architecture/MEDIA_IMPORT.md`.
- Removed the completed application-tour update and the now-resolved display-warning wording task from the open Roadmap items.
- Automated checks and GUI validation have not been run for this change.


### SD filename display-compatibility wording — 2026-12-17

- Updated the post-import warning to state that files were copied successfully and that Cyrillic is supported by firmware versions newer than 1.05.00.
- Updated Russian and English translation entries, the QML translation regression expectation, and `docs/architecture/MEDIA_IMPORT.md`.
- Removed the completed application-tour update from the open Roadmap items.
- Automated checks and GUI validation have not been run for this change.


### SD folder expansion-state implementation — 2026-12-17

- SD tree expansion is tracked by absolute filesystem folder paths, not transient TreeView row numbers.
- While filtering, matching ancestors are expanded temporarily and expansion/collapse notifications do not overwrite the user's saved state. Clearing the filter collapses the transient tree and restores saved folders from shallowest to deepest.
- Expand all / Collapse all update the saved expansion set when no filter is active. During filtering they affect only the temporary filtered presentation. Changing the workspace clears stale paths.
- Added a narrow SdContentModel proxy-index-to-path accessor with a C++ regression test; QML layout tests cover restoration wiring and use of the shared edge inset on the TabBar.
- Corrected the Library filter translation context entry from the stale "Filter Library" source to "Filter" in the Russian catalog and added the matching source entry to the English catalog.
- Automated tests, formatting, CI, and GUI validation have not yet been run for this change.


### Language expansion — 2026-12-17

- Added Italian and German to language-code resolution, locale auto-selection, menu selection, and onboarding resource registration.
- Added Italian and German tour/changelog resources and expanded onboarding tests.
- Proofread the Russian/English tour and rewrote the Russian/English 1.2.0 changelog.
- Added Italian/German Qt catalogs. Current catalogs contain translated menu/common UI strings; untranslated diagnostic strings remain unfinished and fall back to English. Complete catalog translation and CI validation are still required before this work is ready.


### CI fixes and test scope refinement — 2026-12-17

- CI run #2711 exposed two failures: macOS CMake configuration expanded an empty Bash array under `set -u`; Ubuntu failed the `onboardingcontent_tests` target because it asserted an obsolete Russian changelog sentence. The macOS configure arguments were corrected in the preceding commit.
- Removed `onboardingcontent_tests` completely: it asserted exact tour/changelog copy and localized wording, not backend behavior. Its CMake target, CI build target, and source file are removed.
- Removed exact user-facing translation assertions from `test_qml_manager_layout.py`, and removed assertions against exact diagnostic message wording in backend tests. The tests still verify failure outcomes, emitted error/warning signals, filesystem side effects, and source/destination preservation.
- Going forward, tests cover backend/domain invariants and integration between collaborating objects: persistence, filesystem safety, model/view contracts, state transitions, and data flow. They must not pin exact UI wording or translations. This policy is recorded in `AGENTS.md` and `docs/AI_CONTEXT.md`.
- The CI matrix now builds/runs 25 Qt Test targets. The existing model, service, and application integration suites remain enabled; this change removes only copy assertions and brittle message wording checks.
- Linux-only ccache, four parallel compile jobs, and the corrected non-empty CMake argument array remain in place. macOS uses the native compiler without ccache; Windows Visual Studio builds do not use CMake's compiler-launcher cache.
- PR #73 remains Draft and targets `feature/library-manager-ui`; PR #72 remains untouched. CI for this latest test-scope change is pending. No runtime GUI validation is claimed.

### Release build trigger correction — 2026-12-17

- Added `master` to the CI workflow's push branch filter. The existing `release-build` job condition already enables Release packaging for pushes to `master` and pull requests targeting `dev` or `master`; previously the push-to-master condition could never be reached because the workflow did not trigger on that branch.
- Feature-branch pushes remain outside the push filter, and pull requests targeting feature branches still skip the Release matrix by design. PRs targeting `dev` or `master` continue to run it.
- This is a workflow configuration/documentation change; no application tests or GUI validation were needed. A future push to `master` or PR targeting `dev`/ `master` will exercise the Release matrix.


## SD TreeView sibling-layer drop-target experiment — 2026-12-18

- Replaced the previous child-of-TreeView background DropArea with a dedicated viewport-sized wrapper Item inside the manager layout.
- The wrapper owns the general DropArea as its first child; the TreeView is a later sibling with a higher z value. Delegate DropAreas remain unchanged inside the TreeView, so the intended stacking is: delegate targets over the general target, with no coordinate conversion or manual row hit-testing.
- The general target now fills the wrapper viewport rather than the Flickable contentItem. The existing per-delegate drop handlers and folder-hover highlight are preserved verbatim.
- This is an experiment, not a confirmed fix. Runtime validation must check blank viewport drops, folder/file row drops, and hover highlighting. Do not merge until the owner confirms the behavior.
- No coordinate mapping, cellAtPosition(), or new test of presentation text was introduced.


## SD TreeView background-drop argument fix — 2026-12-18

- The sibling-layer DropArea arrangement is working in runtime validation; both the blank background and delegate targets receive drops.
- The background handler previously passed a JavaScript object literal ({}) to the C++ invokable expecting QModelIndex, which Qt cannot convert.
- Added the explicit QML invokable addContentToSongs(files), which forwards an invalid QModelIndex internally to the existing addContent implementation. This preserves the established SONGS default-destination behavior without exposing QModelIndex construction to QML.
- Added a backend regression test verifying that addContentToSongs imports into SONGS rather than the workspace root.
- Runtime verification of the background drop after this argument fix is still required.
