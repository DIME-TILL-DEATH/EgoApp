# Documentation index

Keep each fact in one primary document. Other documents should link to it rather than repeat its status or implementation details.

| Document | Owns |
|---|---|
| [AGENTS.md](../AGENTS.md) | Mandatory repository rules, safety invariants, TDD, Git workflow |
| [HANDOFF.md](../HANDOFF.md) | Current repository baseline, engineering focus, risks, and next action |
| [AI_CONTEXT.md](AI_CONTEXT.md) | Short agent entry point and non-negotiable project invariants |
| [ROADMAP.md](ROADMAP.md) | Approved future work only |
| [ARCHITECTURE.md](ARCHITECTURE.md) | High-level component map and runtime/QML boundaries |
| [architecture/WORKSPACES.md](architecture/WORKSPACES.md) | Workspace initialization/switching, watcher behavior, ownership, dependency seams |
| [architecture/PLAYLISTS.md](architecture/PLAYLISTS.md) | PlaylistModel, nested playlist paths, numbered .ego format, path resolution and persistence |
| [architecture/SONG_LIBRARY.md](architecture/SONG_LIBRARY.md) | Reusable workspace-level .ego copies and transfer safety |
| [architecture/MEDIA_IMPORT.md](architecture/MEDIA_IMPORT.md) | Media browser, filesystem safety, import/delete transaction behavior |
| [architecture/AUDIO.md](architecture/AUDIO.md) | Playback components, decoder/mixer/output lifecycle |
| [PLATFORM_SUPPORT.md](PLATFORM_SUPPORT.md) | OS/Qt targets, CI matrix, packaging and support evidence |

## Ownership rule

- HANDOFF describes only the current repository state and immediate engineering focus.
- PLATFORM_SUPPORT owns platform targets and CI policy.
- Component contracts appear in their subsystem architecture document.
- Durable agent instructions appear in AGENTS; AI_CONTEXT only points agents to the right material.
- ROADMAP contains only approved work that remains to be done.
