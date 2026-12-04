# Platform support

CI compilation is not proof of runtime support. Supported OS baselines remain owner-defined.

## Build tools

- The project-wide minimum is CMake 3.25. This applies to every supported Qt configuration, including Qt 6.7. A newer CMake is backward-compatible with the project's declared CMake 3.25 baseline.
- CI pins CMake 3.25.2 for Linux Qt 6.11 and Qt 6.12 jobs; other runners must provide CMake 3.25 or newer.

## Target matrix

| Target | Qt used in CI | Minimum / baseline OS | Status |
|---|---:|---|---|
| macOS | 6.7.3 | macOS 11 | Build/tests in CI; minimum-OS runtime and release-signing validation are owner-side |
| Windows x64 | 6.12.1 | Windows 10 1809 | Build/tests and installer compilation in CI; generated Release staging is written to repository-level `deploy_windows/` |
| Windows ARM64 | 6.12.1 | Windows 11 ARM64 | Experimental; native Debug/tests and Release installer compilation pass in CI; runtime support is not claimed |
| Linux | 6.12.1 | Ubuntu 22.04 | Build/tests and TAR/DEB packaging checks in CI; Release artifacts are staged in repository-level `deploy_linux/` |

## Windows

- Windows 7, Windows 8/8.1, and Windows 10 versions earlier than 1809 are out of scope.
- Windows x64 minimum remains Windows 10 1809.
- ARM64 targets Windows 11 ARM64 and remains experimental. Validation scope is native compilation, automated tests, and installer compilation in CI; no owner-side physical-device test is planned.
- ARM64 CI uses the native `windows-11-arm` runner, Qt `win64_msvc2022_arm64`, and the MSVC v143 toolset.
- The x64 and ARM64 VC++ redistributables are tracked under `deploy_windows/release/`; their signatures, versions, and hashes are verified in CI. The matching redistributable is staged into each installer payload.

## macOS

- Qt 6.7.3 is used in CI; macOS 11 is the minimum target.
- Keep `CMAKE_OSX_DEPLOYMENT_TARGET`, `LSMinimumSystemVersion`, and binary verification aligned.
- App Store and Standalone packaging have different signing identities and entitlements. Do not place certificates, provisioning profiles, or notarization credentials in CI.
- Standalone notarization is a manual owner workflow documented in `deploy_mac/Standalone/manual_notarization.md`.

## Linux

- Ubuntu 22.04 is the minimum distribution baseline.
- Qt 6.12 requires CMake 3.25+; Qt 6.11 requires CMake 3.22+.
- Release packaging requires `cqtdeployer`, Qt `qmake`, `tar`, and `dpkg-deb`; missing tools fail configuration.
- Linux Release artifacts (`EgoGIG.tar.gz` and `EgoGIG.deb`) are staged in the repository-level `deploy_linux/` directory, independent of the CMake build directory.
- CI verifies TAR archive layout and DEB metadata (`Package: egogig`, `Architecture: amd64`) at that location.

## CI

The source of truth is `.github/workflows/ci.yml`.

- A dedicated Ubuntu 22.04 job verifies repository formatting with clang-format 18.1.8 and Qt 6.7.3 `qmlformat`; the source scope and exclusions are defined by `scripts/format_code.py`.

- The Debug test matrix runs thirteen Qt Test targets on Ubuntu 22.04, macOS 15 Intel, and Windows Server 2022.
- The native Windows 11 ARM64 job builds dependencies, runs Debug/CTest, verifies the ARM64 VC++ redistributable, and compiles the ARM64 installer.
- The Release packaging job builds the full app on Ubuntu and Windows; Linux verifies TAR/DEB contents and metadata, Windows verifies the x64 redistributable and compiles the x64 installer.
- macOS signing/package generation remains owner-local.
