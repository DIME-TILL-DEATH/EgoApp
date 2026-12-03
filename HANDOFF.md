# Engineering handoff

> Short-lived checkpoint for the next engineering session. Durable rules live in `AGENTS.md`; architecture and platform facts live in `docs/`. Do not turn this file into a project history.

**Updated:** 2026-12-03  
**Integration branch:** `dev` (`c77d7a6296c5ffb0705f842364fd8cb32c7eeb17`)  
**Active branch:** `feature/windows-arm64-installer` (`432df23d7b0c944b467e9c0b7dd4937cc006bf25`)  
**Active PR:** [#27 Windows ARM64 installer and VC++ runtime packaging](https://github.com/DIME-TILL-DEATH/EgoApp/pull/27).

## Current state

- PRs #21–#26 are merged into `dev`; the T1–T6 architecture/test work and Windows/Linux packaging fixes are complete.
- Native Windows ARM64 compile feasibility, Debug/tests, and Release installer compilation pass in CI.
- The tracked ARM64 VC++ redistributable's Microsoft Authenticode signature, file version, and SHA-256 are verified; its adjacent manifest is complete.
- PR #27 has passing CI across the Linux, macOS, Windows x64, and Windows ARM64 jobs. It is not merged yet.
- ARM64 remains **experimental**, not a supported release target. Physical Windows ARM64 installation/runtime validation remains owner-side.

## CI evidence

- [Latest PR CI run 47077440493](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/47077440493): all six jobs passed on the current head `432df23`. This includes native Windows 11 ARM64 Debug/tests/Release installer, Windows x64 Release installer smoke test, Ubuntu Release TAR/DEB packaging, and the Linux/macOS/Windows test matrix.
- [Push CI run 47073784310](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/47073784310): all four applicable test/build jobs passed, including the complete native ARM64 installer job. The generic Release packaging job is skipped for this feature-branch push event.
- ARM64 redistributable evidence is recorded in [VC_redist.arm64.manifest.md](deploy_windows/release/VC_redist.arm64.manifest.md): version `14.44.35211.0`, size `11,722,336` bytes, SHA-256 `5139E1440C3A20B92153A4DB561C069A0175AAF76C276C3E5B6F56099EDCF4B0`.

## Active workstream — Windows ARM64 installer/runtime

Implementation and automated validation are complete on PR #27:
1. Architecture/runtime mapping and Inno Setup contracts are covered by a regression test.
2. Native ARM64 CI verifies the Microsoft-signed redistributable and its version/hash.
3. Native ARM64 Release packaging compiles `EgoGIG_Setup-arm64.exe` and confirms the matching redistributable is staged in the installer payload.
4. The x64 packaging path remains covered by the Windows Server 2022 Release job.

Next: squash-merge PR #27 after owner approval, then perform physical Windows 11 ARM64 installation/runtime validation before considering ARM64 support beyond experimental.

## Owner-side validation still pending

- Windows x64: install/uninstall, offline runtime installation, already-current/older/missing VC++ runtime paths, reboot-required/failure handling, and launch on Windows 10 1809.
- Linux: install and launch generated TAR/DEB packages on Ubuntu 22.04.
- W3/W4 fixes: manually recheck media deletion refresh and switching to an empty workspace.
- macOS: recheck unavailable/deleted workspace handling and confirm the deferred application-icon check during final release validation.
- Windows ARM64: install/uninstall on physical Windows 11 ARM64 hardware; exercise missing/current/older runtime, skip/upgrade/reboot-required/failure paths, and launch/core workflows.

## Decisions and constraints

- Windows 7, Windows 8/8.1, and Windows 10 earlier than 1809 are out of scope. Windows x64 minimum remains Windows 10 1809.
- Linux baseline is Ubuntu 22.04 only; do not imply support for other distributions.
- ARM64 targets Windows 11 ARM64 and remains experimental until native-device installation/runtime validation passes.
- Qt is the primary audio preparation/playback path; SoX is isolated legacy functionality. Do not modify third-party SoX implementation.
- New behavior changes follow TDD. Keep commits logical rather than step-sized.
