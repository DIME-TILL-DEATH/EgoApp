# Platform support

CI compilation is not proof of runtime support. Supported OS baselines remain owner-defined.

## Application languages

The main application offers English, Russian, Italian, and German language options. The language can be selected in Interface → Language; System default follows the operating-system locale for these languages and falls back to English otherwise. The selected preference is persisted across launches. The application tour and in-app changelog are localized in all four languages. Both can be opened manually from the Help menu; the changelog is available even after the current version has been acknowledged.

## Build tools

- The project-wide minimum is CMake 3.25. This applies to every supported Qt configuration, including Qt 6.7. A newer CMake is backward-compatible with the project's declared CMake 3.25 baseline.
- CI pins CMake 3.25.2 for Linux Qt 6.11 and Qt 6.12 jobs; other runners must provide CMake 3.25 or newer.

## Target matrix

| Target | Qt used in CI | Minimum / baseline OS | Status |
|---|---:|---|---|
| macOS | 6.7.3 | macOS 11 | Build/tests in CI; Standalone and App Store packaging paths |
| Windows x64 | 6.12.1 | Windows 10 1809 | Build/tests and installer compilation in CI; generated Release staging is written to repository-level `deploy_windows/` |
| Windows ARM64 | 6.12.1 | Windows 11 ARM64 | Experimental; not a supported user platform; validation is manual via workflow dispatch |
| Linux | 6.12.1 | Ubuntu 22.04 | Build/tests and TAR/DEB packaging checks in CI; Release artifacts are staged in repository-level `deploy_linux/` |

## Windows

- Windows 7, Windows 8/8.1, and Windows 10 versions earlier than 1809 are out of scope.
- Windows x64 minimum remains Windows 10 1809.
- ARM64 targets Windows 11 ARM64 and remains experimental, not a supported user platform. Native compilation, automated tests, and installer compilation are available through manual workflow dispatch; ARM64 is excluded from routine push and pull-request CI.
- ARM64 CI uses the native `windows-11-arm` runner, Qt `win64_msvc2022_arm64`, and the MSVC v143 toolset.
- The x64 and ARM64 VC++ redistributables are tracked under `deploy_windows/release/`; their signatures, versions, and hashes are verified in CI. The matching redistributable is staged into each installer payload.

## macOS

- Qt 6.7.3 is used in CI; macOS 11 is the minimum target.
- For local builds with Qt 6.7.x or earlier, use Xcode 16.x and the macOS 15 SDK (or an appropriate older toolchain). CMake warns when the detected Xcode is 17 or newer or the selected SDK is 26 or newer. The warning is advisory; it does not switch the active developer directory, override the SDK, or change the deployment target. Select the installed Xcode 16 with `sudo xcode-select --switch /Applications/Xcode_16.app/Contents/Developer` (adjust the application path), check `xcodebuild -version` and `xcrun --sdk macosx --show-sdk-version`, then reconfigure in a fresh build directory. A `DEVELOPER_DIR` or explicit SDK override in the IDE/toolchain can take precedence.
- For macOS builds with Qt 6.7, the root CMake configuration provides `WrapOpenGL::WrapOpenGL` with `OpenGL::GL` only, avoiding the obsolete AGL link dependency in Qt's bundled `FindWrapOpenGL.cmake` (AGL is absent from macOS SDK 26). No installed Qt files need to be patched. Use a fresh build directory after switching SDKs.
- Keep `CMAKE_OSX_DEPLOYMENT_TARGET`, `LSMinimumSystemVersion`, and binary verification aligned.
- Before signing or packaging, run `python scripts/check_macos_universal_app.py path/to/EgoGIG.app`. It recursively checks Mach-O images and embedded `.a` archives under `Contents` with `lipo -archs`, and fails unless each contains both `arm64` and `x86_64`. It requires macOS command-line tools `file` and `lipo`; it checks CPU slices only, not signing, deployment-target compatibility, or runtime behavior.
- App Store and Standalone packaging have different signing identities and entitlements. Do not place certificates, provisioning profiles, or notarization credentials in CI.
- The App Store bundle is explicitly marked with `EgoGIGDistribution=AppStore` before signing; the Standalone bundle retains `Standalone`. The App Store entitlement set includes `com.apple.security.files.bookmarks.app-scope`.
- App Store workspace selection uses a native `NSOpenPanel`, app-scoped security bookmarks, stale-bookmark refresh, and a scope retained for the active workspace.
- Standalone uses ordinary filesystem access and does not require security-scoped bookmarks.
- Standalone notarization is a manual owner workflow documented in `deploy_mac/Standalone/manual_notarization.md`.

## Application menu integration

- The main QML menu uses `Qt.labs.platform.MenuBar`, available with the project's Qt 6.7.3 macOS baseline. The application uses `QApplication` to support the Qt Widgets fallback provided by Qt Labs Platform; the rest of the interface remains Qt Quick/QML.
- macOS uses the native system menu bar. Windows keeps the menu in the application window. Linux can use a global menu only on desktop environments that expose the supported global D-Bus menu integration; otherwise the menu remains in the application window.
- Qt Labs Platform is an experimental Qt API. CI verifies compilation and QML integration, but does not establish manual runtime behavior on every desktop environment.

## Linux

- Ubuntu 22.04 is the minimum distribution baseline.
- Qt 6.12 requires CMake 3.25+; Qt 6.11 requires CMake 3.22+.
- Release packaging requires `cqtdeployer`, Qt `qmake`, `tar`, and `dpkg-deb`; missing tools fail configuration.
- Linux Release artifacts (`EgoGIG.tar.gz` and `EgoGIG.deb`) are staged in the repository-level `deploy_linux/` directory, independent of the CMake build directory.
- CI verifies TAR archive layout and DEB metadata (`Package: egogig`, `Architecture: amd64`) at that location.

## Legacy WAV converter dependencies

- The converter uses the Fusion Qt Widgets and Qt Quick Controls styles, which consume the active system palette for consistent light and dark appearance.

- Building the legacy converter requires the platform-specific SoX binary; `WavConverterLib/CMakeLists.txt` checks for the expected file and fails at configure time with an actionable diagnostic when it is absent.
- The repository contains SoX binaries for Linux, macOS, Android ABIs, and Windows x64. Windows ARM64 libraries are generated by `scripts/build_sox_arm64.ps1`; that script pins SoX 14.4.2 and verifies the resulting ARM64 COFF objects. The generated ARM64 directory is not itself a tracked source artifact.
- The tracked Linux `libsox.so` is ELF x86_64 only; converter CMake rejects other Linux architectures at configure time instead of allowing an architecture-mismatched link. The tracked macOS `libsox.a` is checked with `lipo -verify_arch` against the configured `CMAKE_OSX_ARCHITECTURES`; current CI verifies and tests the Intel x86_64 slice. An Apple Silicon runtime build is not in the CI matrix.
- iOS has no tracked SoX library and the legacy converter target is rejected at configure time.

## CI

The source of truth is `.github/workflows/ci.yml`.

- The test matrix runs `egogig_mainapp_lupdate` before compiling test targets so the main-application `.ts` catalogs are refreshed from C++ and QML sources.
- The Debug test matrix runs 25 Qt Test targets on Ubuntu 22.04, macOS 15 Intel, and Windows Server 2022. Linux C/C++ compilation uses a persistent `ccache` cache. The macOS test job installs a version-pinned upstream Universal ccache binary with SHA-256 verification, without Homebrew; C/C++ and Objective-C++ compiler launchers use it when installation succeeds. The macOS cache is capped at 500 MB and persisted with GitHub Actions cache restore/save, separated by ccache version, toolchain, runner architecture, and Qt version/architecture. Installation or cache-service failures do not prevent ordinary compilation; cache statistics are reported when ccache is available. The macOS Debug test job uses Ninja and explicitly configures only `x86_64` on the Intel runner; the default local Universal build remains `x86_64;arm64`. Build jobs request four parallel compile tasks. Common test implementation sources are built in reusable object libraries; the QML integration executable retains its own QML-registered C++ sources so its generated type registration is preserved. Windows currently uses the Visual Studio generator, for which CMake's compiler-launcher cache integration is not enabled.
- The Windows 11 ARM64 job is available only through manual workflow dispatch. It builds SoX 14.4.2, runs all 25 Debug/CTest targets including the SoX resampler integration suite, verifies the ARM64 VC++ redistributable, and compiles the ARM64 installer. It uses four parallel build tasks; the Visual Studio generator does not use the CMake compiler-launcher cache.
- The Release packaging job builds the full app on Ubuntu and Windows; Linux verifies TAR/DEB contents and metadata, Windows verifies the x64 redistributable and compiles the x64 installer.
- The CI workflow runs on pushes to `dev` and on pull-request events; pushes to topic branches do not start a second, duplicate workflow run. Compiler outputs are cached between Ubuntu and macOS test runs, subject to GitHub Actions cache visibility and eviction.
- macOS signing/package generation remains owner-local. The universal-bundle checker's unit tests are part of the repository tooling test suite with mocked `file`/`lipo` commands; inspecting a real packaged `.app` remains a manual macOS step.
- CI does not test translation wording/catalog completeness, source formatting, or static QML layout. Translation catalogs are synchronized as part of the build; formatters are run as a development task, not as a test suite.
