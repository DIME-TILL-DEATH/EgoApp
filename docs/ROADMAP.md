# Roadmap

This document lists approved work that has not yet been implemented. Completed work is intentionally not repeated here; its implementation and review history remain available in Git commits and pull requests.

## Approved implementation work

### MIDI settings file boundary

**Status:** Approved; low priority.

- Extract binary parsing, serialization, validation, and Program Change value conversion into a pure `MidiSettingsFile` component.
- Preserve reserved bytes and the independent atomic-save behavior of `ctrl.ego` and `midi_map.ego`.

### Dependency-constructor consolidation

**Status:** Approved; low priority.

- Consolidate test/production dependency injection around the existing dependency structures where this reduces overloads without obscuring ownership or lifetime contracts.
