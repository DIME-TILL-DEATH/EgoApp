# Engineering handoff

> Concise project checkpoint. Permanent engineering rules live in `AGENTS.md`; subsystem contracts live in `docs/`.

**Updated:** 2026-12-05  
**Integration branch:** `dev`  
**Latest integration:** [`7c848e4`](https://github.com/DIME-TILL-DEATH/EgoApp/commit/7c848e4187b43bf364d498983ee89dd113f647fa)  
**Active feature work:** `fix/legacy-wav-converter` (approved legacy SoX converter hardening)

## Active converter hardening checkpoint

- Approved implementation sequence and acceptance constraints are recorded in `docs/ROADMAP.md` on `fix/legacy-wav-converter`.
- Initial source audit confirmed unsafe SoX ownership, incorrect RIFF scanning/whole-file buffering, and Core/QML settings and result-reporting gaps. macOS packaging embeds a plain executable at `EgoGIG.app/Contents/MacOS/wavconverter`; Linux uses `WavConverter`. The macOS launcher path is structurally correct; the Linux launcher still uses the stale `IrConverter` name.
- No converter runtime checks have yet been run. Changes are being made through GitHub Git objects and require CI validation.

## Latest documentation checkpoint

- [`899a352`](https://github.com/DIME-TILL-DEATH/EgoApp/commit/899a352d3766c273922d7673c3adbe3464badc88) updates `docs/ROADMAP.md` with the approved informational Spotlight tour: native Qt Quick/QML, useful with empty workspace/playlist/SD-card content, no user actions or demo data, and manual replay through Help.
- No implementation has started. Before coding, inspect startup/settings ownership and resolve unfinished-tour dismissal plus changelog presentation and precedence; then prepare TDD coverage.

## Current baseline

- Repository-wide C++/QML formatting, formatter configuration, script, and CI validation are integrated.
- Project-wide minimum CMake version is 3.25, including configurations using Qt 6.7.
- CI uses CMake 3.25.2 for Linux Qt 6.11 and Qt 6.12 jobs.
- The staged repository-maintenance plan is complete; see Git history and PRs [#41](https://github.com/DIME-TILL-DEATH/EgoApp/pull/41) and [#42](https://github.com/DIME-TILL-DEATH/EgoApp/pull/42).

## Project invariants

- Preserve user data and the existing numbered `.ego` format.
- `.ego` media paths are rooted at the selected workspace; a leading slash is a workspace-root marker, never a host-filesystem root.
- Qt Multimedia is the primary audio path; SoX is legacy. Do not modify third-party SoX implementation.
- New behavior follows TDD. Keep tests and affected documentation in the same coherent change.
- Use short-lived topic branches from `dev`, PRs targeting `dev`, and squash merge by default.
- Windows x64 minimum: Windows 10 1809; Windows ARM64 remains experimental. Linux baseline: Ubuntu 22.04.
- CMake minimum: 3.25 for all supported Qt configurations.

## Starting new work

The application onboarding concept is approved and scoped in `docs/ROADMAP.md`: an informational Spotlight tour built with Qt Quick/QML, useful with empty user content, with manual replay through Help. No implementation has started. Before coding, inspect the startup lifecycle and settings ownership, resolve unfinished-tour dismissal and changelog presentation/precedence, then prepare TDD coverage. Begin from the latest `dev`, read `AGENTS.md` and relevant subsystem documentation, and keep the roadmap limited to newly approved future work.
