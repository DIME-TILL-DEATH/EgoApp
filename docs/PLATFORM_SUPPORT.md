# Platform support

CI compilation is not proof of runtime support. Supported OS baselines remain owner-defined.

## Target matrix

| Target | Qt used in CI | Minimum / baseline OS | Status |
|---|---:|---|---|
| macOS | 6.7.3 | macOS 11 | Build/tests in CI; minimum-OS runtime and release-signing validation are owner-side |
| Windows x64 | 6.12.1 | Windows 10 1809 | Build/tests and installer compilation in CI |
| Windows ARM64 | 6.12.1 | Windows 11 ARM64 | Experimental; native Debug/tests and Release installer compilation pass in CI; runtime support is not claimed |
| Linux | 6.12.1 | Ubuntu 22.04 | Build/tests and TAR/DEB packaging checks in CI |

Ubuntu 22.04 is the only Linux distribution baseline currently claimed. Do not infer support for Ubuntu 24.04, Debian, or other distributions.

## Windows

- Windows 7, Windows 8/8.1, and Windows 10 versions earlier than 1809 are out of scope.
- Windows x64 minimum remains Windows 10 1809.
- ARM64 targets Windows 11 ARM64 and remains experimental. Validation scope is native compilation, automated tests, and installer compilation in CI; no owner-side physical-device test is planned.
- ARM64 CI uses the native `windows-11-arm` runner, Qt `win64_msvc2022_arm64`, and the MSVC v143 toolset.
- The x64 and ARM64 VC++ redistributables are tracked under `deploy_windows/release/`; their signatures, versions, and hashes are verified in CI. The matching redistributable is staged into each installer payload.
- Outstanding packaging adjustment: local Windows Release outputs should be collected under the application-root `deploy_windows_bin`, not left in the build directory.

## macOS

- Qt 6.7.3 is used in CI; macOS 11 is the minimum target.
- Keep `CMAKE_OSX_DEPLOYMENT_TARGET`, `LSMinimumSystemVersion`, and binary verification aligned.
- App Store and Standalone packaging have different signing identities and entitlements. Do not place certificates, provisioning profiles, or notarization credentials in CI.
- Standalone notarization is a manual owner workflow documented in `deploy_mac/Standalone/manual_notarization.md`.

## Linux

- Ubuntu 22.04 is the minimum and only claimed distribution baseline.
- Qt 6.12 requires CMake 3.25+; Qt 6.11 requires CMake 3.22+.
- Release packaging requires `cqtdeployer`, Qt `qmake`, `tar`, and `dpkg-deb`; missing tools fail configuration.
- CI verifies TAR archive layout and DEB metadata (`Package: egogig`, `Architecture: amd64`).
- Outstanding packaging adjustment: place Release outputs in the application directory using the same deployment-directory approach as macOS, rather than leaving artifacts in the build directory.

## CI

The source of truth is `.github/workflows/ci.yml`.

- The Debug test matrix runs eleven Qt Test targets on Ubuntu 22.04, macOS 15 Intel, and Windows Server 2022.
- The native Windows 11 ARM64 job builds dependencies, runs Debug/CTest, verifies the ARM64 VC++ redistributable, and compiles the ARM64 installer.
- The Release packaging job builds the full app on Ubuntu and Windows; Linux verifies TAR/DEB contents and metadata, Windows verifies the x64 redistributable and compiles the x64 installer.
- macOS signing/package generation remains owner-local.

## Evidence

- [PR CI run 47081340432](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/47081340432): all six jobs passed on the merged PR #27 head.
- CI does not establish runtime compatibility with macOS 11, Windows 10 1809, or real Ubuntu desktop environments. ARM64 CI establishes compile/test/installer feasibility only, not device runtime support.
