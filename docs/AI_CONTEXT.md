# AI context

This file is a short entry point for coding agents, not a second architecture manual or work log.

## Read in this order

1. [`AGENTS.md`](../AGENTS.md) — mandatory engineering, safety, testing, and Git rules.
2. [`HANDOFF.md`](../HANDOFF.md) — current branch baseline, active work, CI evidence, risks, and next action.
3. [Documentation index](README.md) — select the relevant architecture or platform document.
4. Source code and tests — authoritative for current implementation.

## Project summary

EgoApp is a Qt desktop application for AMT EgoGig4. It manages workspaces, playlists, media preparation, and playback. QML is the presentation layer; C++ services/models own domain, filesystem, persistence, and platform behavior.

## Non-negotiable invariants

- Preserve user data on every failed or partial filesystem operation.
- Preserve the existing numbered `.ego` file format.
- `.ego` media paths are rooted at the selected workspace; a leading slash is a workspace-root marker, never a host-filesystem root.
- Keep filesystem/domain logic out of QML. Respect Qt Model/View notification and index contracts.
- In the editors, selection never starts playback. Playback requires an explicit user command; keyboard focus is visually distinct from row selection.
- Use explicit ownership and lifetime semantics; treat asynchronous cancellation/failure as distinct from success.
- Qt Multimedia is the primary audio path. SoX is legacy; do not edit third-party SoX internals.
- `WavHeader` is a small SoX-independent shared library; keep WAV header serialization independent from the legacy converter.
- Add a failing regression test before behavior changes; keep tests out of ordinary builds unless `BUILD_TESTING=ON`.

## External source of truth

When behavior depends on the EgoGIG device or firmware, inspect the companion [DIME-TILL-DEATH/EgoGIG](https://github.com/DIME-TILL-DEATH/EgoGIG) repository. Follow the version/tag and source-inspection procedure in `AGENTS.md`; do not infer device behavior from EgoApp alone.

Do not copy platform matrices, CI histories, subsystem contracts, implementation plans, or manual checklists into this file.
