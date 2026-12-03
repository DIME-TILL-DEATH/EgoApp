# Engineering handoff

> Short-lived checkpoint for the next engineering session. Durable rules live in `AGENTS.md`; architecture and platform facts live in `docs/`. Do not turn this file into a project history.

**Updated:** 2026-12-03  
**Integration branch:** `dev` (`c77d7a6296c5ffb0705f842364fd8cb32c7eeb17`)  
**Active branch:** `feature/windows-arm64-installer`  
**Last integration change:** ARM64 VC++ redistributable added in [`c77d7a6`](https://github.com/DIME-TILL-DEATH/EgoApp/commit/c77d7a6296c5ffb0705f842364fd8cb32c7eeb17).

## Current state

- PRs #21–#26 are merged into `dev`; the T1–T6 architecture/test work and Windows/Linux packaging fixes are complete.
- Native Windows ARM64 compile feasibility is established in CI: pinned SoX/GSM/LPC10 ARM64 libraries, application Debug build, Qt tests, and Release build pass.
- ARM64 remains **experimental**, not a supported release target. The ARM64 redistributable is tracked; signature/version verification and native ARM64 installer compilation have been added to CI but are awaiting the first run. Physical-device runtime validation remains pending.
- The x64 Windows installer and Linux TAR/DEB packaging build in CI. CI success does not replace owner-side installation, launch, or minimum-OS validation.

## CI evidence

- [PR CI run 46930859746](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/46930859746): all six jobs passed, including ARM64 Debug/tests/Release, three-platform test matrix, Linux TAR/DEB checks, and Windows x64 installer compilation.
- [Post-documentation run 46934408785](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/46934408785): Ubuntu, Windows x64, macOS, and Windows ARM64 test/build jobs passed. The Release packaging job was skipped for this push event; packaging evidence is from the PR run above.

## Active workstream — Windows ARM64 installer/runtime

1. The owner added `deploy_windows/release/VC_redist.arm64.exe` to `dev`; the topic branch is based on that exact commit.
2. Added a regression contract test and CI coverage for architecture/runtime mapping, Microsoft signature/version verification, and native ARM64 installer output. The first CI run must pass before the redistributable manifest can be finalized with its SHA-256.
3. Native ARM64 Release packaging now configures Inno Setup to produce `EgoGIG_Setup-arm64.exe` and stages `VC_redist.arm64.exe`; x64 packaging remains in its existing Release job.
4. After CI passes, record the binary manifest and validate installation, runtime skip/upgrade/reboot behavior, and core application workflows on physical Windows ARM64 hardware before declaring support.

## Owner-side validation still pending

- Windows x64: install/uninstall, offline runtime installation, already-current/older/missing VC++ runtime paths, reboot-required/failure handling, and launch on Windows 10 1809.
- Linux: install and launch generated TAR/DEB packages on Ubuntu 22.04.
- W3/W4 fixes: manually recheck media deletion refresh and switching to an empty workspace.
- macOS: recheck unavailable/deleted workspace handling and confirm the deferred application-icon check during final release validation.
- Windows ARM64: first CI verification of the tracked redistributable and installer, then physical-device installation/runtime validation.

## Decisions and constraints

- Windows 7, Windows 8/8.1, and Windows 10 earlier than 1809 are out of scope. Windows x64 minimum remains Windows 10 1809.
- Linux baseline is Ubuntu 22.04 only; do not imply support for other distributions.
- ARM64 is an experimental target until installer/runtime and native-device checks pass.
- Qt is the primary audio preparation/playback path; SoX is isolated legacy functionality. Do not modify third-party SoX implementation.
- New behavior changes follow TDD. Keep commits logical rather than step-sized.
