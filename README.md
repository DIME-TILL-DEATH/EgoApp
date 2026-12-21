# EgoApp

EgoApp is AMT's desktop application for **AMT EgoGig4** users. It helps create and edit playlists, organize media, and prepare content on an SD card or in a local folder for later transfer to the device.

## Features
- Create and edit playlists.
- Work with SD cards and local folders.
- Prepare audio(format conversion).
- Preview audio.
- Navigate playlist and audio-file lists with a shared keyboard context; selection is separate from explicit playback commands.

## Languages

The main application UI supports English, Russian, Italian, and German. Choose a language from Interface → Language or use the system default.

## Build requirements

- CMake 3.25 or newer is required for all project configurations, including builds using Qt 6.7.

## Target platforms

| Platform | Qt | Minimum target OS |
|---|---:|---|
| macOS | 6.7 | macOS 11 |
| Windows | 6.11/6.12 | Windows 10 1809 |
| Linux | 6.11/6.12 | Ubuntu 22.04 |

Ubuntu 22.04 is the only Linux distribution baseline currently claimed by the project; do not infer support for other distributions. These are targets, not proof of runtime validation. See [PLATFORM_SUPPORT.md](docs/PLATFORM_SUPPORT.md).

## Code formatting

C++ source and headers follow [`.clang-format`](.clang-format). QML follows [`.qmlformat.ini`](.qmlformat.ini). Use the repository formatter script with clang-format 18.1.8 and Qt 6.7.3 `qmlformat`:

```bash
python scripts/format_code.py --write  # apply formatting
python scripts/format_code.py --check  # verify formatting
```

The script covers tracked project C/C++ and QML sources, including tests. Generated outputs, deployment payloads, and third-party/vendor trees are excluded from formatting only; they remain tracked in Git and are not deleted or ignored.

## License

GNU Lesser General Public License v3.0 (LGPL-3.0)

## Developer and AI-agent documentation

See [AGENTS.md](AGENTS.md) for repository rules and [HANDOFF.md](HANDOFF.md) for the current engineering checkpoint and active work.
