# Platform Support

*Target versions were specified by the project owner. Support is not confirmed until builds and runtime checks pass on the minimum OS.*

| Platform | CI Qt | Minimum target OS | CI runner | Validation status |
|---|---:|---|---|---|
| macOS | 6.7.3 | macOS 11 | macOS 15 Intel | Build/tests in CI; minimum-OS runtime validation required |
| Windows x64 | 6.12.1 | Windows 10 1809 | Windows Server 2022 | Build/tests in CI; Windows 10 1809 runtime validation required |
| Windows ARM64 | 6.12.x (planned) | Windows 11 ARM64 (planned) | Blocked by x64-only SoX COFF libraries; native runner/device not configured | Planned; no build or runtime validation yet |
| Linux | 6.12.1 | Ubuntu 22.04 | Ubuntu 22.04 | Build/tests in CI; runtime validation required |

## General validation
Check Qt/OS APIs, compiler and C++ runtime, system libraries/ABI, Qt plugins, audio backend/codecs, signing and packaging, removable-media behavior, and launch on the minimum OS. A build on a current system does not establish compatibility with an older one.

## CMake build configuration

The root `CMakeLists.txt` is the only CMake project boundary. Its project-level minimum is CMake 3.21.1, but the effective minimum is also constrained by the selected Qt release: Qt 6.11 requires CMake 3.22 or newer, and Qt 6.12 requires CMake 3.25 or newer. The macOS Qt 6.7.3 configuration retains the 3.21.1 project minimum. CI must use a CMake version supported by its Qt package; the Linux Debug job uses Qt 6.12.1/CMake 3.25.2, while the Release packaging job uses Qt 6.11.2/CMake 3.22.6 to exercise the Linux platform guards below CMake 3.25. The project enables C++17 and AUTOMOC once, declares the project options, and adds the platform targets. Subdirectories do not declare nested projects or minimum CMake versions. Executable target names are set explicitly per platform to preserve the existing output and bundle names.

| Setting | Default / value | Effect |
|---|---|---|
| `EGOGIG_MIN_MACOS` | `11.0` | Single source for the macOS deployment target |
| `EGOGIG_VERIFY_MIN_MACOS` | `ON` | Verify all bundled Mach-O minimum OS versions |
| `EGOGIG_SKIP_QT_OS_CHECK` | `OFF` | Unsafe override of the Qt/macOS minimum-version guard |
| `EGOGIG_ENABLE_RELEASE_PACKAGING` | `ON` | Enable deployment, signing, and installer post-build hooks |
| `EGOGIG_BUILD_CONVERTER` | `ON` | Build the standalone WavConverter and its desktop library |

Set `EGOGIG_ENABLE_RELEASE_PACKAGING=OFF` for compile/test-only builds. On desktop platforms, disabling `EGOGIG_BUILD_CONVERTER` also omits `WavConverterLib`; Android/iOS retain the library target for platform integration. A desktop Release packaging configuration requires the converter target and fails at configure time if it is disabled.

MainApplication directly links Qt Core, Gui, Qml, Quick, QuickControls2, Svg, and Multimedia. SVG is retained because the QML UI loads SVG resources; deployment must include the Qt SVG image-format plugin. WavConverterShell directly links Core, Gui, Qml, Quick, QuickControls2, and Concurrent. WavConverterLib publicly links Core because its public interface uses Qt Core types.

Windows installer staging copies the tracked `deploy_windows/resources` assets and bundles the Microsoft Visual C++ redistributable. The owner decision is to track the pinned, Microsoft-signed package at `deploy_windows/release/VC_redist.<arch>.exe` (currently x64; ARM64 when that build is introduced). The x64 binary is now present at `deploy_windows/release/VC_redist.x64.exe`; Windows CI verified its Authenticode signature (Valid, Microsoft Corporation), file version `14.44.35211.0`, and SHA-256 `CC0FF0EB1DC3F5188AE6300FAEF32BF5BEEBA4BDD6E8E445A9184072096B713B`. The metadata and version-pinned Microsoft source are recorded in `deploy_windows/release/VC_redist.x64.manifest.md`. `EGOGIG_VC_REDIST_PATH` remains an optional override. Inno Setup detects the installed target-architecture v14 runtime version in the correct registry view and skips installation when equal/newer; otherwise it runs the redistributable with documented silent/no-restart switches and aborts setup on an unexpected failure. The installer filename includes the detected target architecture. The ARM64 build must use an architecture-compatible runtime package and will be validated separately. The installer-script and architecture-selection changes are implemented on the current feature branch. Windows CI verified the tracked x64 binary and successfully compiled the x64 installer; manual install/runtime validation remains outstanding. The main Windows/Linux package targets explicitly depend on the WavConverter target so the converter executable and library are staged before the installer/archive is assembled. Linux deployment runs CQtDeployer against both executables into the same app directory; the helper pass disables its extra launcher script and ensures dependencies used only by WavConverter (including Qt Concurrent and its QML imports) are included.

The QML tooling output and `QML_IMPORT_PATH` both point into the build tree (`qml/`). Windows `version.rc`, installer scripts, Linux application/deb staging, and macOS App Store/Standalone package staging are generated under the binary tree. After signing, CMake also copies the final macOS installer packages into the source-tree release handoff directories: `deploy_mac/AppStore/EgoGig.pkg` and `deploy_mac/Standalone/EgoGig.pkg`. Tracked templates and deployment inputs remain in the source tree.

Release post-build hooks are configured for both single- and multi-configuration generators. Each deployment/signing/installer command is guarded by `$<CONFIG:Release>`, so Debug and RelWithDebInfo configurations do not execute release packaging. When a Release configuration is generated and packaging is enabled, CMake discovers the platform deployment tools with `find_program(... REQUIRED)`; the Linux qmake path is resolved from the active Qt installation rather than a developer-specific home directory.

## macOS

The application icon is bundled as `Contents/Resources/EgoGig-App.icns`. The tracked source resource remains part of the macOS target for build dependency tracking, and a CMake `POST_BUILD` command explicitly copies it into `$<TARGET_BUNDLE_DIR:egogig>/Contents/Resources`; this avoids relying solely on `MACOSX_PACKAGE_LOCATION`, which did not populate the owner-side Release bundle. The filename matches both `MACOSX_BUNDLE_ICON_FILE` and `CFBundleIconFile` in `MainApplication/MacOS/Info.plist`. There is intentionally no separate post-deployment bundle-check script: the explicit CMake copy runs before Release deployment, signing, and packaging.

The canonical application Bundle ID is `com.amtelectronics.EgoGIG`, confirmed against App Store Connect. Keep this exact case in `MainApplication/MacOS/Info.plist`, `MACOSX_BUNDLE_GUI_IDENTIFIER`, and the Standalone `pkgbuild --identifier`; App Store and Standalone packages are copies of the same app bundle and must retain the same application identity. The bundled converter is a separate helper executable with its own code-signing identifier `com.amtelectronics.EgoGIG.wavconverter` (the application identifier plus `.wavconverter`). Do not lowercase or otherwise normalize these identifiers. CI builds do not run macOS packaging/signing, so verify the generated bundle metadata and App Store update continuity in the owner-side macOS release environment.

The signed App Store installer is generated in the build tree and then copied to `deploy_mac/AppStore/EgoGig.pkg`. This directory is the persistent handoff location for App Store release artifacts; the Standalone package is staged analogously in `deploy_mac/Standalone/EgoGig.pkg`. The App Store application bundle is signed with the Apple Distribution certificate, while its installer package is signed with the `3rd Party Mac Developer Installer` certificate. Neither is part of the manual Developer ID notarization flow.

### Standalone notarization (manual)

Release packaging signs the Standalone application with the Developer ID Application certificate, signs the installer with the Developer ID Installer certificate, and copies the resulting signed package to `deploy_mac/Standalone/EgoGig.pkg`. Notarization is intentionally **not automated** and is not part of the CMake build. The owner performs it manually using [`deploy_mac/Standalone/manual_notarization.md`](../deploy_mac/Standalone/manual_notarization.md): verify the local `AMT-Notarization` Keychain profile with `xcrun notarytool history --keychain-profile "AMT-Notarization"` (if absent, create an app-specific password in Apple Account and store credentials with `notarytool`), copy the signed package to `EgoGig-notarized.pkg`, submit that copy to Apple, and staple/validate the accepted ticket. The original signed package remains unchanged; only the notarized copy is intended for distribution. The guide contains the public project identifiers and certificate names, but no credentials.

The legacy `deploy_mac/Standalone/notarization.txt` is deliberately no longer tracked. It is ignored so the owner can keep a private, local quick-command checklist there. Before pulling this change in an existing checkout, preserve any locally edited copy outside the repository (for example, `cp deploy_mac/Standalone/notarization.txt ~/notarization.txt`); after pulling, copy it back to `deploy_mac/Standalone/notarization.txt`. The ignore rule keeps that restored file local. Do not add it back to Git.

Qt 6.7.3 in CI; minimum macOS 11. Validate deployment target, binary architectures, Qt plugins, signing, and launch on a clean macOS 11 installation. Do not silently raise the deployment target.

Where the minimum OS is defined (keep these in sync):
- `CMakeLists.txt` (top level): `EGOGIG_MIN_MACOS` -> `CMAKE_OSX_DEPLOYMENT_TARGET`, set before `project()`. This sets the Mach-O `minos` of all binaries built from this tree. Universal build (`x86_64;arm64`) by default.
- `MainApplication/MacOS/Info.plist`: `LSMinimumSystemVersion` (Finder/LaunchServices refuse to open the app below it). The nested converter's `WavConverterShell/MacOS/Info.plist` is currently unused but kept consistent.
- `deploy_mac/verify_min_macos.sh`: runs after `macdeployqt` in Release builds and fails the build if the `.app`, a nested app, or any bundled Qt framework/plugin/dylib requires a newer macOS. Disable with `-DEGOGIG_VERIFY_MIN_MACOS=OFF`.

WavConverter on macOS is a second executable, `EgoGIG.app/Contents/MacOS/wavconverter`, not a nested `.app`:
- `WavConverterShell` builds a plain executable; `MainApplication` copies it into the bundle and runs `macdeployqt -executable=...` with both QML directories, so the converter uses the single shared `Contents/Frameworks`, `PlugIns`, `Resources/qml`. `ExternalToolLauncher` selects and starts it through the injected Qt platform adapter; detached launch failures are reported through UiCore.
- Consequence: the converter has no `.app` identity of its own (Dock icon/name of EgoGIG, no `EgoGig-Converter.icns`; `WavConverterShell/MacOS/Info.plist` is unused).
- Signing (`MainApplication/CMakeLists.txt`): `codesign --deep` for everything, then the helper separately, then the app again to re-seal. App Store: helper gets `deploy_mac/entitlements_converter.xml` (`app-sandbox` + `inherit`, nothing else is allowed with `inherit`). Standalone: hardened runtime + timestamp on the helper too. `deploy_mac/check_signing.sh` verifies this after signing.
- App Store caveat: a child with `inherit` runs in the parent's sandbox and does not get access to files the user picks in its OWN open/save panels (Apple DTS: inheritance is meant for helper tools without UI). Test the sandboxed build: open files and choose the output folder in the converter. If that fails, the converter must become part of the EgoGIG process (or a separate sandboxed `.app` started through Launch Services).
- **Known workspace-access gap / planned work:** the current macOS default workspace is constructed below `QDir::homePath()/Documents` and auto-created on first launch; in an App Sandbox build this is the app container, not an externally selected SD-card workspace. The saved preference is a path string, not a persistent security-scoped bookmark. The planned fix is to require first-run user selection in App Store mode, persist/resolve a read-write security-scoped bookmark, and hold/release the security scope around workspace use. The converter's own file/destination dialogs and implicit Documents output folder must also be redesigned; see the App Store sandbox workstream in `HANDOFF.md`. This is planned, not implemented or validated.
- `deploy_mac/Standalone/pkg.plist` only lists the top-level `EgoGIG.app` (it used to list ~130 bundles that no longer exist after pruning/de-duplication).

Qt 6.7 supports macOS 11-14; Qt 6.8+ supports macOS 12+ only, so macOS 11 builds must use Qt 6.7.x (configure fails otherwise).


## Windows

The current supported Windows x64 target remains Windows 10 version 1809 or later and Windows 11, using Qt 6.11/6.12 with MSVC 2022. Qt's official Qt 6.12 platform table also lists Windows on ARM (ARM64), and Qt 6.12 is the final Qt release supporting Windows 10. Native ARM64 support is approved for planning but is not yet implemented or validated. A successful build on Windows Server 2022 does not establish runtime compatibility with the minimum Windows 10 target.

### VC++ runtime and installer

MSVC-built applications require a compatible Visual C++ runtime on the target machine. The package architecture must match the application architecture, and the installed v14 runtime must be at least as recent as the MSVC Build Tools used to build the application. The Windows installer must bundle the official Microsoft redistributable so the end-user installation does not need internet access.

CMake requires `deploy_windows/release/VC_redist.<arch>.exe` (or the optional `EGOGIG_VC_REDIST_PATH` override) at configure time. The owner has added the x64 package; its Microsoft Authenticode signature, file version `14.44.35211.0`, and SHA-256 are verified and recorded in `deploy_windows/release/VC_redist.x64.manifest.md`. CMake derives the target architecture and redistributable filename; the Inno Setup template embeds the matching package, reads the architecture-specific runtime registry values in the correct registry view, skips an equal/newer runtime, and invokes `/install /quiet /norestart` when needed. It handles success, reboot-required (3010), already-installed (1638), and unexpected failure results. Installer output names include the target architecture. Actual Inno Setup compilation and Windows installer execution are being validated in CI/manual checks.

### Windows target scope and ARM64 plan

Windows 7, Windows 8/8.1, and Windows 10 versions earlier than 1809 are explicitly out of scope. Do not maintain a Qt 5 legacy compatibility track.

Native Windows ARM64 builds are approved for planning. Qt 6.12 lists Windows on ARM ARM64, and CMake/Inno Setup now derive the `arm64` target and installer name. A concrete dependency blocker remains: `WavConverterLib/CMakeLists.txt` unconditionally links `sox_lib/lib.msvc2019/libsox.lib`, `liblpc10.lib`, and `libgsm.lib`; COFF inspection found every object in those archives is x64 (`0x8664`: 144, 34, and 14 objects respectively). No ARM64 (`0xAA64`) variants are tracked. Build ARM64 SoX libraries with MSVC 2022, place them in an architecture-specific directory, and select them in CMake. An official `VC_redist.arm64.exe`, ARM64 Qt modules/plugins, and a native ARM64 runner/device are also still required. A compile/packaging job is not runtime support: validate installation and application behavior on native Windows ARM64 hardware before declaring the target supported.

### Reported packaging validation failure

The owner originally reported that a clean Windows checkout failed Release packaging configuration because the x64 redistributable was missing. The tracked binary has now been added and verified; the clean-checkout installer build and offline installation still need validation. Track remaining checks in `HANDOFF.md`.


## Deployment tool discovery

Release packaging is controlled by `EGOGIG_ENABLE_RELEASE_PACKAGING` (default `ON`). When a Release configuration is generated and packaging is enabled, CMake locates platform deployment tools instead of assuming they are on a particular developer machine: `macdeployqt`, `windeployqt`, Inno Setup `ISCC`, and on Linux `cqtdeployer`, Qt `qmake`, `tar`, and `dpkg-deb`. Missing required tools fail configuration with CMake’s `find_program(... REQUIRED)` diagnostic. Qt deployment tools are searched using the active Qt package prefix as a hint; `cqtdeployer` and Inno Setup must be available on `PATH` or through the normal CMake program search path. The Linux qmake path is no longer tied to a specific home directory or Qt patch version.

## Linux

The owner reported that Release packaging produced neither the expected `EgoGIG.tar.gz` nor `EgoGIG.deb`. Root cause identified: the `LINUX` convenience variable was introduced in CMake 3.25, while the root project minimum is 3.21.1 (the effective minimum also depends on Qt: 6.11 needs 3.22+, 6.12 needs 3.25+). The three affected CMake files now select Linux using `CMAKE_SYSTEM_NAME STREQUAL "Linux"`. When Release packaging is enabled, CMake requires `cqtdeployer`, Qt `qmake`, `tar`, and `dpkg-deb` at configure time. CI now runs the Linux Release packaging path and checks both generated outputs and their contents.

The desktop manual viewer is launched as `evince`; the launcher removes the application `LD_LIBRARY_PATH` override for this process so the system viewer uses its own libraries. The legacy `IrConverter` executable is launched from the application directory. CI verifies launch requests through a fake platform adapter, not by opening a real PDF or converter window.

Qt 6.12.1 in CI; Ubuntu 22.04 is the minimum and only currently claimed Linux distribution baseline. Ubuntu 24.04, Debian, and other distributions are not claimed as supported until they are added to the validation matrix and checked at runtime. Validate glibc, libstdc++, Qt, and audio dependencies. Do not claim support for all distributions without an ABI contract.

## CI and release

The workflow `.github/workflows/ci.yml` runs on every push and pull request. It configures Debug test builds and runs all eleven Qt Test targets: `playlist_tests`, `audio_tests`, `soundcore_tests`, `sdcontentmodel_tests`, `externaltoollauncher_tests`, `localizationservice_tests`, `workspacecoordinator_tests`, `uicore_tests`, `workspace_application_integration_tests`, `uicore_qml_integration_tests`, and `media_playback_integration_tests`, with pinned Qt versions. The pointer-lifetime regression coverage checks that PlaylistService models are parentless and destroyed on reload, and that DecodeStream's decoder and source QFile are safely observed through deferred QObject destruction. The broader matrix also compiles UiCore's mandatory borrowed dependencies as references and PlaylistService's unique ownership container on all three platforms. The SdContentModel suite covers folder/import destination semantics, path traversal, exact SONGS-root filtering, foreign and stale model-index rejection, stale selection and missing-workspace rejection, unset-workspace folder creation, deletion notifications, MIDI name collisions and injected partial-write/commit failures, WAV failure preservation and injected partial-write/commit failures, and workspace SONGS symlink containment; symlink-specific cases run on Linux/macOS and skip on Windows where symlink creation is not guaranteed. The expanded writer/index cases, including injected MIDI source-read failure after a successful 64 KiB read, passed the three-platform Debug matrix in [CI run 46415314595](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/46415314595). Ubuntu and macOS each report 30 SdContentModel cases passed; Windows CTest passed all four targets (symlink-specific cases may be skipped when directory-symlink creation is unavailable). CI verifies injected output-write/commit failures as low-space-like failures, not physical ENOSPC or media removal. Physical SD removal and EgoGIG device/firmware behavior are validated in the companion DIME-TILL-DEATH/EgoGIG repository; they are not part of EgoApp's manual release checklist. The matrix platforms are:
- Ubuntu 22.04 / Qt 6.12.1.
- macOS 15 Intel / Qt 6.7.3.
- Windows Server 2022 / Qt 6.12.1.

Earlier runs [46170481950](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/46170481950) and [46238355371](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/46238355371) validated the initial regressions. The final T3 matrix [46415314595](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/46415314595) passed all four Qt Test targets on Ubuntu 22.04 / Qt 6.12.1, macOS 15 Intel / Qt 6.7.3, and Windows Server 2022 / Qt 6.12.1, including the MIDI source-read failure case. Ubuntu and macOS report 30 SdContentModel cases passed; Windows CTest passed all four targets.

Configure, build, and CTest logs are uploaded as platform-specific artifacts for 14 days, including failed jobs. The root CMake option `BUILD_TESTING` defaults to `OFF`, keeping all Qt Test targets out of ordinary application builds. The Debug workflow explicitly configures with `BUILD_TESTING=ON` and disables the standalone converter target and explicitly sets `EGOGIG_ENABLE_RELEASE_PACKAGING=OFF`; this prevents multi-configuration Windows generators from discovering packaging tools or attaching Release packaging commands to the test build. A separate Release job builds the full application and converter on Ubuntu and Windows for pull requests targeting `dev` or `master` and pushes to `master`; it disables packaging/signing hooks and uploads build logs. PR #20's CI run [46604417339](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/46604417339) passed all eight Debug test targets on all three platforms and full-application Release builds on Ubuntu and Windows. The Windows icon resource is generated from a tracked template during configuration, keeping clean checkouts reproducible. CI run [46741817007](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/46741817007) passed all eleven Debug Qt Test targets on Ubuntu 22.04 / Qt 6.12.1, macOS 15 Intel / Qt 6.7.3, and Windows Server 2022 / Qt 6.12.1. The integration targets cover assembled workspace setup/recovery, QML-engine-to-UiCore bindings, and WAV import through playlist assignment to fake-output playback. CI compilation does not replace runtime validation on Windows 10 1809.

These CI jobs are regression checks, not release certification. Before release, still validate full application builds and packaging, minimum-OS launch, audio output and codecs, QML interaction, removable-media behavior, signing, and installers.

## Checklist
- [ ] Minimum Qt/OS versions checked.
- [ ] New APIs have a fallback.
- [ ] CI and build instructions updated.
- [ ] Runtime dependencies and packaging checked.
- [ ] Minimum-OS launch tested.
- [ ] Matrix and release notes updated.

## Release validation status

The GitHub Actions workflow runs Debug test targets on Ubuntu 22.04, macOS 15 Intel, and Windows Server 2022 on pushes and pull requests. A separate full-application Release build runs on Ubuntu 22.04 and Windows Server 2022 for pull requests targeting `dev` or `master`, and pushes to `master`. This keeps Release compilation in the validation path for ordinary development PRs; packaging and signing remain disabled in CI. Release packaging hooks are enabled by `EGOGIG_ENABLE_RELEASE_PACKAGING`. They are attached for single-configuration Release builds and for multi-configuration generators, but each post-build command is guarded by `$<CONFIG:Release>` so Debug/RelWithDebInfo builds do not run deployment, signing, or installer tools. Package outputs are staged under the binary tree. macOS Release builds invoke the project's signing and package-generation commands; those operations require the owner's private signing environment and remain local-only. Do not add signing identities, certificates, provisioning profiles, or notarization credentials to public CI.

The workflow has a `release-build` job for the full application on Ubuntu 22.04 and Windows Server 2022 with Qt 6.12.1. It runs for pull requests whose base is `dev` or `master` and pushes to `master`; the three-platform Debug test job remains unchanged and continues to run on ordinary pushes and pull requests.

The Release CI job configures with `BUILD_TESTING=OFF` and `EGOGIG_ENABLE_RELEASE_PACKAGING=ON` on Ubuntu 22.04 and Windows Server 2022. Linux CI builds the TAR and DEB packages and verifies their relative archive root, both executable payloads, and DEB metadata (`Package: egogig`, `Architecture: amd64`). Windows CI verifies the tracked Microsoft VC++ redistributable's signature/version/hash and compiles the x64 Inno Setup installer. Both jobs upload build/package artifacts and logs for 14 days. macOS Release packaging, signing, and notarization remain owner-local because they require private signing identities; the Debug test matrix disables Release packaging. The top-level CMake option `EGOGIG_ENABLE_RELEASE_PACKAGING` defaults to `ON`; setting it to `OFF` disables platform deployment, signing, and installer post-build hooks across `MainApplication`, `WavConverterShell`, and `WavConverterLib`.

macOS Release signing and package generation remain local-only and require the owner's private signing environment. No signing identities, certificates, provisioning profiles, or notarization credentials are used by public CI. The PR-to-`master` acceptance run [45987374794](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/45987374794) passed both Release matrix legs (Ubuntu 22.04 and Windows Server 2022, Qt 6.12.1) and the three-platform Debug test matrix. The Release workflow is validated for clean-checkout builds with packaging disabled; it does not validate installers, signing, or runtime compatibility on minimum OS versions. Hosted Windows Server 2022 build success does not establish runtime compatibility with Windows 10 1809. Ubuntu 22.04 build success likewise does not replace launch/audio/removable-media runtime checks.

## Windows target scope

Windows 7, Windows 8/8.1, and Windows 10 versions earlier than 1809 are explicitly out of scope. The current x64 minimum remains Windows 10 1809. Native Windows ARM64 builds are planned but are not yet a supported or validated target; the current SoX MSVC libraries are x64-only. Compile/packaging CI and runtime testing on native ARM64 hardware must be reported separately.
