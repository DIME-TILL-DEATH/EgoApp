# Engineering handoff

> Current repository state and immediate engineering focus. Repository rules live in `AGENTS.md`; approved future work lives in `docs/ROADMAP.md`.

**Updated:** 2026-12-21  
**Integration branch:** `dev`

## Current engineering focus

Routine CI excludes Windows ARM64 because its native validation job materially exceeds the duration of every supported-platform job. ARM64 build, test, and installer validation remain available through manual workflow dispatch. Windows ARM64 is experimental and is not a supported user platform.

The QML integration tests now focus on functional flows and their effects: playlist activation, workspace discovery and switching, MIDI mapping reload, and unsaved-change decisions. Presentation assertions (colors, exact style, layout/geometry, decorative-element visibility, and QML implementation details) have been removed. The converter integration test still verifies settings migration and that its controls invoke the conversion core with the expected parameters and output path.

## Next action

Run the PR CI for the focused test suite changes, confirm all supported-platform jobs pass, and compare total/per-job durations with the previous run. Use manual workflow dispatch when native Windows ARM64 validation is needed.

## Working constraints

- Preserve user data and existing file-format/path contracts.
- Keep filesystem and domain logic in C++ services/models rather than QML.
- Respect Qt Model/View index and notification contracts.
- Keep tests focused on backend invariants, state transitions, model/view contracts, and collaboration between objects. Do not test exact UI wording, translations, formatting, static QML layout, or source-code text.
- Group related changes into coherent commits and follow the repository branch/PR workflow in `AGENTS.md`.
