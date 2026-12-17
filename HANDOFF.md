# Engineering handoff

> Current engineering checkpoint. Permanent engineering rules live in `AGENTS.md`; approved remaining work lives in `docs/ROADMAP.md`.

**Updated:** 2026-12-17  
**Integration branch:** `dev`  
**Active topic branch:** `feature/library-manager-ui`  
**Latest integration:** PR #70 squash-merged as `c5c10edd71f1aa1cd599ebbbdae9c36b35a1b76e`.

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
- The central arrows copy Library → Playlist after the selected row (or append) and Playlist → Library for the one selected playlist song. Both directions are copy-only.
- The Library player reuses the shared two-stream engine, with independent persisted track-1/track-2 controls and explicit playback commands. Selecting a song never starts playback.
- UI feedback follow-up: manager mode selection uses a TabBar with an explicit active-tab treatment; playlist, SD WAV, and Library volume controls are hosted inside their corresponding views so they switch with the view. Player transport buttons and seek/progress slider remain on one horizontal row. All three player panels now use a fixed 80 px height (down from a 112 px minimum / dynamic sizing), with compact internal margins and controls.
- Library TreeView follow-up: `LibraryContentModel` exposes Qt's standard `display` role required by the delegate; QML reads `selectedIndexes` as a property. The model owns selected-song/top-level path traversal and directory resolution. TreeView has an explicit minimum/preferred layout height. Regression tests cover the role contract and model-side selection helpers.
- QML components are named `PlaylistManagerView`, `SDContentManagerView`, and `LibraryManagerView`; translations and source references are updated for the renamed QML files.
- Added fast repository tooling regression checks for manager composition, volume-control placement, TabBar selection, and the dedicated player seek row.
- Successful Library → Playlist copies emit `playlistModified`; UiCore reloads playlist models while preserving the active playlist path. Grouped deletes retain successful removals when individual entries fail and refresh the Library model once. Regression tests cover playback-info path validation, destination collision checks, successful-copy notification, and partial-success batch deletion.
- CI runs [49834733499](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/49834733499) and [49834751300](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/49834751300) failed on commit `6592531b`. All platform failures had the same linker root cause: `LibraryManager::deleteEntries(QStringList)` was declared and used by QML/tests but its C++ definition was missing. The batch-delete test exposed this API/implementation gap; no test assertion ran in those jobs. The implementation and playlist notification emission are now restored in the current fix; CI must validate the new commit.
- CI no longer runs the repository formatting job; build/test matrix and lightweight repository tooling tests remain. The CI workflow runs `egogig_mainapp_lupdate` before compiling test targets.

## Next action

Validate the Library UI and model fixes on CI. Once green, audit existing drag-and-drop paths for Library ↔ Playlist, implement the practical shared transfer route if the current architecture supports it, and investigate the priority-0 failure when dropping directly into the SD content manager pane. Keep all work on `feature/library-manager-ui`; do not merge PR #72 without explicit owner approval.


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


### MEDIA TreeView column display-role correction

- The per-column text-role workaround (`fileNameText`, `fileSizeText`, etc.) was removed. `SdContentModel` now preserves `QFileSystemModel`'s native column-aware `Qt::DisplayRole` and explicitly publishes it as `display`, plus a shared `isDirectory` role.
- `LibraryContentModel` already exposes the same standard `display` and `isDirectory` roles. `LibraryContentProxyModel` forwards them without a display-name helper.
- `ManagerTreeViewDelegate.qml` declares both roles as required properties. MEDIA and SONGS views now consume the same declarative role contract; no QML presentation code calls a C++ method to obtain cell text.
- C++ tests cover all four MEDIA columns through the proxy and the Library role contract. Static QML tests enforce required role declarations and forbid helper-based presentation.
- `SdProxyModel` applies directory-first sorting and name ordering immediately after its source model is attached (not before source attachment). The existing ordering regression test covers folders-first and alphabetical groups. CI and manual GUI verification are pending.

### SD MEDIA model roles and sorting correction

- Replaced per-cell QML calls into `SdContentModel` with explicit source-model roles: `fileNameText`, `fileSizeText`, `fileTypeText`, `fileModifiedText`, and `fileIsDirectory`. The text roles read the matching `QFileSystemModel` display column; the shared delegate selects the appropriate role for its current column.
- Removed the SD tree's `displayNameAt`, `displayTextAt`, and `isDirectoryAt` presentation helpers. `fileNameAt` remains for the delete confirmation dialog.
- Added deterministic `SdProxyModel::lessThan()`: directories first, then case-insensitive numeric-aware name ordering with a case-sensitive tie-breaker. Sorting is enabled when the proxy is constructed.
- Added C++ regression tests for role forwarding through the proxy, all four column values, and folders-before-files/name ordering. Updated the lightweight QML layout test and MEDIA architecture documentation.
- CI and manual GUI verification are pending; no build/test result is claimed.
