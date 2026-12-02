# Engineering handoff

> Short-lived checkpoint for the next engineering session. Durable rules live in `AGENTS.md`; architecture and platform facts live in `docs/`. Do not turn this file into a project history.

**Updated:** 2026-12-02  
**Integration branch:** `dev`  
**Current HEAD:** `03c5c1f7c6529a04a361c99118c7ce20c890d084`  
**Last completed change:** PR [#26](https://github.com/DIME-TILL-DEATH/EgoApp/pull/26), squash-merged as [`ae62946`](https://github.com/DIME-TILL-DEATH/EgoApp/commit/ae62946809a27afad3016747b059eebc96808fef).

## Current state

- PRs #21–#26 are merged into `dev`; the T1–T6 architecture/test work and Windows/Linux packaging fixes are complete.
- Native Windows ARM64 compile feasibility is established in CI: pinned SoX/GSM/LPC10 ARM64 libraries, application Debug build, Qt tests, and Release build pass.
- ARM64 remains **experimental**, not a supported release target. ARM64 redistributable/installer integration and physical-device runtime validation are not implemented/verified.
- The x64 Windows installer and Linux TAR/DEB packaging build in CI. CI success does not replace owner-side installation, launch, or minimum-OS validation.

## CI evidence

- [PR CI run 46930859746](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/46930859746): all six jobs passed, including ARM64 Debug/tests/Release, three-platform test matrix, Linux TAR/DEB checks, and Windows x64 installer compilation.
- [Post-documentation run 46934408785](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/46934408785): Ubuntu, Windows x64, macOS, and Windows ARM64 test/build jobs passed. The Release packaging job was skipped for this push event; packaging evidence is from the PR run above.

## Next workstream — Windows ARM64 installer/runtime

1. Obtain the official Microsoft ARM64 VC++ redistributable. Verify Authenticode signer/status, file version, and SHA-256; add a manifest analogous to `deploy_windows/release/VC_redist.x64.manifest.md`.
2. Extend architecture selection and Inno Setup packaging to bundle the matching ARM64 redistributable and produce an architecture-specific installer. Keep x64 behavior unchanged.
3. Add focused regression tests first (TDD): architecture-to-runtime selection, installer naming/inputs, and runtime detection/exit-code handling. Run the full x64/Linux/macOS matrix and native ARM64 Debug/tests/Release.
4. Validate installation, runtime skip/upgrade/reboot behavior, and core application workflows on physical Windows ARM64 hardware before declaring support.

## Owner-side validation still pending

- Windows x64: install/uninstall, offline runtime installation, already-current/older/missing VC++ runtime paths, reboot-required/failure handling, and launch on Windows 10 1809.
- Linux: install and launch generated TAR/DEB packages on Ubuntu 22.04.
- W3/W4 fixes: manually recheck media deletion refresh and switching to an empty workspace.
- macOS: recheck unavailable/deleted workspace handling and confirm the deferred application-icon check during final release validation.
- Windows ARM64: installer/runtime and physical-device validation as described above.

## Decisions and constraints

- Windows 7, Windows 8/8.1, and Windows 10 earlier than 1809 are out of scope. Windows x64 minimum remains Windows 10 1809.
- Linux baseline is Ubuntu 22.04 only; do not imply support for other distributions.
- ARM64 is an experimental target until installer/runtime and native-device checks pass.
- Qt is the primary audio preparation/playback path; SoX is isolated legacy functionality. Do not modify third-party SoX implementation.
- New behavior changes follow TDD. Keep commits logical rather than step-sized.
