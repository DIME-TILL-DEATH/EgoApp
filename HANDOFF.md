# Engineering handoff

> Current repository state and immediate engineering focus. Repository rules live in `AGENTS.md`; approved future work lives in `docs/ROADMAP.md`.

**Updated:** 2026-12-21  
**Integration branch:** `dev`

## Current engineering focus

Routine CI excludes Windows ARM64 because its native validation job materially exceeds the duration of every supported-platform job. ARM64 build, test, and installer validation remain available through manual workflow dispatch. Windows ARM64 is experimental and is not a supported user platform.

The current CI repair links `Qt6::Widgets` to `converter_qml_integration_tests` and includes `QStyle` directly where the test inspects `QApplication::style()`. Run #2766 confirmed the Widgets dependency fixed the original missing-`QApplication` header, then exposed a second compile error: `QStyle` was only forward-declared by `QApplication` on Ubuntu, Windows, and macOS. The direct include addresses that incomplete-type error.

The CI comparison is based on completed run #2735: ARM64 took 14m44s; the longest non-ARM64 job (macOS 15 Intel) took 9m23s. The ARM64 job therefore exceeds the 5% allowance by about 4m53s. It serializes SoX library generation, Debug build/tests, and Release installer compilation; the x64 test and release builds run as separate jobs. The ARM64 Visual Studio generator does not use CMake's compiler-launcher cache, so the existing ccache arguments do not accelerate it.

## Next action

Verify the Qt Widgets target dependency fix with the restarted PR CI on Ubuntu, Windows x64, and macOS. Use manual workflow dispatch when native Windows ARM64 validation is needed.

## Working constraints

- Preserve user data and existing file-format/path contracts.
- Keep filesystem and domain logic in C++ services/models rather than QML.
- Respect Qt Model/View index and notification contracts.
- Keep tests focused on backend invariants, state transitions, model/view contracts, and collaboration between objects. Do not test exact UI wording, translations, formatting, static QML layout, or source-code text.
- Group related changes into coherent commits and follow the repository branch/PR workflow in `AGENTS.md`.
