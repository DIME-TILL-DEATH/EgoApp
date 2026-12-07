# Documentation index

Keep each fact in one primary document. Other documents should link to it rather than repeat its status or implementation details.

| Document | Owns |
|---|---|
| [AGENTS.md](../AGENTS.md) | Mandatory repository rules, safety invariants, TDD, Git workflow |
| [HANDOFF.md](../HANDOFF.md) | Current branch/HEAD, active work, CI evidence, risks, owner-side pending checks, next action |
| [AI_CONTEXT.md](AI_CONTEXT.md) | Short agent entry point and non-negotiable project invariants |
| [ARCHITECTURE.md](ARCHITECTURE.md) | High-level component map and runtime/QML boundaries |
| [architecture/WORKSPACES.md](architecture/WORKSPACES.md) | Workspace initialization/switching, watcher behavior, ownership, dependency seams |
| [architecture/PLAYLISTS.md](architecture/PLAYLISTS.md) | PlaylistModel, nested playlist paths, numbered .ego format, path resolution and persistence |
| [architecture/MEDIA_IMPORT.md](architecture/MEDIA_IMPORT.md) | Media browser, filesystem safety, import/delete transaction behavior |
| [architecture/AUDIO.md](architecture/AUDIO.md) | Playback components, decoder/mixer/output lifecycle |
| [PERFORMANCE_INVESTIGATIONS.md](PERFORMANCE_INVESTIGATIONS.md) | Measurement methodology, synthetic baselines, and remaining device-level validation |
| [PLATFORM_SUPPORT.md](PLATFORM_SUPPORT.md) | OS/Qt targets, CI matrix, packaging and support evidence |
| [ROADMAP.md](ROADMAP.md) | Approved next workstream and unscheduled product candidates |
| [THIRD_PARTY_LICENSES.md](../THIRD_PARTY_LICENSES.md) | Third-party SoX/libSoX license texts, known build provenance, and unresolved codec configuration |

## Ownership rule

- Current status appears only in HANDOFF.
- Platform support and CI policy appear only in PLATFORM_SUPPORT.
- Component contracts appear in their subsystem architecture document.
- Durable agent instructions appear in AGENTS; AI_CONTEXT only points agents to the right material.
- Completed implementation history is preserved in Git commits/PRs, not copied into active planning documents.
