# EgoApp — Engineering Handoff

> **Purpose:** persistent checkpoint for continuing the engineering plan across work sessions.
> This file records the current state, evidence, dependencies, and the next recommended action. It is not a substitute for source code, tests, or detailed design documents.

**Last verified:** 2026-12-02 (PR #26 head `354538b7f15f15f061fb8861a897df3713f3a334`; PR CI run [46930859746](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/46930859746): all six jobs passed, including ARM64 Debug/tests/Release and x64/Linux Release packaging)  
**Tracking baseline:** active branch `feature/windows-arm64-native`; PR #25 is merged into `dev`; PR #26 is validated and ready for squash merge.  
**Current status:** T1–T6 and PRs #21–#25 are complete/merged. PR #26's native Windows ARM64 compile-feasibility pipeline now passes end-to-end: pinned SoX/GSM/LPC10 ARM64 archives, EgoApp Debug build, all ARM64 Qt tests, and Release build. The PR-triggered matrix also passed all eleven Qt test targets on Windows x64, Ubuntu, and macOS, plus Linux TAR/DEB packaging and Windows x64 installer compilation. The SoX source-list correction changes only cloned upstream CMake build metadata; third-party C implementation and tracked x64 archives remain unchanged. ARM64 installer/runtime integration and physical Windows ARM64 device validation remain future work; ARM64 is not yet a supported release target. New behavior changes follow TDD.

## Current defect and packaging plan

The following work items combine the owner's reported problems with the earlier proposed packaging improvements. They are ordered by risk and dependency, not yet implementation-complete.

### W1 — Windows clean-checkout Release packaging and VC++ Redistributable

**Status:** COMPLETE CI MATRIX PASSED (5/5); REDISTRIBUTABLE AUTHENTICODE/VERSION/HASH VERIFIED; X64 RELEASE INSTALLER BUILT; MANUAL INSTALLATION/OS VALIDATION PENDING

The original clean Windows x64 checkout failed during CMake configuration because the tracked redistributable was absent. The owner has added `deploy_windows/release/VC_redist.x64.exe`; Windows Server 2022 CI now verifies it and successfully configures/builds the x64 installer from a clean checkout.

**Design direction:**
- **Owner decision: track the official Microsoft redistributable in Git.** The owner added `deploy_windows/release/VC_redist.x64.exe` (25,635,768 bytes; file version `14.44.35211.0`; SHA-256 `CC0FF0EB1DC3F5188AE6300FAEF32BF5BEEBA4BDD6E8E445A9184072096B713B`; Git blob `ef26bb5af2aa7d2bc1c3fe15b89ce8ceee2404e2`). Windows Server 2022 CI verified `Get-AuthenticodeSignature.Status=Valid`, a Microsoft Corporation signer, the minimum version, and this SHA-256 in run [46854290419](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/46854290419). The run was later cancelled while the overall matrix was being updated; the binary-verification step itself passed. Details are recorded in `deploy_windows/release/VC_redist.x64.manifest.md`. The version-pinned official Microsoft source is https://aka.ms/vs/17/release/14.44.35211/VC_redist.x64.exe. Use the same `VC_redist.<arch>.exe` casing for future tracked packages.
- Keep `EGOGIG_VC_REDIST_PATH` as an optional override for a locally supplied compatible installer. Update the committed binary deliberately when the supported MSVC toolchain/runtime baseline changes; note that each replacement adds another binary object to Git history. The final installer must include the redistributable, so installation on the target machine works offline.
- **Implemented in this branch:** Inno Setup checks the target-architecture v14 runtime registry values in the correct registry view against the pinned minimum 14.44.35211.0, skips an equal/newer runtime, and otherwise invokes `/install /quiet /norestart`. Exit code 0 succeeds, 3010 requests a reboot, and unexpected failures stop setup. Runtime is extracted from the installer package rather than copied into the application directory. Inno Setup compilation passed in Windows Release CI; the runtime install/skip/upgrade/reboot behavior still requires manual Windows validation.
- **Implemented in this branch:** CMake derives x64/arm64 from the active generator/toolchain and configures the output name as `EgoGIG_Setup-<arch>.exe`. Windows x64 configure/build and Inno Setup compilation passed in CI; native ARM64 validation remains planned separately.
- Verify the selected 14.44.35211.0 redistributable installs on the declared minimum Windows 10 1809. Microsoft lists broad installability for the VC++ 2015–2022 redistributable across Windows 10/11 editions, but that is not proof that EgoApp itself runs on every Windows build. The product minimum remains Windows 10 1809; do not infer support for Windows 7/8 or earlier Windows 10 builds from the redistributable's broader OS list. See https://learn.microsoft.com/en-us/visualstudio/releases/2022/system-requirements.

**Acceptance criteria:**
1. A clean checkout contains the pinned Microsoft-signed redistributable and configures/builds a Windows Release installer without a separate download.
2. The optional `EGOGIG_VC_REDIST_PATH` override remains available for a compatible locally supplied installer.
3. The final installer contains the runtime and installs it without internet access.
4. Setup skips an equal/newer installed runtime and upgrades a missing/older one.
5. Installer filename identifies the compiled architecture.
6. Clean Windows 10 1809 tests cover no runtime, already-current runtime, older runtime, offline setup, and installation failure/reboot handling.

### W2 — Linux Release packaging does not produce archive or DEB

**Status:** COMPLETE CI MATRIX PASSED (5/5); LINUX TAR/DEB GENERATION AND CONTENT/METADATA ASSERTIONS PASSED ON QT 6.11.2/CMAKE 3.22.6

With Release packaging enabled, the owner reports that neither `EgoGIG.tar.gz` nor `EgoGIG.deb` appears under the expected `deploy_linux` output. The root project minimum is CMake 3.21.1, but the effective minimum also depends on Qt: Qt 6.11 requires CMake 3.22+, and Qt 6.12 requires CMake 3.25+. The `LINUX` convenience variable was only introduced in CMake 3.25; on CMake 3.21–3.24, old `if(LINUX)` guards evaluate false, so Linux target selection and deployment commands are skipped. The three affected CMake files now use `CMAKE_SYSTEM_NAME STREQUAL "Linux"`. The Linux Release packaging block requires `cqtdeployer`, Qt `qmake`, `tar`, and `dpkg-deb` via `find_program(... REQUIRED)`, so missing tools fail during configure rather than yielding a silent partial package. The Qt 6.12.1 Debug job uses CMake 3.25.2, matching Qt's supported minimum; the Linux Release packaging job uses Qt 6.11.2 with CMake 3.22.6 so the regression test runs below the CMake 3.25 introduction of `LINUX`. A full Linux Release build on Qt 6.11.2/CMake 3.22.6 completed: this deliberately exercises the explicit `CMAKE_SYSTEM_NAME` guard below CMake 3.25, where the old `LINUX` variable was not defined. CMake discovered all required tools, compiled EgoGIG and WavConverter, and generated both packages. The corrected TAR was verified to have a relative `app/` root and both exact executable paths; the DEB also contained both executables. Inspection exposed incorrect DEB metadata (`Package: EgoGIG`, `Architecture: all`); the control template now uses canonical `egogig` and a target-derived architecture (`amd64`/`arm64`). I verified the template with CMake and built/inspected a minimal DEB locally (`Package: egogig`, `Architecture: amd64`; the ARM64 mapping produces `arm64`). The final full application CI run [46864766760](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/46864766760) confirmed the corrected metadata in the generated DEB (`Package: egogig`, `Architecture: amd64`) and verified the expected application and converter executables in both package formats.

**Acceptance criteria:**
1. Reproduce with the owner's exact configure command, generator, build command, and log.
2. Confirm Linux platform detection and Release configuration predicates are true.
3. Confirm CQtDeployer, qmake, tar, and dpkg-deb discovery and capture their versions/paths.
4. Ensure the main app and WavConverter staging dependencies execute in the correct order.
5. Build and verify both archive and DEB outputs, including expected contents and executable launchers.
6. Add a CI packaging smoke test where practical; do not treat a compile-only Release job as packaging validation.

### W3 — Playlist does not refresh after media deletion

**Status:** IMPLEMENTED; ALL 11 AUTOMATED TEST TARGETS PASSED ON UBUNTU, WINDOWS, AND MACOS; OWNER MANUAL RECHECK REQUIRED

When a WAV file is deleted from the media library while its song remains in an open playlist, the playlist does not visibly indicate that the required WAV is missing.

**Expected behavior:** playlist media-validity state is recalculated and the UI clearly marks a missing media file without corrupting the .ego playlist record or disabling unrelated valid rows.

**Implementation in this branch:** `PlaylistService` watches the workspace root and all existing directories under `SONGS`, debounces directory notifications, re-scans/re-registers nested directory watches, and refreshes the media-validity roles on open playlist models. If a platform refuses one or more watches, a 2-second fallback reconciliation retries registration and refreshes model state. `SdContentModel` emits a signal after a successful app-owned delete; `UiCore` forwards it to `PlaylistService::refreshMediaValidity()` synchronously rather than waiting for the watcher. Tests cover external deletion/restoration in a nested media directory and immediate refresh after deletion through the app. Workspace commits remove old directory watches before registering the new root.

**Acceptance criteria:**
1. Automated regression tests cover deleting a referenced WAV through the application and external deletion/restoration.
2. After a successful deletion, every open playlist containing that media path shows it as missing.
3. Restoring/recreating the file clears the missing state after reconciliation.
4. Workspace switching removes old watches and cannot apply events from the previous workspace.
5. Watcher overflow, directory replacement, unsupported paths, and watcher registration failure degrade to explicit/manual reconciliation rather than stale validity state.

### W4 — Stale playlist rows after switching to an empty workspace

**Status:** IMPLEMENTED; QML INTEGRATION TEST PASSED ON ALL THREE CI PLATFORMS; OWNER MANUAL RECHECK REQUIRED

The regression came from resetting `m_currentPlaylistIndex` to -1 before calling `setCurrentPlaylistIndex(0)`. For an empty destination, the setter then saw the already-reset `(-1, nullptr)` state and returned without emitting `currentPlaylistChanged`; QML retained the old model binding. The premature reset was removed. The QML integration test creates a non-empty playlist, switches to an empty workspace, and asserts the QML-exposed `currentPlaylist` becomes null.

### W5 — Native Windows ARM64 builds

**Status:** NATIVE ARM64 COMPILE FEASIBILITY PASSED IN CI; INSTALLER/RUNTIME VALIDATION PENDING

Add a native ARM64 Windows build alongside x64. Qt 6.12 provides the `win64_msvc2022_arm64` package. The `windows-11-arm` hosted image currently provides Visual Studio 2026 with MSVC 14.44/v143; the initial CI attempt failed because the workflow filtered for Visual Studio 2022 and never reached compilation. A shared resolver now maps the installed Visual Studio version to its CMake generator and explicitly selects v143, with PowerShell tests for the supported mappings. The native job installs ARM64 Qt and is configured to build the pinned SoX 14.4.2 archives, select them in `WavConverterLib/CMakeLists.txt`, build Debug, run all Qt tests, and build Release. This pipeline is not yet validated end-to-end. The existing x64 archives remain unchanged.

The branch contains `scripts/build_sox_arm64.ps1`, pinned to upstream SoX commit `0be259eaa9ce3f3fa587a3ef0cf2c0b9c73167a2`, plus the Visual Studio resolver and the tested source-list patcher. The patch adds the existing `dsdiff.c`, `dsf.c`, `dop.c`, and `sdm.c` modules to the cloned upstream CMake lists without modifying third-party C implementation or tracked x64 archives. Regression tests cover completeness, idempotence, and upstream-layout drift. PR-triggered CI run [46930859746](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/46930859746) passed all six jobs: ARM64 SoX archives and COFF machine-type checks, full EgoApp ARM64 Debug build, all ARM64 Qt tests, ARM64 Release build, the three-platform Debug test matrix, Linux TAR/DEB packaging assertions, and Windows x64 redistributable verification plus installer compilation. This establishes native ARM64 compile feasibility, not runtime support.

Microsoft publishes a separate ARM64 redistributable at `https://aka.ms/vc14/vc_redist.arm64.exe`; its signature, file version, and SHA-256 must be pinned and checked just like the x64 package. The native ARM64 application Debug/tests/Release pipeline is now green. Remaining W5 work is to add and verify the architecture-matched redistributable and installer integration, then validate installation and application behavior on physical Windows ARM64 hardware. Keep compile/package validation distinct from native runtime validation.

**Platform scope decision:** Windows 7, Windows 8/8.1, and Windows 10 versions earlier than 1809 are out of scope. Keep Windows 10 1809 as the x64 minimum; no legacy Qt 5 compatibility track is planned.

## EgoApp manual release-validation checklist

These checks require the owner's local desktop environments. They exclude physical EgoGIG/SD-card/device/firmware validation, which belongs to the companion `DIME-TILL-DEATH/EgoGIG` repository. A check marked `FAIL — RECHECK` means the test was performed and exposed a defect; it is not a passing validation and must be repeated after the fix. Add every new or corrected behavior that lacks automated coverage to this checklist.

### macOS — Release bundle and launch

- [x] Build the application in Release configuration.
- [x] Launch the application from its `.app` bundle.
- [x] Verify required Qt libraries and plugins are present in the bundle.
- [x] Verify launch in a clean environment without relying on a Homebrew Qt installation.
- [x] Verify the application icon in Finder and Dock.

### macOS — signing and notarization

- [x] Verify the final application signature.
- [x] Verify Gatekeeper does not block the application.
- [x] Complete manual notarization with the `AMT-Notarization` Keychain profile.
- [x] Verify successful completion of the notarization request.
- [x] Staple the accepted ticket and validate the stapling result.
- [x] Launch the application after stapling.

If the `AMT-Notarization` profile is absent on a machine, follow `deploy_mac/Standalone/manual_notarization.md` to create an Apple Account app-specific password and store credentials under that profile. Never commit credentials.

### macOS — workspace and filesystem

- [x] Create a new workspace.
- [x] Switch to an empty workspace and verify playlist refresh — **FAIL; RECHECK AFTER W4 FIX** (stale rows remain visible).
- [x] Verify the last workspace is restored after restarting the application.
- [x] Verify workspaces in different supported filesystem locations.
- [ ] Verify handling of an unavailable or deleted workspace.

### Windows — Release installer and runtime

- [ ] Install the Release package.
- [ ] Launch the application after installation.
- [ ] Verify required Qt runtime components are present.
- [ ] Verify shortcuts and removal through the standard Windows uninstall mechanism.
- [ ] Verify uninstall does not leave unexpected application files in the installation directory.
- [ ] Verify an already-installed VC++ v14 runtime at or above 14.44.35211.0 is detected and not reinstalled.
- [ ] Verify a missing or older VC++ runtime is installed silently; test successful, reboot-required (3010), and failure exit paths.
- [ ] Verify the redistributable is embedded in Setup and installation succeeds offline.
- [ ] Verify the installer output name matches the selected CMake target architecture.
- [x] Configure a clean checkout with Release packaging — **PASS in Windows Release CI** (tracked redistributable signature/version/hash and x64 installer compile verified); owner-local installation/offline checks remain pending.

### Windows ARM64 — native build and runtime (compile feasibility passed; installer/runtime pending)

- [x] Configure and build the native ARM64 Debug and Release application/converter; run all ARM64 Qt tests — **PASS in PR CI run [46930859746](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/46930859746)**.
- [ ] Verify the ARM64 installer filename and bundled architecture-matched runtime.
- [ ] Verify the ARM64 installer filename and bundled architecture-matched runtime.
- [ ] Install on a native Windows ARM64 device and verify runtime installation/upgrade behavior.
- [ ] Launch and exercise core media/workspace flows on Windows ARM64.
- [ ] Run the legacy WavConverter on representative WAV fixtures; verify conversion succeeds, output metadata/content is valid, and the result plays correctly on a native ARM64 device.

### Minimum supported OS runtime

- [x] Verify launch on Windows 10 version 1809 (owner-reported manual result).
- [x] Verify launch on Ubuntu 22.04 (owner-reported manual result).

### Linux — Release package and launch

- [ ] Configure the Linux target using a CMake version supported by the selected Qt (Qt 6.11: 3.22+; Qt 6.12: 3.25+) and verify the Linux branch is selected. If reproducing the old 3.21–3.24 guard regression, use a compatible older Qt package rather than Qt 6.12.
- [x] Build Release with packaging enabled and inspect package outputs — **FAIL; RECHECK AFTER W2 FIX** (archive and DEB were not produced).
- [ ] Launch the Release package on the target Linux system.
- [ ] Verify required Qt runtime components load.
- [ ] Verify the application does not depend on development-machine library paths.
- [ ] Verify basic startup and desktop filesystem access.

### General media/workspace behavior

- [x] Delete a WAV file through the app's media browser and verify the open playlist marks it missing immediately — **FAIL; RECHECK AFTER W3 FIX**.
- [ ] Delete a referenced WAV externally and verify the open playlist marks it missing without reopening.
- [ ] Restore the same WAV path and verify the missing state clears.
- [ ] Repeat external delete/restore in a newly created nested `SONGS` directory and verify directory watches are re-registered.
- [ ] Switch workspaces while external filesystem events are pending and verify no stale state leaks between workspaces.
- [ ] Verify the 2-second fallback reconciliation refreshes media validity when one or more directory watches cannot be registered.
- [x] Switch to a workspace with no playlists and verify stale song rows disappear — **FAIL; RECHECK AFTER W4 FIX**.

The checked items above reflect owner-reported manual results. A checked `FAIL — RECHECK` item records that the test was performed, not that the acceptance criterion passed. CI evidence and manual runtime validation remain separate. macOS 11 runtime validation is intentionally removed from this checklist because the owner has no environment in which to perform it; this does not change the project's currently documented macOS deployment target.


## Completed workstream — minimal QML-module source classification

**Status:** DONE; MERGED; CI GREEN  
**Branch:** `refactor/qml-module-sources`  
**Base:** `dev` at `49a6414d1855cea50c7d5c34aeca6ad8669654ba`  
**Merge:** PR #22 squash-merged as `a334d394838c5a3739c434dd327207c9b5255904`; final-head CI run [46682150532](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/46682150532) passed all five jobs.  
**Scope:** simplify the source list passed to `qt_add_qml_module()` without introducing additional libraries or redesigning application architecture. This is a deliberately small CMake organization change for a local desktop application.

### Goal and design decisions

Keep `QML_FILES` in `qt_add_qml_module()`. Keep only C++ headers/types whose Qt QML registration metadata or QML-facing type declarations must be processed as part of the QML module:

- `UiCore` — `QML_ELEMENT` / `QML_SINGLETON`; application facade and composition root.
- `SoundCore` — `QML_ELEMENT` / `QML_SINGLETON`; playback facade.
- `SdContentModel` — `QML_ELEMENT`; filesystem/import model exposed to QML.
- `PlaylistModel` — `QML_ELEMENT`; playlist model exposed to QML.
- `SoundPlayer` — retain its QML registration/type metadata because QML refers to `SoundPlayer.PlayEgo` and `SoundPlayer.PlaySd` in `PlaylistEditor.qml` and `SdContentEditor.qml`, even though QML does not construct it directly.

Move all other application C++ implementation sources into `target_sources(${EGOGIG_APP_TARGET} PRIVATE ...)` on the same executable. Do not create separate `AudioEngine`, `PlaylistCore`, or `ApplicationServices` libraries in this pass.

Do not change source-file locations, class ownership, class responsibilities, public QML API, runtime behavior, or the explicit constructor-injection model. In particular, keep `UiCore` as the QML facade/composition root, `SoundCore` as the playback facade, and preserve the existing `PlaylistService` / `PlaylistModel` ownership relationship.

### Implementation plan

1. **Establish the baseline.** Inspect the current `MainApplication/CMakeLists.txt`, the target's complete source list, Qt QML registration macros, generated QML module metadata, and the current build/test configuration. Record the existing build/test baseline before editing.
2. **Make the smallest CMake change.** Keep QML files and the five QML-registered C++ types in `qt_add_qml_module()`. Move ordinary implementation `.cpp` files and non-QML headers to `target_sources(${EGOGIG_APP_TARGET} PRIVATE ...)`. Preserve Qt's processing of the registered headers; do not assume that removing all non-QML sources from the module is safe. For `SoundPlayer`, retain the header where its QML registration metadata is processed while allowing its implementation source to be an ordinary executable source.
3. **Validate QML contracts and builds.** Confirm all five types remain registered; verify `SoundPlayer.PlayEgo` and `SoundPlayer.PlaySd` remain available to QML; build the app on all CI platforms; build and run all eight Qt Test targets; verify an ordinary configuration with `BUILD_TESTING=OFF` does not generate/build test targets.
4. **Update documentation.** Reconcile `docs/ARCHITECTURE.md` and `docs/AI_CONTEXT.md` with the final source classification and rationale; update this handoff with implementation and validation evidence.
5. **Review and deliver.** Inspect the complete diff for unintended source/API/behavior changes, group the work into one cohesive logical commit, and open a PR targeting `dev`. Do not merge that PR without the owner's separate explicit approval.

### Acceptance criteria

- `qt_add_qml_module()` contains QML files and only the five QML-registered C++ types/headers that require QML module processing.
- Remaining application C++ implementation sources are attached to the same executable through `target_sources()`; no new application libraries are introduced.
- All existing QML registrations and the two `SoundPlayer` enum references remain functional.
- Debug build and all eight tests pass on Ubuntu, macOS, and Windows CI.
- Release application builds pass on Ubuntu and Windows CI.
- A normal build with `BUILD_TESTING=OFF` does not build test executables.
- No changes to runtime behavior, class ownership, file layout, QML API, or dependency-injection design.
- Architecture and AI-context documentation match the resulting CMake structure.

### TDD and scope discipline

This is a build-configuration refactor, not a new runtime feature. Start from the existing green test/build baseline and retain the existing regression suite. Add a focused regression check only if inspection reveals a QML registration contract not currently covered; do not add brittle tests that merely assert textual CMake source-list contents. Keep the change limited to the agreed CMake source classification.

### Progress

- [x] PR #21 squash-merged into `dev` as `49a6414d1855cea50c7d5c34aeca6ad8669654ba`.
- [x] Created `refactor/qml-module-sources` from the merged `dev` head.
- [x] Recorded and approved this plan before implementation.
- [x] Inspect the source list and QML registration macros; preserve the five QML-registered headers in the QML module.
- [x] Reclassify the remaining application C++ headers/implementations and generated RCC sources with `target_sources()` on the same executable.
- [x] Update `docs/ARCHITECTURE.md` and `docs/AI_CONTEXT.md`.
- [x] Open PR #22 targeting `dev`: https://github.com/DIME-TILL-DEATH/EgoApp/pull/22.
- [x] Confirm the complete five-job CI matrix on the final PR head; all five jobs passed, including all eight Debug test targets on Ubuntu, Windows, and macOS.
- [x] Review final CI and PR diff; owner explicitly authorized squash merge.
- [x] Squash-merge PR #22 into `dev` as `a334d394838c5a3739c434dd327207c9b5255904`.

---

## How to use this file

1. Read the current planning status and next action first. Completed workstream sections are historical evidence only.
2. Verify the current branch and repository state; this file is a checkpoint, not proof that the repository has not changed since the date above.
3. Work on one logical subtask at a time. For a new feature or behavior change, follow TDD: add or adjust a failing test first, implement the smallest change, then run the relevant suite and broader regression tests.
4. Update this file in the same logical change as implementation or test changes:
   - update the status and evidence;
   - check off only items that are actually complete;
   - record newly discovered risks, decisions, and deferred work;
   - refresh **Next action** so another session can continue without reconstructing the history.
5. Do not mark a task complete because code exists. Completion requires its acceptance criteria and verification evidence.
6. Keep detailed component contracts in `docs/ARCHITECTURE.md`, project-specific implementation context in `docs/AI_CONTEXT.md`, and platform claims in `docs/PLATFORM_SUPPORT.md`. This file coordinates work; it should not duplicate those documents.

### Status vocabulary

- **NOT STARTED** — no focused work has begun.
- **IN PROGRESS** — active work is underway; acceptance criteria remain.
- **PARTIAL** — useful implementation exists, but an explicit gap or dependency remains.
- **BLOCKED** — cannot proceed until a named dependency or decision is resolved.
- **DONE** — acceptance criteria are met and evidence is recorded.

Use these labels consistently. A checked box means the specific subtask is complete, not merely investigated.

## Companion firmware repository

- Firmware source: [DIME-TILL-DEATH/EgoGIG](https://github.com/DIME-TILL-DEATH/EgoGIG), default branch `main`.
- For released behavior, inspect the newest relevant [tag](https://github.com/DIME-TILL-DEATH/EgoGIG/tags); compare with `main` for unreleased changes. Verify `FIRMWARE_VER` in `src/options.mk` at the exact ref and record the tag/commit used.
- Key inspection points: `src/include/ffconf.h` (FatFs configuration), `src/application/` (device application and UI), `src/include/` (firmware configuration and shared definitions).
- Snapshot checked 2026-11-29: `main` commit `0de5fa0ed97411b39cc1c98e40972767b7006a4f`, `FIRMWARE_VER=1.04.08`; FatFs has `FF_USE_LFN=3`, `FF_MAX_LFN=255`, `FF_CODE_PAGE=866`, `FF_LFN_UNICODE=0`. Long names and CP866 are configured, but the FatFs API is not UTF-8; UI rendering must be audited separately. This snapshot is not a substitute for checking the latest released tag.

## Completed workstream — macOS bundle and CMake cleanup (PR #21)

**Status:** MERGED; CI GREEN  
**Branch:** `fix/macos-bundle-cmake-cleanup`  
**Base:** `dev` at `38593811b2812b33cf5a33b63d3361203f5efb97`  
**Scope:** implement the approved macOS icon, CMake structure/dependency/options, generated-file, and packaging cleanup. Each numbered task below is intended to be one logical commit. Keep notarization credentials and `deploy_mac/Standalone/notarization.txt` local-only; maintain the approved manual notarization documentation, but do not automate notarization or commit credentials.

### Completed scope

The approved CMake, packaging, generated-file, deployment-tool, target-graph, Windows installer, Linux runtime-deployment, Qt resource-generation, test-target isolation, and manual Standalone notarization-documentation tasks were implemented and merged in PR #21. The final PR CI evidence is recorded in the PR and the platform/build documentation. The separate bundle-validation script (C14) was intentionally dropped by owner decision; it is not outstanding work.

### Audit findings and current decisions

- The tracked macOS icon is `MainApplication/icons/EgoGig-App.icns`. It remains a target source for dependency tracking, and a CMake `POST_BUILD` command explicitly copies it into `$<TARGET_BUNDLE_DIR:egogig>/Contents/Resources`; the owner-side Release build demonstrated that `MACOSX_PACKAGE_LOCATION` alone did not populate the bundle. `MACOSX_BUNDLE_ICON_FILE` matches `CFBundleIconFile` in `Info.plist`. Per owner decision, no separate post-deployment bundle validator is added; the explicit copy runs before deployment/signing/packaging. The owner confirmed that the icon appeared after installation with the explicit-copy workaround. This is one successful owner-side validation, not yet evidence of repeatability.
- macOS Release packaging keeps its generated staging under the build tree, then copies the signed App Store installer to `deploy_mac/AppStore/EgoGig.pkg` and the signed pre-notarization Standalone installer to `deploy_mac/Standalone/EgoGig.pkg`. The manual guide does not expect Developer ID Installer to appear in `security find-identity -v -p codesigning`; it checks the full identity list separately.
- All remaining project options are declared at the root: `EGOGIG_SKIP_QT_OS_CHECK=OFF`, `EGOGIG_VERIFY_MIN_MACOS=ON`, `EGOGIG_ENABLE_RELEASE_PACKAGING=ON`, and `EGOGIG_BUILD_CONVERTER=ON`.
- The root CMake file is the only `project()`/minimum-version boundary; C++17 and AUTOMOC are set once. Platform executable names remain explicit.
- QML output/import configuration is declared once and points into the build tree. Windows `version.rc` and Windows/Linux/macOS package staging outputs are also redirected to the binary tree.
- MainApplication explicitly links `Qt6::Gui` for `QGuiApplication` and `Qt6::Svg` for QML SVG resources. WavConverterShell explicitly links `Qt6::Concurrent`, which is used by `QtConcurrent::run()`.
- Release packaging post-build commands use `$<CONFIG:Release>` and are available to multi-config generators. Debug CI explicitly disables packaging to avoid requiring local installer/deployment tools.
- Platform packaging tools are discovered with `find_program(... REQUIRED)` only when a Release packaging configuration is generated. The hard-coded Linux qmake home-directory path has been removed.
- On desktop, `EGOGIG_BUILD_CONVERTER=OFF` omits both WavConverterShell and its otherwise-unused WavConverterLib target. Android/iOS retain the library target. Desktop Release packaging rejects a disabled converter because the package pipeline requires it.

**Notarization boundary:** notarization remains manual. The maintained, non-secret Russian guide is `deploy_mac/Standalone/manual_notarization.md`. CMake only stages the already-signed package at `deploy_mac/Standalone/EgoGig.pkg`; it never contacts Apple. The owner has created and validated the `AMT-Notarization` profile locally in Keychain. On another Mac, first check it with `xcrun notarytool history`; if absent, create an app-specific password in Apple Account and store credentials under the same profile name. `notarization.txt` is no longer tracked and is ignored so it can remain a private local quick-command note. No credentials or API keys belong in Git.

### Commit discipline

One commit per task (M1, C1–C6, C7 documentation/validation, C8 Linux converter target-name correction, C9 Windows resource template path correction, C10 Android application target-name preservation, C11 final CMake cleanup, C12 installer input and target-ordering correction, C13 Linux helper dependency deployment, C14 removal of the bundle-check script and regression tests, C15 Release build-rule diagnostics, C16 converter resource-generation order correction, C17 test-target CMake isolation); do not create micro-commits for intermediate edits. Update this checklist and evidence in each task's own commit. If a task proves too broad, split it only before implementation and update this plan first.

---

## Historical planning checkpoint (superseded)

At this earlier checkpoint, the T1–T6 engineering plan (including T3–T5 and PR #21/#22 build/QML refactors) was complete and no implementation workstream was active. That status was superseded on 2026-12-02 when the owner approved the packaging-reliability and workspace-defect workstream described at the top of this file. The candidate feature ideas below remain unapproved and are not part of PR #25.

---


## Repository history and branch policy

**Verified branch baseline at topic-branch creation (2026-12-01):**

| Branch | Head | Role |
|---|---|---|
| `dev` | `38593811b2812b33cf5a33b63d3361203f5efb97` | Active integration/development branch |
| `master` | `56f1c5cdc315d9848c7f778c3d822d729d230c60` | Release branch; unchanged by the history normalization |

`dev` and `master` are the only permanent branches. The temporary `backup/dev-before-linear-history-2026-11-30` ref was deleted after the owner confirmed that the local repository had synchronized successfully. PR #12 (`test/uicore-facade-baseline`) was squash-merged as `32affbb8e309c16aaba36b2fae516b4996f7d9fa`; PR #13 (`refactor/uicore-dependency-seams`) was squash-merged as `b32475850624746c9fb8021bcd1d95b4f8f12f1d`; PR #14 (`refactor/uicore-workspace-transactions`) was squash-merged as `fcb339556a239ad007866aae2e7994337509f543` after all three CI platforms passed. PR #15 (`refactor/workspace-coordinator`) was squash-merged on 2026-11-30 as `4e5823d10c9b1a268d243c7c85e70d54cf748385` after Ubuntu, Windows, and macOS CI passed in [run 46445485442](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/46445485442). PR #16 (`refactor/localization-service`) was squash-merged on 2026-11-30 as `a4e5507eca2465baf4ad2f4275f0a15cefc37504` after all three CI platforms passed for the exact PR head `8bcda6615f25c770bd222252ad0f53ffc6c5af5a` in [run 46454539236](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/46454539236). PR #17 (`refactor/external-tool-launcher`) was squash-merged as `4f0b7b722004a9acdfb82601e85d9076ffc948c8` after Ubuntu, Windows, and macOS passed in [run 46459698706](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/46459698706). T4.5 is complete. PR #18 (`refactor/uicore-facade-closure`) was squash-merged on 2026-11-30 as `813816b6acfeea59e54c937960d4d2061c90ea6c`; all five CTest targets passed on all three platforms for code head `9a2e6a045a771201bc680e0520a30d65f0627cb1` in [run 46465750778](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/46465750778), and final docs-only head `d247606b2ba2d3cbdf165864f0004f693dd634e3` passed in [runs 46468524535](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/46468524535) and [46468535780](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/46468535780). T4 is DONE.

### Branch workflow

- Keep `dev` and `master` as the only long-lived branches.
- Create feature branches from the current `dev` for implementation, tests, and build changes; open PRs targeting `dev`.
- Use squash merge by default. Avoid merge commits on `dev`; delete topic branches after successful merge.
- Documentation-only maintenance may be committed directly to the currently active branch.
- Never rewrite `master`. Rewrite shared `dev` history only with explicit owner authorization, a temporary backup ref, and final tree validation. The 2026-11-30 normalization was explicitly authorized and is complete.
- Keep `master` separate from `dev` unless an explicitly authorized release integration is requested.

## T1 — Record and reconcile the current architecture

**Status:** DONE  
**Verified baseline:** `dev` at `c2302597c6cb457244eda0856ecd523ad57f2788` (after T2 PR #8 squash merge).

### Completed

- [x] Reconciled platform claims: Ubuntu 22.04 is the only claimed Linux baseline; macOS 11 / Qt 6.7 and Windows 10 1809 / Qt 6.11–6.12 remain target requirements with validation caveats.
- [x] Corrected the README Linux row; removed unsupported Ubuntu 24.04 and Debian 12 claims.
- [x] Verified the architecture flow against current source and CMake: QML → UiCore/SoundCore; UiCore → PlaylistService/SdContentModel; playlist storage/repository/model; SD model and Qt decoder; SoundCore/audio playback pipeline.
- [x] Documented UiCore and SdContentModel responsibilities and their current boundaries without claiming that their audits/refactors are complete.
- [x] Reconciled the documented automated test inventory with the existing three Qt Test targets and the Debug-only CI matrix. Hardware, QML automation, minimum-OS runtime, and release packaging remain separate validation areas.
- [x] Updated AGENTS.md and the agent-specific instruction files to require documentation and HANDOFF updates in the same coherent change.
- [x] Updated branch references and status information to the current repository state.

### Evidence and limitations

- Repository documentation inventory: README.md, AGENTS.md, CLAUDE.md, GEMINI.md, QWEN.md, HANDOFF.md, and the three files under docs/.
- Current branch refs at verification: `dev=c2302597c6cb457244eda0856ecd523ad57f2788`, `master=56f1c5cdc315d9848c7f778c3d822d729d230c60`. Temporary branches are not long-lived; the GitHub connection used for this work does not expose a branch-delete operation.
- CI currently builds/runs the three test targets in Debug on Ubuntu 22.04 / Qt 6.12.1, macOS 15 Intel / Qt 6.7.3, and Windows Server 2022 / Qt 6.12.1. It does not build the full application in Release.
- Documentation-only change; no source or runtime tests are required for this workstream. Documentation content and GitHub refs are rechecked after commit.

---
## T2 — Complete the audio-core test protection

**Status:** DONE  
**Relevant code/tests:** `MainApplication/audio/`, `MainApplication/tests/audio_tests.cpp`, `MainApplication/tests/soundcore_tests.cpp`

### Already implemented

- [x] AudioMixer tests cover synchronized reads, short/finished streams, channel/volume/mute routing, clipping, frame alignment, position accounting, and transactional seek/read rollback.
- [x] DecodeStream tests cover generated PCM fixtures, spool limits and cleanup, seek-ahead, cursor accounting, stop/restart session isolation, and decoder terminal errors.
- [x] SoundPlayer tests use an injected fake AudioOutput; no physical audio device is required. Existing cases cover invalid modes, Track 2-only playback, delayed data arrival, pause/resume, stop/restart, output/decode errors, short-track drain, and output-buffer drain.
- [x] SoundCore tests cover model/index validation, source switching, QML-facing state/progress, invalid requests preserving active playback, and metadata cleanup after error/completion.

### Remaining work

- [x] Merge the playlist test-fixture correction from PR #4 into `dev` (squash merge `ff6f4321b6d9d26dc8efa1b736bec8b416c06c0c`).
- [x] Re-run all three Qt Test targets on updated `dev`; run `45973266798` passed on commit `f3241bc04eb545154e902cd3f9dbb21aee7b588d`.
- [x] Review remaining SoundPlayer transition/error cases against the state machine; add tests only for uncovered behavior rather than duplicating existing cases. PR #8 adds failed second-track startup rollback and a successful subsequent playback check.
- [x] Add SoundCore integration coverage that verifies audio-output failure clears playback state, source metadata, duration, and position.
- [x] Complete a three-platform CI run for the exact PR #8 head SHA before marking T2 DONE (run 46163762839).
- [x] Keep production QAudioSink adapter/hardware behavior explicitly classified as platform integration testing, not as covered by the fake output tests.

### Acceptance criteria

- [x] All three Qt Test targets pass on `dev`.
- [x] SoundPlayer state transitions and terminal paths have deterministic hardware-independent coverage, including failed second-track startup rollback and successful subsequent playback.
- [x] SoundCore-facing playback metadata/state is verified for normal completion, stop, source switch, decoder errors, and audio-output errors.
- [x] Any untested hardware/QML behavior is documented as a manual or separate integration check.

### Current evidence and dependency

Final T2 audit (2026-11-28): reviewed `SoundPlayer` fake-output tests and `SoundCore` integration coverage against the implementation state machine. PR #8 added `soundPlayerRollsBackWhenSecondTrackCannotBeOpened()` and `outputErrorClearsSoundCorePlaybackMetadata()`; the production code was unchanged. PR #8 was squash-merged into `dev` as `c2302597c6cb457244eda0856ecd523ad57f2788`. CI run [46163762839](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/46163762839) passed all three Qt Test targets on Ubuntu 22.04 / Qt 6.12.1, macOS 15 Intel / Qt 6.7.3, and Windows Server 2022 / Qt 6.12.1 for the exact PR head SHA `18863e8d46e47be51cd85af420e9f939ebff3501`. A second PR-triggered run for the same SHA had Ubuntu and Windows green while macOS was still in progress at the time of merge; the complete successful run above is the acceptance evidence. The post-merge `dev` CI run [46164386452](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/46164386452) was still in progress when this handoff was prepared. QAudioSink hardware and QML automation remain separate integration checks.

The three test targets passed on PR #4 head `36b0c1462d7ef6e4ea3a6bb3f159a5a11eae4c31` (2026-11-27), on Ubuntu 22.04 / Qt 6.12.1, macOS 15 Intel / Qt 6.7.3, and Windows Server 2022 / Qt 6.12.1. The successful Pull Request workflow run is [45971998479](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/45971998479). PR #4 was squash-merged into `dev` as `ff6f4321b6d9d26dc8efa1b736bec8b416c06c0c`.

The post-merge Push workflow run [45973266798](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/45973266798) completed successfully on `dev` commit `f3241bc04eb545154e902cd3f9dbb21aee7b588d`: all three targets passed on Ubuntu 22.04 / Qt 6.12.1, Windows Server 2022 / Qt 6.12.1, and macOS 15 Intel / Qt 6.7.3. An earlier post-merge run was superseded by the HANDOFF-only documentation update; this successful run includes that update. The fixture correction fixes a pre-existing assumption in `repositoryCreatesDiscoversAndRemovesNestedPlaylists()`: the shared test setup creates a default `PLAYLIST/Test` directory, while the repository test expected only the three directories it created.

The CI cleanup also updates `actions/checkout` and `actions/upload-artifact` to Node.js 24-compatible v7 releases, replaces the machine-specific absolute SoX symlink with a sibling-relative link, removes a noisy warning for unsupported PlaylistModel roles (and adds a regression test), replaces a deprecated QDateTime constructor, and installs the Linux VA-API / PipeWire runtime libraries used by Qt Multimedia tests.

One non-blocking CMake warning remains on Qt 6.12.1: Qt's optional `Qt6QmlAssetDownloaderPrivate` plugin dependency lookup cannot find the separate `Qt6TaskTree` module. The application does not use TaskTree; the module is a Qt technology preview. Expected FFmpeg warnings from tests that intentionally open invalid media are retained because they verify decoder-error paths.

---

## T3 — Audit SdContentModel

**Status:** COMPLETE (2026-11-30)  
**Merged PR:** #10, squash commit `9ce736aa13cab7fe35300c10759e08c6f6ed7ee3` on `dev`. CI run [46417482015](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/46417482015) passed all four test targets on all three platforms for the same source/build/test tree; the difference from the T3-only PR head was limited to two documentation files.  
**Relevant code:** `MainApplication/sdcontentmodel.cpp/.h`, `SdProxyModel`, QML callers, WAV import/conversion code, and SoundCore's SD-model integration.  
**Dependency:** T3 establishes the workspace/media and import contracts before UiCore workspace coordination or T5 assembled flows rely on them.

### Completed initial responsibility and call-flow map (2026-11-28)

- `SdProxyModel` filters the `QFileSystemModel` tree for the workspace media browser.
- `SdContentModel` owns the workspace root presented to the file model, selected-path/filter/track-selection state, folder and file operations, MIDI copying, asynchronous `QAudioDecoder` WAV preparation, and QML progress/error/completion signals.
- `UiCore::initialize()` and `UiCore::setWorkspace()` pass the selected workspace to `SdContentModel::setWorkspace()`; the model is also used directly by `Main.qml` and `SdContentEditor.qml` for filtering, selection, folder/file operations, import, and progress.
- `SoundCore` consumes the SD proxy model at the playback integration boundary. Proxy indexes are transient and must be reacquired after model changes.

### Confirmed filesystem findings and fixes

1. **Deletion through a symlinked SONGS root could remove data outside the workspace.** The previous check canonicalized both the selected item and `<workspace>/SONGS`, but did not prove that SONGS itself was a real directory directly under the canonical workspace. A failing regression test reproduced deletion of an external file on Ubuntu. `deleteObject()` now rejects a symlinked/non-directory SONGS root, validates its canonical location against the workspace, and rejects targets outside the root. Tests cover the symlink case on Linux/macOS and normal in-workspace deletion; the symlink test is skipped on Windows runners where directory-symlink creation is not guaranteed.
2. **Folder creation had incorrect destination semantics and accepted traversal.** Focused tests reproduced failure to create a folder with an empty selection when SONGS already existed, failure when a file was selected, and creation of `../Escape` outside SONGS. `addFolder()` now defaults an empty selection to SONGS, uses the selected file's parent directory, validates a single path component, checks the destination directory's canonical containment, and reports creation failures.
3. **Content import could write through an unsafe SONGS root and silently hide MIDI copy failures.** Tests reproduced copying a MIDI file through a symlinked SONGS root and an unreported name collision. `addContent()` now validates the workspace/root, requires the selected index to belong to its proxy model, resolves file selections to their parent directory, and checks canonical destination containment before importing. `addMidi()` checks the source, rejects existing/dangling destination paths without overwriting them, and reports failed copies.
4. **WAV import could truncate an existing destination before decode success and leave the progress queue unfinished after decoder errors.** A failing test reproduced both destination loss and missing `decodingFinished`. WAV output now uses `QSaveFile` beside the destination: a placeholder header and decoded PCM are written to the temporary file, the final RIFF header and size/alignment limits are validated, and only then is the file committed. Invalid buffers/partial writes, decoder errors, output-open failures, and finalization failures cancel the temporary file and report errors; decoder failure advances the queue so completion is eventually emitted. Overlapping `addContent()` batches are rejected while a WAV batch is active.
5. **The media browser and model-index boundaries had Qt Model/View contract defects.** The proxy filter used a substring match and exposed `MYSONGS` alongside `SONGS`; it now exposes only an actual directory named exactly `SONGS` at the workspace root. `deleteObject()` and `fileNameAt()` now reject indexes not owned by the proxy model before mapping them. Successful deletion no longer emits `dataChanged` for the removed row, and a failed remove returns without invalidating the proxy as if deletion succeeded.

### Test infrastructure and evidence

- Added `sdcontentmodel_tests` to CMake/CTest and the three-platform Debug CI build matrix.
- Regression cases cover external deletion/import through a symlinked SONGS root, normal in-workspace deletion, empty-selection and selected-file folder creation, path-traversal rejection, exact SONGS-root filtering, foreign/stale model-index rejection, deletion notification correctness, stale selection rejection, missing-workspace rejection, MIDI import/collision preservation, injected MIDI partial-write/commit failures, injected MIDI source-read failure after a successful 64 KiB block, WAV decoder-failure destination preservation/queue completion, injected WAV partial-write/commit failures, and successful WAV output/header validation. All cases passed in the final three-platform CI matrix.
- Historical audit runs [46170481950](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/46170481950), [46237478574](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/46237478574), [46238355371](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/46238355371), and [46239360002](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/46239360002) validated the initial model/index, symlink-component, and workspace-switch fixes. The latest full matrix on the workspace-root/persistent-index fixes passed all four Qt Test targets on Ubuntu 22.04 / Qt 6.12.1, macOS 15 Intel / Qt 6.7.3, and Windows Server 2022 / Qt 6.12.1 in [CI run 46265003070](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/46265003070); `sdcontentmodel_tests` reported 29 passed cases on Ubuntu. The MIDI source-read failure test was added after that run and is not yet CI-verified. Windows skips six symlink-specific cases where directory-symlink creation is not guaranteed.

### Operation contracts and failure semantics

| Operation | Success | Failure / cancellation | Batch semantics |
|---|---|---|---|
| `addFolder()` | Creates one validated folder under SONGS or the selected folder (a selected file resolves to its parent). | Invalid name/index/workspace, symlink traversal, existing name, or mkdir failure emits `errorOccured`; no folder is created outside the canonical SONGS tree. | Synchronous, one operation; no partial batch. |
| `deleteObject()` | Removes one existing item inside the canonical SONGS tree. | Foreign/stale index, unsafe root/target, symlink component, or remove failure is rejected; no outside target is removed. | Synchronous, one item. |
| MIDI import | Each source is copied to a same-directory `QSaveFile` and committed only after complete input/output. | Source open/read, destination open/write, collision, or commit failure cancels the temporary destination; source and any previous destination remain intact. | Files are independent: successful earlier copies remain when a later item fails; errors are reported and processing continues. |
| WAV/MP3 preparation | Each decoded source is written to a same-directory `QSaveFile`; the RIFF header is finalized and committed only after successful decode and validation. | Decoder, output-open/write/flush/commit, invalid buffer, RIFF limit/alignment, or workspace-switch cancellation cancels the current temporary file. | WAV items run sequentially; a failed item reports an error and the queue advances. Completed items remain. Workspace change cancels the active item and drops pending items, then emits terminal `decodingFinished`. |
| `addContent()` | Validates the active workspace and destination, processes MIDI first, then starts the WAV queue. | Missing workspace, unsafe SONGS/destination, foreign index, or overlapping import is rejected before processing. | Explicit partial success: committed MIDI and completed WAVs are retained; failed items do not roll back earlier successes. |

The tests exercise source-read failure after a successful 64 KiB MIDI read, MIDI/WAV partial output writes and commit failures, WAV decoder failure, workspace-switch cancellation, mixed MIDI/WAV partial success, collision preservation, missing workspace, and path/index/symlink failures. The new MIDI source-read regression and all four test targets passed in CI run [46415314595](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/46415314595): 30 `sdcontentmodel_tests` cases passed on Ubuntu and macOS; Windows CTest passed all four targets. Six symlink-specific cases are conditionally skipped on Windows when directory-symlink creation is unavailable.

Injected writer failures are the deterministic CI representation of storage write/commit failures (including the relevant low-space failure path); they do not simulate a real filesystem returning ENOSPC. Physical SD removal/mount loss cannot be reliably reproduced by generic hosted runners and remains a device-level manual acceptance item. A mounted directory path can remain present after the underlying device is removed, so `QFileInfo::isDir()` alone is not a complete mount-health detector.

### Responsibility boundary and extraction decision

Keep `SdContentModel` as the QML-facing filesystem/model facade: workspace-rooted `QFileSystemModel`, `SdProxyModel`, selection/filter state, index validation, folder/deletion operations, and QML notifications. It currently also orchestrates MIDI copying and asynchronous WAV decoding. The audit found no need for a broad extraction before UiCore work; doing so now would enlarge the change surface without fixing a remaining contract defect.

**Future extraction candidate (medium priority):** a `MediaImportService` owning MIDI/WAV preparation, per-file transactional output, queue/cancellation state, and injectable reader/writer/decoder adapters. If pursued later, migrate in stages: (1) specify and unit-test the service API and per-item/batch outcomes; (2) move MIDI copy and transaction handling; (3) move WAV queue/decoder orchestration; (4) leave `SdContentModel` delegating while preserving its existing QML properties, invokables, and signals. Do not combine this extraction with T4 UiCore decomposition.

### Work items

- [x] Map responsibilities and public entry points across the model, proxy, QML, UiCore, and SoundCore integration.
- [x] Trace the current QML/UiCore call flow for workspace selection, browsing, folder operations, deletion, import, and playback.
- [x] Audit filesystem/import failure paths: missing workspace, unreadable sources, partial reads/writes, destination collisions, commit failures, symlink traversal, and cancellation. Low-space write/commit failure is covered through injected writers; physical SD removal is documented as device-only validation.
- [x] Correct exact SONGS-root filtering, foreign/stale index handling, deletion notifications, nested symlink traversal, and workspace-root validation.
- [x] Verify transactional WAV and MIDI output, including source-read failure after a successful block, partial writes, and commit failures.
- [x] Define success, failure, cancellation, and partial-success semantics for single and batch operations.
- [x] Identify and prioritize the MediaImportService extraction candidate; defer implementation until separately authorized/planned.

### Acceptance criteria

- [x] Initial responsibility and QML/data-flow map recorded.
- [x] Significant folder, delete, MIDI, WAV, and mixed-batch operations have documented success/failure/cancellation/partial-success semantics.
- [x] Risks and extraction candidates are prioritized and justified.
- [x] Tests cover critical error paths and preserve source files and previous destinations.
- [x] No unrelated refactor is introduced; any future import-service migration has a staged plan.

**T3 outcome:** complete for the software-level contracts and automated regression scope. Physical SD removal and real-device low-space behavior remain on the device acceptance checklist; they are not represented as CI-certified.

---

## T4 — Audit UiCore

**Status:** DONE (2026-11-30) — T4.0–T4.6 are merged; facade boundary, extracted services, regression tests, and documentation are complete.  
**Relevant code:** `MainApplication/uicore.cpp/.h`, `uicoredependencies.h`, `workspacecoordinator.cpp/.h`, `localizationservice.cpp/.h`, `externaltoollauncher.cpp/.h`, `externaltoolplatform.cpp`, QML callers, PlaylistService, SdContentModel, SoundCore.  
**Current branch baseline:** PR #12 was squash-merged as `32affbb8e309c16aaba36b2fae516b4996f7d9fa`; PR #13 as `b32475850624746c9fb8021bcd1d95b4f8f12f1d`; PR #14 as `fcb339556a239ad007866aae2e7994337509f543`; PR #15 as `4e5823d10c9b1a268d243c7c85e70d54cf748385`; PR #16 as `a4e5507eca2465baf4ad2f4275f0a15cefc37504`; PR #17 as `4f0b7b722004a9acdfb82601e85d9076ffc948c8`. PR #18 is active on `refactor/uicore-facade-closure`; code head `9a2e6a045a771201bc680e0520a30d65f0627cb1` passed all five test targets on Ubuntu, Windows, and macOS in [CI run 46465750778](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/46465750778).

### Initial audit completed (source/QML inspection, 2026-11-28)

- [x] Inventory QML-facing properties, invokable methods, signals, constructor, and initialization entry point. The full contract and caller map are recorded in `docs/ARCHITECTURE.md`.
- [x] Trace the current QML flow: Main.qml initializes UiCore and selects a workspace; MainMenu invokes language/manual/converter actions; PlaylistEditor uses playlist selection/lifecycle/check APIs; SdContentEditor and Main.qml use SdContentModel directly for browser/import/progress operations; CheckResultWindow consumes playlist result/load-issue signals.
- [x] Confirm existing lower-level boundaries: PlaylistService owns playlist lifecycle/validation and workspace path; SdContentModel owns media browsing/import; SoundCore owns playback.
- [x] Identify the three main extraction candidates: workspace coordination/settings, localization/translator lifecycle, and platform-specific document/process launching.

### Findings to address before extraction

1. Workspace startup originally marked `m_initialized` before setup and ignored default-directory `mkpath()` failure. T4.2 implementation (PR #14) checks creation/validation, reports failure, and leaves initialization retryable; T4.3 moves that policy into WorkspaceCoordinator.
2. Workspace switching originally updated collaborators without rollback. T4.2 implementation (PR #14) checks settings sync, restores the previous preference on failure, and preserves PlaylistService models when candidate repository loading fails; PR-head CI passed on Ubuntu, macOS, and Windows.
3. Language switching removes the current translator before confirming the new catalog loads; the requested language is persisted before success. The autoselect/default translator path bypasses the common QML retranslation call.
4. Detached process launch results and Android/iOS manual-file copy results are ignored. The Linux legacy converter branch constructs a process but does not start it.
5. At the initial audit no UiCore-specific test target existed. PR #12 added uicore_tests and PR #14 extends it with workspace startup/switching failure coverage; localization and external-launch cases remain for T4.4/T4.5.

These are source-level findings, not claims that a data-loss incident or every platform-specific failure has been reproduced. Preserve the existing QML API names/signatures while extracting.

### Detailed decomposition work breakdown (T4)

**Entry condition:** T3 has completed its SdContentModel responsibility and import/filesystem audit, and the resulting workspace/media contracts are documented. This condition is met on the current `dev` baseline.

#### T4.0 — Freeze and protect the existing UiCore facade contract
- [x] Create a public API inventory from `uicore.h`: properties, invokables, signals, defaults, and initialization behavior. The inventory is documented in `docs/ARCHITECTURE.md`.
- [x] Map every public member to its QML caller and record observable ordering/notification behavior. The QML call sites and signal consumers were rechecked against all eight files in `MainApplication/qml/`.
- [x] Add and validate baseline tests for current stable behavior: initialization idempotence/notifications, playlist selection/index notifications, and exposed collaborator/model references. PR #12 adds `uicore_tests`; the Ubuntu, Windows, and macOS Debug build and CTest jobs passed.
- [x] Decide which existing quirks are compatibility requirements and which are intentional bug fixes; decisions are recorded in the UiCore contract section of `docs/ARCHITECTURE.md`.

**Deliverable:** reviewed UiCore API/caller matrix and a regression baseline.  
**Exit:** existing QML contract is captured by tests or explicitly documented manual coverage.

#### T4.1 — Establish the UiCore test target and dependency seams
- [x] Add `uicore_tests` to CMake/CTest and the existing three-platform Debug CI matrix (PR #12; final matrix run `46428712130` passed).
- [x] Make UiCore constructible in tests without application-global settings or user-directory policy: add an injected constructor while retaining the default QML constructor.
- [x] Introduce narrow interfaces for settings access (`UiCoreSettingsStore`) and default workspace filesystem operations (`UiCoreWorkspaceFileSystem`), with production Qt adapters and test fakes. No generic DI container/framework is used.
- [x] Add focused tests for injected settings reads/writes/sync and default workspace path/directory creation. Existing baseline tests continue to exercise the default constructor with temporary QSettings/workspace fixtures.
- [ ] Add translator/catalog and external process/file-staging seams; these remain for the later localization and launcher extraction steps.
- [ ] Verify fixture isolation and cleanup across success and failure paths in the complete CI matrix.

**Current implementation:** `MainApplication/uicoredependencies.h` declares the two narrow contracts. The default constructor owns its production adapters; the injection constructor borrows references, so injected dependencies must outlive UiCore. The workspace/filesystem seam now also supports directory/readability validation. T4.2 uses it to check default creation and selected roots; failed initialization remains retryable.

**Deliverable:** deterministic UiCore test harness with controllable settings and default-workspace directory operations.  
**Exit:** all external side effects required by UiCore component tests are substitutable and tests pass in clean CI without touching user data or launching desktop applications.

#### T4.2 — Specify workspace initialization and switching semantics
- [x] Define retryable initialization: failed attempts do not set the initialized flag or publish workspaceChanged.
- [x] Define validation rules: saved/selected roots must be safe, existing directories and readable; only the default root is created automatically.
- [x] Define the two-phase switch: prepare PlaylistService snapshot without mutation → persist/sync preference → commit PlaylistService and SdContentModel → publish notifications.
- [x] Preserve the single workspace source of truth: PlaylistService owns the path; UiCore coordinates it with SdContentModel without caching a duplicate.
- [x] Add regression tests for default creation failure/retry, unreadable initialization/retry, missing selected root, PlaylistRepository preparation failure, settings sync failure/rollback, successful retry, and publication ordering.
- [x] Verify `uicore_tests` and the complete CTest suite on all three CI platforms for the exact PR #14 head SHA `0eaa8a340c7c6c15ddf3d6bd217a8b6bb2cc8fab`; workflow runs [46440286222](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/46440286222) and [46440300056](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/46440300056) passed on Ubuntu 22.04, macOS 15 Intel, and Windows Server 2022.

**T4.2 implementation (retained by T4.3):** PlaylistService::prepareWorkspacePath() loads a complete candidate snapshot without touching active models; commitWorkspace() swaps the prepared models only after preference persistence succeeds. WorkspaceCoordinator now owns this sequence and applies the SdContentModel root; UiCore publishes load diagnostics/workspaceChanged only after the coordinator returns success. The public QML setWorkspace(QUrl) signature remains unchanged; failures are reported through errorOccured. A failed settings sync attempts to restore the previous preference and reports when restoration cannot be confirmed.

**Deliverable:** documented retryable initialization and two-phase workspace transaction contract with regression tests.  
**Exit:** all failure/success expectations pass on the three-platform CI matrix; no tested failure leaves collaborators on different roots.

#### T4.3 — Extract WorkspaceCoordinator
- [x] Move workspace startup policy, default-workspace selection/creation, validation, switching orchestration, and persistence coordination out of UiCore.
- [x] Keep low-level media browsing/import operations inside SdContentModel and playlist lifecycle inside PlaylistService.
- [x] Implement the T4.2 contract with rollback or staged-apply behavior; coordinator returns explicit success/error/load-diagnostic results and does not publish QML notifications itself.
- [x] Keep UiCore as a thin adapter: delegate workspace use cases, preserve the established QML error/signal contract, and select the first playlist only after successful commit.
- [x] Run `uicore_tests`, playlist tests, SoundCore tests, and the full Debug CI matrix for the final T4.3 head; Ubuntu, Windows, and macOS passed in [CI run 46445485442](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/46445485442).

**Current implementation:** `WorkspaceCoordinator` is a non-QML service constructed with references to settings, filesystem, PlaylistService, and SdContentModel. It owns retryable initialization and the two-phase switch. PlaylistService remains the sole owner of the active workspace path. UiCore owns the coordinator and translates its result into the existing QML error, selection, load-issue, and workspace notifications.

**Deliverable:** independently testable workspace coordinator with UiCore facade delegation.  
**Exit:** no partial workspace state on tested failures; QML-visible success notifications occur only after a successful switch.

#### T4.4 — Extract LocalizationService
- [x] Add deterministic tests for valid catalog loading/replacement, unsupported language, missing/corrupt catalog loading, `autoselect`, unsupported system-locale fallback, persistence failure, and repeated selection.
- [x] Add regression coverage proving failed catalog load, translator installation, or preference persistence leaves the previously installed translator and active language unchanged.
- [x] Define the transaction order: prepare/load candidate → install candidate while the old translator remains installed → persist preference → remove old translator → notify/retranslate. On persistence failure, restore the previous preference and remove the candidate; the old translator remains active.
- [x] Move catalog selection/loading, translator lifetime/install/remove, language resolution, and preference persistence into `LocalizationService`.
- [x] Keep UiCore's existing QML property, invokable, and signal names; UiCore emits `errorOccured` on failure and performs one retranslate/notification after success.
- [x] Resolve `autoselect` to the supported `en`/`ru` catalog code (fallback `en`) so manual and automatic selection use the same code and persisted preference.
- [x] Run all five test targets and the full three-platform Debug CI matrix; Ubuntu 22.04, Windows Server 2022, and macOS 15 Intel passed in [CI run 46451635125](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/46451635125).

**Current implementation:** `LocalizationService` owns the current translator and loads a separate candidate before disturbing it. The translator is installed before preference persistence; if persistence fails, the previous preference is restored and the candidate is removed. Only after persistence succeeds is the old translator removed. The production adapter wraps `QTranslator`; tests inject fake translator instances and locale resolution. UiCore retains the existing QML API and is responsible only for error forwarding, one `QQmlEngine::retranslate()` call, and one `translatorChanged(resolvedLanguageCode)` notification after success.

**TDD coverage added:** production loading of the bundled empty English catalog and installation of the non-empty Russian catalog; fake-backed catalog replacement and repeated selection; unsupported language; missing/corrupt catalog load; failed translator installation; automatic locale resolution and English fallback; settings-sync rollback; UiCore notification/error behavior. CI passed on Ubuntu 22.04 / Qt 6.12.1, Windows Server 2022 / Qt 6.12.1, and macOS 15 Intel / Qt 6.7.3 in [run 46451635125](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/46451635125).

**Deliverable:** independently tested localization service and unchanged QML facade.  
**Exit:** failed changes preserve the prior working language; successful changes notify/retranslate exactly once and all five test targets pass on the three CI platforms.

#### T4.5 — Extract ExternalToolLauncher
- [x] Inventory supported actions and per-platform behavior: opening the manual/document and launching the WAV converter.
- [x] Define an injectable `ExternalToolPlatform` contract covering file existence/copy, desktop/mobile opening, locale/path resolution, and detached process launch; tests inspect executable, arguments, working directory, target path, and results without starting real programs.
- [x] Add fake-backed tests for Android common-document fallback, iOS resource staging/copy failure, Linux viewer path/environment/process failure, converter selection on Windows/macOS/Linux, unsupported mobile converter, and successful/failed process launch. Missing document and missing converter paths are also covered.
- [x] Move platform selection, resource staging, URL/path construction, and process invocation out of UiCore.
- [x] Fix the Linux WAV-converter branch so `IrConverter` is actually started; add a regression test.
- [x] Surface failures through the existing UiCore `errorOccured` signal. Check detached process and file-copy results; mobile copies use `QSaveFile` so a failed copy does not truncate an existing destination.

**Current implementation:** `ExternalToolLauncher` owns action policy and returns structured results. `ExternalToolPlatform` is the narrow injected boundary; `QtExternalToolPlatform` implements platform detection, safe resource staging, desktop opening, Android JNI invocation, and detached process launch. UiCore owns the adapter/service and forwards errors without changing QML method signatures. The Android helper exposes a `void` JNI method; pending JNI exceptions are detected, but ultimate external-viewer presentation cannot be confirmed from the existing Java contract. The exact PR head passed all five test targets on Ubuntu 22.04 / Qt 6.12.1, Windows Server 2022 / Qt 6.12.1, and macOS 15 Intel / Qt 6.7.3 in [CI run 46459698706](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/46459698706).

**Deliverable:** platform adapter/service with deterministic tests and observable outcomes.  
**Exit:** every supported launch/copy path has checked results and tests; no desktop process is launched by CI; all five test targets pass on Ubuntu, Windows, and macOS, with a full application build where the workflow permits.

#### T4.6 — Reduce UiCore to the facade and close the workstream
- [x] Remove obsolete/duplicate Qt includes and verify that no workspace, localization, or external-process policy remains in UiCore; retain QML-facing properties, methods, signals, collaborator wiring, and high-level orchestration.
- [x] Review each remaining UiCore method against the facade rule: it exposes state, delegates a use case, or coordinates collaborators—not filesystem, translator, or platform-process policy.
- [x] Add/complete facade regression tests for signal ordering, unchanged property/method names, playlist selection notifications, model lifetime during PlaylistService reload, and error propagation.
- [x] Run all five test targets on all three CI platforms. The full-app Release job is restricted to PRs targeting `master`, so it is intentionally skipped for this PR targeting `dev`.
- [x] Update `docs/ARCHITECTURE.md`, `docs/AI_CONTEXT.md`, and this HANDOFF with final class responsibilities, dependency direction, test evidence, and deferred platform limitations.

**Deliverable:** thin UiCore facade, extracted services, documented dependency graph, and passing regression suite.  
**Exit:** T4 acceptance criteria are met; no QML API breakage; all extracted side effects have deterministic tests. PR #18 is squash-merged; T4 is DONE.

**Implementation policy:** complete these substeps in order. Each substep may be grouped into a small number of logical commits/PRs; do not create a commit for every checkbox. Apply TDD within each behavior change: failing test → minimal implementation → focused suite → regression suite.

**Boundary with T5:** T4 owns service unit tests, UiCore facade tests, and tests of each service's direct contract with its collaborators. T5 owns only assembled application flows: actual QML engine ↔ UiCore bindings, real WorkspaceCoordinator ↔ SdContentModel ↔ PlaylistService ↔ temporary filesystem, import-to-assignment-to-playback, and PlaylistModel ↔ SoundCore ↔ SoundPlayer. T5 must not re-test translator internals, process argument construction, or isolated workspace policy.
### Acceptance criteria

- [x] Every public UiCore API has a documented purpose and caller.
- [x] UiCore has a clear facade boundary and does not own lower-level workspace, localization, or process-launch implementation unnecessarily.
- [x] Workspace/settings/localization/process responsibilities and their ownership are explicit and failure semantics are tested.
- [x] Important startup, failure, and external-process scenarios have automated tests or a documented reason they remain manual.
- [x] No QML-facing contract changes; the existing QML contract is preserved and C++ facade regressions pass.

---
## T4.7 — Pointer lifetime and ownership audit

**Status:** DONE  
**Merged PR:** [#19](https://github.com/DIME-TILL-DEATH/EgoApp/pull/19), squash commit `1c4cb1441e35a27e6b41f2e259cfa6988d0b4d89`  
**Scope:** main application only; legacy SoX static C handles remain a separate audit.

### Completed

- [x] Add regression coverage for PlaylistService model ownership/reload destruction and DecodeStream's deferred decoder/source destruction.
- [x] Replace UiCore's mandatory borrowed settings/filesystem pointer fields with references; keep production adapters uniquely owned and ensure member initialization order establishes owners before references.
- [x] Store DecodeStream's decoder and decoder-owned source QFile as QPointer observers; retain unique_ptr ownership of the PCM spool.
- [x] Make PlaylistService the sole explicit owner of parentless PlaylistModel instances via `std::vector<std::unique_ptr<PlaylistModel>>`; preserve existing raw-pointer/list API as non-owning views and preserve model replacement behavior.
- [x] Verify SoundCore/AudioMixer QPointer use and all existing unique_ptr ownership sites; scan application headers for retained raw-pointer fields. Legacy SoX static raw C handles remain outside this audit.
- [x] Pass all five pre-merge CI jobs (three-platform Debug tests and Ubuntu/Windows Release builds) in [run 46491934962](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/46491934962).
- [x] Update architecture, project context, agent lifetime rules, platform/test documentation, and this handoff.

### Ownership policy

`std::unique_ptr<T>` owns; `T&` expresses a mandatory borrowed dependency; `QPointer<T>` observes a QObject that can be destroyed independently; raw `T*` is reserved for short-lived borrowed API parameters/results. Do not combine QObject parent ownership with a second owner. The SoX converter's legacy static C handles are excluded pending a separate resource-lifecycle audit.

---

## T4.8 — UiCore dependency adapter organization

**Status:** DONE  
**Merged PR:** [#20](https://github.com/DIME-TILL-DEATH/EgoApp/pull/20), squash commit `11dcb4a4df3d6a8c594081c3c2fbd2fe75ff6300`  
**Scope:** only `UiCoreSettingsStore` and `UiCoreWorkspaceFileSystem`; other adapter seams remain out of scope.

- [x] Move the concrete Qt adapters to `uicoredependencies.cpp`; keep implementation classes private to that translation unit.
- [x] Declare the private composition functions in `uicoredependencies_p.h`; use them only from UiCore's default constructor. Tests inject fakes directly and never call these functions.
- [x] Preserve default workspace behavior, QSettings behavior, constructor ownership order, and the public QML contract.

### T4.9 — Organize unit-test suites before T5

**Status:** DONE  
**Merged PR:** [#20](https://github.com/DIME-TILL-DEATH/EgoApp/pull/20), same squash commit.

- [x] Split UiCore, WorkspaceCoordinator, LocalizationService, and ExternalToolLauncher tests into focused executables.
- [x] Move shared fake settings, workspace filesystem, localization translator, and external-tool platform collaborators into `MainApplication/tests/support/`.
- [x] Reserve `MainApplication/tests/integration/` for T5; no T5 scenarios were added in PR #20.
- [x] Register/build/run all eight Qt Test targets through CMake/CTest and the CI matrix.
- [x] Preserve all existing test cases and behavior.

**CI evidence:** PR run [46604417339](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/46604417339) passed all eight targets on Ubuntu 22.04, macOS 15 Intel, and Windows Server 2022, and built the full application in Release on Ubuntu and Windows. Push run [46604407292](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/46604407292) passed the three-platform Debug matrix.

---

## Completed workstream — T5 integration tests

**Status:** DONE; SQUASH-MERGED
**Branch:** `test/cross-component-integration`  
**Merge:** PR #23 squash-merged into `dev` as `c0dc87d4ee8389d469a10ccf8f60ca04cf1865ee`
**Final PR CI:** [run 46759565393](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/46759565393), all five jobs passed: 11 Debug Qt Test targets across Ubuntu 22.04 / Qt 6.12.1, macOS 15 Intel / Qt 6.7.3, and Windows Server 2022 / Qt 6.12.1; Release builds passed on Ubuntu and Windows.
**Relevant code/tests:** `MainApplication/tests/integration/`, QML module and application registration in CMake. Existing `soundcore_tests` cover component-level contracts; T5 adds assembled production flows rather than duplicating those tests.

### Existing coverage

- [x] C++ SoundCore component tests exercise SoundCore with PlaylistModel and SdContentModel/proxy indexes and a fake audio output.
- [x] Playlist tests cover storage/repository/service/model behavior in the Qt Test target.
- [x] `workspace_application_integration_tests` constructs production UiCore with real QSettings/filesystem adapters and verifies initialization, workspace switching, synchronized collaborators, model lifetime replacement, failed-switch preservation, and recovery when a saved workspace becomes available.
- [x] `uicore_qml_integration_tests` loads the compiled EgoApp QML module and verifies the registered UiCore singleton, initialization, QML property bindings, signals, and model identity.
- [x] `media_playback_integration_tests` generates a PCM WAV, imports it through production SdContentModel, verifies the imported file and proxy-model entry, assigns `/SONGS/imported.wav` to a persisted `.ego` playlist row, and plays through SoundCore/SoundPlayer with FakeAudioOutput. This scenario uses isolated settings/workspace fixtures and no physical audio device.

### Work items

- [x] **QML engine ↔ UiCore:** load the real QML module in a Qt integration test; verify singleton exposure, initialization, property bindings, signal delivery, and model exposure.
- [x] **Workspace ↔ filesystem ↔ SdContentModel ↔ PlaylistService:** exercise real collaborators with temporary filesystem fixtures; cover initialization/switching, collaborator consistency, failed-switch preservation, and recovery of a previously unavailable workspace.
- [x] **WAV import ↔ track assignment ↔ playlist/playback (success path):** verify generated WAV import, model visibility, persisted workspace-rooted assignment, and playlist playback with a fake output. Import failure/cancellation preservation remains covered by focused SdContentModel tests; the integration suite does not duplicate those detailed fault-injection cases.
- [x] **PlaylistModel ↔ SoundCore ↔ SoundPlayer:** verify the assembled `.ego` playback path, transition from SD playback, audio consumption, and clean stop. Detailed natural-completion and terminal-output-error cleanup are already covered by `soundcore_tests`; duplicating those assertions in T5 would not add cross-component value.
- [x] Define a practical test pyramid: fast unit/component tests and focused integration suites run on every CI matrix platform; physical audio/QML interaction/minimum-OS checks remain separate manual validation.
- [x] Keep test fixtures isolated and deterministic; no existing user workspace/settings, desktop applications, physical SD card, or physical audio device is required.

### Progress

- [x] Add `workspace_application_integration_tests` with production UiCore settings/filesystem adapters and real workspace/playlist/media-model collaborators.
- [x] Add `uicore_qml_integration_tests` with a separately generated QML module output directory.
- [x] Add `media_playback_integration_tests` covering WAV import → model → .ego assignment → playlist playback with FakeAudioOutput.
- [x] Register all 11 Qt Test targets in the Debug CI matrix and verify the final three-platform run [46754298752](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/46754298752).
- [x] Review lifecycle-test boundaries against `soundcore_tests`; retain completion and terminal-output-error assertions in the focused suite rather than duplicating them in T5.
- [x] Verify final three-platform CI run [46754298752](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/46754298752) after fixing the `.ego` newline assertion.
- [x] Verify final PR CI run [46759565393](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/46759565393): three-platform Debug tests and Linux/Windows Release builds all passed.
- [x] Review final PR diff and squash-merge PR #23 into `dev` as `c0dc87d4ee8389d469a10ccf8f60ca04cf1865ee`.

### Acceptance criteria

- [x] Each agreed cross-component flow has meaningful automated coverage, or a specific limitation and manual procedure is recorded.
- [x] Current tests run in CI on all three matrix platforms and do not depend on host-specific existing files or physical audio hardware.
- [x] Integration tests validate assembled collaborator interactions without duplicating T3/T4 focused unit contracts.
- [x] Failures identify the layer and scenario clearly.
- [x] Integration targets are included in the documented CI test inventory (11 targets total).

---

## T6 — Establish CI and build validation

**Status:** DONE  
**Relevant workflow:** `.github/workflows/ci.yml` (Debug CI from PR #4 and Release build gate from PR #7, both squash-merged into `dev`).

### Work items

- [x] Define a cross-platform Qt test matrix and pin explicit Qt patch versions.
- [x] Build `playlist_tests`, `audio_tests`, and `soundcore_tests`; run them through CTest.
- [x] Preserve configure/build/test logs as workflow artifacts.
- [x] Run on Push and Pull Request.
- [x] Fix the first CI-discovered Linux runtime dependency, Windows resource-file configuration, and playlist test-fixture issue on the CI branch.
- [x] Verify green CI on Ubuntu 22.04, macOS 15 Intel, and Windows Server 2022.
- [x] Review and squash-merge PR #4 into `dev`.
- [x] Confirm post-merge Push workflow run `45973266798` is green on `dev`.
- [x] Add a build-only Release configuration for the full Windows and Linux application, gated to pull requests targeting `master` and pushes to `master`.
- [x] Add the top-level `EGOGIG_ENABLE_RELEASE_PACKAGING` switch (default `ON`) and gate deployment/packaging post-build hooks in MainApplication, WavConverterShell, and WavConverterLib.
- [x] Keep macOS Release signing and package generation local-only; CI does not receive signing credentials.
- [x] Upload Release configure/build logs as 14-day artifacts. Do not publish installers or bundles in the initial validation stage.
- [x] Keep minimum-OS runtime, physical audio/SD-card, Windows 10 1809, and local macOS signing/package checks separate.

### Acceptance criteria

- [x] CI is active on `dev` for Push and Pull Request.
- [x] All three current test targets build and pass on Ubuntu 22.04, macOS 15 Intel, and Windows Server 2022.
- [x] Debug tests remain on the three-platform matrix; full-app Release builds are configured for Windows/Linux only on PRs targeting `master` and pushes to `master`.
- [x] Both Release matrix legs pass on the PR-to-`master` acceptance run `45987374794`.
- [x] Release CI builds the application without invoking Inno Setup, cqtdeployer/dpkg, macdeployqt, codesign, or productbuild (packaging disabled with `EGOGIG_ENABLE_RELEASE_PACKAGING=OFF`).
- [x] macOS Release signing/package validation remains a documented local owner step.
- [x] Logs are retained as 14-day artifacts and are retrievable after a failure.
- [x] CI claims distinguish hosted-runner build validation from actual runtime validation on minimum OS versions.

### Platform caveat

The requested Windows 10 hosted runner is not available in the selected GitHub-hosted matrix. Windows Server 2022 validates the Windows/MSVC build and tests, but does not prove runtime compatibility with Windows 10 1809. A Windows 10 self-hosted runner or clean VM is still needed for that claim.

### T6 implementation and validation evidence

- Added `release-build` to `.github/workflows/ci.yml`; it is gated to PRs with base `master` and pushes to `master`, with Ubuntu 22.04 and Windows Server 2022 / Qt 6.12.1 matrix legs.
- The job configures the full project with `BUILD_TESTING=OFF`, `CMAKE_BUILD_TYPE=Release`, and `EGOGIG_ENABLE_RELEASE_PACKAGING=OFF`, then builds all default targets. Configure/build logs are uploaded for 14 days.
- Added the packaging switch in the root CMake project and guarded app, converter-shell, and converter-library deployment/signing/installer hooks.
- First PR-to-`master` run `45987008675` exposed a missing `WavConverterShell/resources.rc` source on Windows. Added tracked `WavConverterShell/resources.rc.in` and configure-time generation into the build tree using the existing converter `.ico` asset.
- Acceptance run [45987374794](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/45987374794) completed successfully: Ubuntu 22.04 and Windows Server 2022 Release builds passed; Debug tests passed on Ubuntu, macOS 15 Intel, and Windows Server 2022. On Ubuntu and macOS, Qt Test totals were 17 Playlist + 35 Audio + 14 SoundCore tests (66 per platform), with zero failures/skips. Windows CTest reported `100% tests passed, 0 tests failed out of 3`.
- PR #7 was squash-merged into `dev` as `9e8bd3b00853cf41321a5c2ddc7489d8c426412c`. Validation-only PR #6 was closed without merging into `master`. `master` remains unchanged at `56f1c5cdc315d9848c7f778c3d822d729d230c60`.
- Updated `docs/PLATFORM_SUPPORT.md` and `docs/AI_CONTEXT.md` with the successful validation evidence. T6 acceptance criteria are complete; minimum-OS runtime checks, installer/package validation, and local macOS signing remain separate manual release checks.

---

## Cross-cutting engineering rules

- Documentation is part of every implementation: update all affected docs, agent rules, and this handoff in the same coherent change. Never leave known documentation drift for a later task.
- Documentation-only changes go directly into the current active work branch; do not create a dedicated branch or PR just for docs. Keep documentation updates alongside related code/configuration work in the same logical change and PR. A docs-only PR is created only when the user explicitly asks for one.

- Preserve user data above convenience or speed. Never destroy source data or the previous destination on a failed operation.
- Keep the existing numbered `.ego` file format and workspace-rooted media-path semantics backward compatible.
- Keep Qt Model/View contracts correct; do not retain transient proxy indexes across model changes.
- Make async ownership, cancellation, terminal errors, and cleanup explicit.
- Keep QML focused on presentation and lightweight coordination.
- Do not extract classes solely to reduce file size. Establish responsibility boundaries from an audit and tests.
- New behavior follows TDD: failing test → minimal implementation → focused suite → regression suite.
- Run Debug and Release checks when changes can affect resource lifetime, build configuration, or packaging.
- Update `docs/ARCHITECTURE.md`, `docs/AI_CONTEXT.md`, and `docs/PLATFORM_SUPPORT.md` when their respective facts change.
- Prefer one commit per coherent group of changes, not one commit per mechanical step.

## Deferred product work — firmware-aware naming and capabilities

**Status: DEFERRED.** Do not interrupt the current T3 → T4 → T5 engineering plan for this feature. Revisit it as a separate product task after the current audit/integration work, unless the user reprioritizes it.

- [ ] Investigate and implement user-facing warnings for folder and media-file names containing characters outside the supported character set. Do not treat all path components alike: verify the exact rules for folder names versus WAV/MIDI basenames against the newest relevant EgoGIG release tag and its implementation. In particular, do not infer that Cyrillic folder support implies Cyrillic audio-file-name support.
- [ ] Design firmware-version awareness in EgoApp. Establish how the app learns the device firmware version (automatic detection only if a reliable, documented source/protocol exists; otherwise consider an explicit user-selected version/profile). Define safe behavior when the version is unknown or cannot be verified.
- [ ] Introduce a versioned firmware capability/profile model so application behavior and available operations are determined by the capabilities supported by the selected firmware version, rather than scattered hard-coded version comparisons. Keep the model extensible for future firmware features and compatibility exceptions.
- [ ] Map each relevant capability to evidence in EgoGIG tags/source and document the first supported version, limitations, and any relevant device-side behavior. Compare released tags with main; record exact tag/commit for version-sensitive conclusions.
- [ ] Add tests for version/profile resolution, unknown versions, capability gates, and warning conditions. Follow TDD and keep the existing .ego format and media-path contracts backward compatible.
- [ ] Update user documentation and the relevant project/agent context once the behavior and compatibility matrix are established.

**Open design decisions:** exact warning scope and wording; whether firmware version is entered manually or obtained through a reliable device/SD metadata source; capability granularity and how unknown/newer firmware versions are handled. These decisions are intentionally not made in this planning entry.

## Git history normalization (2026-11-30)

The owner approved normalizing `dev` from `b9a38e9edd616c7ee5c7c9c20e926e84aea8178b`. At the normalization point, the resulting `dev` history contained **10 linear commits**: nine logical implementation commits followed by one documentation-only commit. Every commit in that sequence has exactly one parent. Subsequent squash merges (PRs #12–#16) extend that normalized baseline without rewriting it.

- Commit 9, `73b0d1df089fe81c7ac9f9b090548b45e1c79090`, has the exact tree of the pre-rewrite `dev` head `f383686c506b259f29fa2c241591f4ba5436d90b`.
- Commit 10 at the normalization point, `4bab588149002199e880d16e65be234649535688`, changed only `AGENTS.md`, `HANDOFF.md`, `docs/AI_CONTEXT.md`, and `docs/ARCHITECTURE.md`.
- The original 71-commit history was temporarily protected by `backup/dev-before-linear-history-2026-11-30`; the owner confirmed local synchronization and the backup ref was subsequently deleted.
- `master` remains unchanged at `56f1c5cdc315d9848c7f778c3d822d729d230c60`.

The ten commits in the original normalized sequence, in order, are:

1. `30beea3` — `fix: stabilize playlist editing and media selection`.
2. `28c597e` — `build: reorganize QML sources and harden packaging`.
3. `0641528` — `refactor: introduce playlist storage and repository layers`.
4. `b5e0055` — `fix: harden playlist model, persistence, and playback contracts`.
5. `64e9f62` — `refactor: extract asynchronous audio playback subsystem`.
6. `e04f221` — `test: harden audio playback lifecycle and integration`.
7. `760edbc` — `ci: establish cross-platform validation and engineering docs`.
8. `882d80b` — `fix: harden SdContentModel filesystem and import operations`.
9. `73b0d1d` — `style: unify C++ formatting across audio modules`.
10. `5d8ba2b` — `docs: record linear dev history and PR workflow`.

## Feature candidate — Mac App Store sandbox and workspace access

**Status: CANDIDATE; NOT APPROVED OR SCHEDULED.** The owner reports that a previous App Store submission was rejected because disk/workspace access was constrained by the App Sandbox: the default workspace ended up inside the app sandbox container. Consider this during the next feature-planning phase; do not treat the proposal below as an approved implementation plan. The exact App Review rejection text must be reviewed before confirming the diagnosis.

### Findings from the current source

- `MainApplication/uicoredependencies.cpp`: on macOS, `defaultWorkspacePath()` is built from `QDir::homePath() + "/Documents"` and appends `/AMT/EgoGIG/Default_workspace/`. In a sandboxed build, this resolves under the app's container home rather than a user-authorized external workspace.
- `WorkspaceCoordinator::initialize()` automatically creates that directory on first launch via `createDirectory()`; there is no first-run user choice.
- `WorkspaceCoordinator` persists only the string `workspace_path`. It does not persist a macOS security-scoped bookmark or hold an explicit security-scope lifetime.
- `MainApplication/qml/Main.qml` uses Qt Quick `FolderDialog` to choose a workspace, but only passes `selectedFolder` to UiCore; the selected URL/bookmark grant is not persisted.
- The main App Store entitlement file `deploy_mac/entitlements_egoapp.xml` already contains `com.apple.security.files.user-selected.read-write`; verify the signed app's effective entitlements rather than assuming this alone solves persistent access.
- `WavConverterShell/main.qml` has its own file and destination-folder dialogs, and `WavConverterShell/core.cpp` creates a default output directory under Documents. The converter is currently a child helper with `com.apple.security.inherit`; existing platform documentation already notes that inherited helpers with their own open/save panels are a sandbox risk.

### Proposed implementation plan

1. **Confirm the rejection contract.** Obtain the exact App Review message and identify the rejected operation (default workspace creation, access to a removable volume, unapproved writes, or another disk-access pattern). Record the applicable App Store guideline and reproduce the reported behavior in a sandboxed build before changing policy.
2. **Remove implicit macOS workspace creation for App Store builds.** If no valid saved workspace authorization exists, do not create `~/Documents/AMT/EgoGIG/Default_workspace` in the container. Present a first-run explanation and require the user to select the actual workspace root (normally the SD-card volume/folder) using a native macOS open-panel flow. Keep existing Standalone/non-sandbox behavior only if it remains an intentional product requirement; make the policy explicit per packaging mode.
3. **Persist authorization, not just a path.** Add a small macOS-specific Objective-C++ bridge that creates and resolves security-scoped bookmarks for the selected directory (read/write scope), stores bookmark data in app settings, detects stale/invalid bookmarks, and requests reselection when authorization is lost. A path string alone is not an authorization token. Verify that the Qt dialog path really yields a persistent grant; if not, use `NSOpenPanel` directly.
4. **Manage security-scope lifetime.** Resolve the bookmark at startup, call `startAccessingSecurityScopedResource()` before filesystem/model operations, keep the access scope alive while the workspace is active (including asynchronous import/conversion/playback operations), and call `stopAccessingSecurityScopedResource()` on workspace switch/shutdown. Handle failed start, stale bookmark, revoked volume, and unplugged SD card without losing the previous workspace preference or partially switching collaborators.
5. **Keep the coordinator testable.** Introduce a narrow workspace-access/bookmark abstraction behind the existing explicit constructor seams. Add TDD coverage for first-run selection required, bookmark persistence/resolution, stale/revoked access, failed scope activation, switching/rollback, and scope lifetime. Preserve existing .ego paths and workspace-rooted media semantics.
6. **Resolve converter process access.** Preferred direction: move file/destination selection and conversion into the main sandboxed EgoGIG process (or pass explicitly authorized resources from the parent through a carefully tested IPC/descriptor design). Do not rely on an inherited helper opening its own panels. A separate sandboxed converter `.app` launched via Launch Services is an alternative if keeping a separate process is necessary, but it needs its own user-selected access/bookmark lifecycle. Remove the converter's implicit Documents output-folder creation and require an explicitly authorized destination.
7. **Verify the complete signed App Store product.** Inspect effective entitlements for the main app and helper; test first launch with no bookmark, selecting an external SD volume, restart/reopen, stale bookmark, eject/reinsert, workspace switch, playlist/media reads and writes, WAV import, and converter source/destination access. Validate with the exact App Store distribution build and a clean macOS user account. Keep Standalone behavior tested separately.
8. **Update documentation and acceptance evidence.** Update architecture/platform docs, user-facing first-run behavior, and this handoff. Record App Review outcome and the tested macOS/App Store build. Do not claim App Store compatibility based on CI compilation alone.

**Key design recommendation:** use a security-scoped bookmark for the workspace root and require explicit first-run selection in App Store mode. Avoid trying to make the app's container Documents directory behave like the SD-card workspace. The converter's inherited-helper UI is a separate but related access path that must be resolved in the same workstream.

---

## Open decisions

- **macOS bundle identity:** App Store Connect confirms `com.amtelectronics.EgoGIG` as the canonical application Bundle ID. `Info.plist`, `MACOSX_BUNDLE_GUI_IDENTIFIER`, the Standalone `pkgbuild --identifier`, and the nested converter signing identifiers now use this exact case-sensitive prefix. The helper retains its own `.wavconverter` suffix; this is intentional. Both App Store and Standalone packages are copies of the same app bundle and therefore share the same application Bundle ID.

## Next action
1. Validate the SoX source-list patch on the native ARM64 runner, rebuild EgoApp Debug, run all Qt tests, and build Release. Confirm the full ARM64 job passes before claiming compile feasibility.
2. After CI passes, add and verify the architecture-matched ARM64 VC++ redistributable and installer path, then validate installation and core workflows on a physical Windows ARM64 device. Keep compile/package and native runtime acceptance gates separate.
3. Complete owner-side manual checks: offline Windows x64 installation/runtime skip-upgrade behavior, Linux archive/DEB installation and launch, and the W3 media-deletion/W4 empty-workspace UI rechecks. Windows clean-checkout packaging is already verified in CI; retain owner installation validation as pending.

PR #23 is merged into `dev` as `c0dc87d4ee8389d469a10ccf8f60ca04cf1865ee`; final five-job PR CI run [46759565393](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/46759565393) passed. Owner-local ordinary Debug build with `BUILD_TESTING=OFF` remains a useful additional check.

## Deferred final-release check — macOS application icon

**Status: DEFERRED until the final release-validation pass.** The explicit CMake POST_BUILD copy of EgoGig-App.icns has worked in one owner-side Release build and the installed application displayed its icon. The original omission has not been conclusively explained; do not spend additional time investigating it now.

- [ ] During the final macOS release validation, confirm that the installed EgoGIG.app displays the expected icon.
- [ ] If the icon is missing again, investigate the original resource-copy failure, including the Qt 6.7.3 / CMake / Unix Makefiles interaction. Record the local CMake version and generator, reproduce the behavior, and determine whether the cause is toolchain-specific or project-specific.
- [ ] If the icon is present, close this deferred check without further investigation.

Until a recurrence, keep the current explicit-copy workaround unchanged. One successful installation is encouraging but does not yet establish repeatability.
