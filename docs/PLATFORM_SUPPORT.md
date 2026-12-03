# Platform support

Target versions are owner-defined. CI compilation is not proof of runtime support; only claim a supported target after the relevant minimum-OS and installation/runtime checks pass.

## Target matrix

| Target | Qt used in CI | Minimum / baseline OS | Status |
|---|---:|---|---|
| macOS | 6.7.3 | macOS 11 | Build/tests in CI; minimum-OS runtime and release-signing validation are owner-side |
| Windows x64 | 6.12.1 | Windows 10 1809 | Build/tests and installer compilation in CI; installation/runtime checks remain owner-side |
| Windows ARM64 | 6.12.1 | Windows 11 ARM64 | Experimental; native Debug/tests/Release installer and redistributable verification pass in CI; physical-device installation/runtime validation remains owner-side |
| Linux | 6.12.1 | Ubuntu 22.04 | Build/tests and TAR/DEB packaging checks in CI; installation/launch validation remains owner-side |

Ubuntu 22.04 is the only Linux distribution baseline currently claimed. Do not infer support for Ubuntu 24.04, Debian, or other distributions.

## Windows scope

- Windows 7, Windows 8/8.1, and Windows 10 versions earlier than 1809 are out of scope.
- Windows x64 minimum remains Windows 10 1809.
- Windows ARM64 is experimental, not a supported release target.
- ARM64 CI uses the native `windows-11-arm` runner, Qt `win64_msvc2022_arm64`, and the MSVC v143 toolset selected by `scripts/resolve_visual_studio.ps1`.
- `scripts/build_sox_arm64.ps1` builds pinned SoX 14.4.2/GSM/LPC10 ARM64 archives. The source-list patch changes only cloned upstream CMake metadata; it does not modify third-party C implementation or tracked x64 archives.
- `deploy_windows/release/VC_redist.arm64.exe` is tracked. The native ARM64 CI job verifies its Microsoft Authenticode signature, exact file version and SHA-256, then builds `EgoGIG_Setup-arm64.exe` with the matching redistributable staged into the installer payload. See [the ARM64 redistributable manifest](../deploy_windows/release/VC_redist.arm64.manifest.md).
- Remaining ARM64 work: validate installation/runtime on native ARM64 hardware.

The x64 VC++ redistributable is tracked at `deploy_windows/release/VC_redist.x64.exe`; its signer, version, and hash are recorded in the adjacent manifest. The installer embeds the redistributable so end-user installation can work offline. CI verifies the binary and compiles the x64 Inno Setup installer; it does not exercise installation or runtime upgrade behavior.

## macOS

- Qt 6.7.3 is used in CI; macOS 11 is the minimum target.
- Keep `CMAKE_OSX_DEPLOYMENT_TARGET`, `LSMinimumSystemVersion`, and the post-deployment binary verification script aligned.
- App Store and Standalone packaging have different signing identities and entitlements. Do not place certificates, provisioning profiles, or notarization credentials in CI.
- Standalone notarization is a manual owner workflow documented in `deploy_mac/Standalone/manual_notarization.md`.
- App Store sandbox access to an externally selected workspace remains a planned workstream; see [ROADMAP.md](ROADMAP.md).

## Linux

- Ubuntu 22.04 is the minimum and only claimed distribution baseline.
- Qt 6.12 requires CMake 3.25+; Qt 6.11 requires CMake 3.22+.
- Release packaging requires `cqtdeployer`, Qt `qmake`, `tar`, and `dpkg-deb`; missing tools fail configuration.
- CI verifies the TAR archive's relative `app/` root, application and converter executables, and DEB metadata (`Package: egogig`, `Architecture: amd64`).

## CI workflow

The source of truth is `.github/workflows/ci.yml`.

- The Debug test matrix runs eleven Qt Test targets on Ubuntu 22.04, macOS 15 Intel, and Windows Server 2022.
- A native Windows 11 ARM64 job runs the Visual Studio resolver, SoX, and installer configuration regression tests; builds the ARM64 dependencies; builds Debug and runs CTest; verifies the ARM64 VC++ redistributable's signature/version/hash; and compiles the ARM64 Inno Setup installer, checking its output and staged runtime.
- The Release packaging job runs for pull requests targeting `dev` or `master`, and pushes to `master`. It builds the full app on Ubuntu and Windows; Linux verifies TAR/DEB contents and metadata, Windows verifies the x64 redistributable and compiles the x64 installer. ARM64 installer packaging is checked in the native ARM64 job.
- macOS signing/package generation remains owner-local.

## Evidence and limits

- [Latest PR CI run 47077440493](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/47077440493) passed all six jobs on the current ARM64 installer branch head: native Windows 11 ARM64 Debug/tests/Release installer, Windows x64 Release installer smoke test, Ubuntu Release TAR/DEB packaging, and the Linux/macOS/Windows test matrix.
- [Push CI run 47073784310](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/47073784310) passed all four applicable test/build jobs, including native ARM64 installer packaging; the generic Release packaging job was skipped for this feature-branch push event.
- CI does not establish runtime compatibility with macOS 11, Windows 10 1809, or real Ubuntu desktop environments. Nor does ARM64 compile/installer success establish physical-device support.
