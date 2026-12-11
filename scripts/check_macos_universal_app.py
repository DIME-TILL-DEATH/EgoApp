#!/usr/bin/env python3
"""Verify that every Mach-O binary in a macOS .app contains arm64 and x86_64 slices.

Requires the macOS command-line tools `file` and `lipo`.
"""
from __future__ import annotations

import argparse
import os
import pathlib
import re
import shutil
import subprocess
import sys


REQUIRED_ARCHITECTURES = {"arm64", "x86_64"}
MACHO_MARKERS = ("Mach-O", "universal binary")


def is_binary_description(description: str, path: pathlib.Path) -> bool:
    """Return whether `file` identified a Mach-O image or a static archive."""
    lowered = description.lower()
    return any(marker.lower() in lowered for marker in MACHO_MARKERS) or (
        path.suffix.lower() == ".a" and "archive" in lowered
    )


def inspect_app(
    app: pathlib.Path, file_tool: str, lipo_tool: str
) -> tuple[list[str], list[str]]:
    """Return checked binary paths and validation errors."""
    contents = app / "Contents"
    if app.suffix != ".app" or not app.is_dir() or not contents.is_dir():
        return [], [f"Not a macOS .app bundle with a Contents directory: {app}"]

    checked: list[str] = []
    errors: list[str] = []

    for directory, _, filenames in os.walk(contents, followlinks=False):
        for filename in filenames:
            path = pathlib.Path(directory) / filename
            if path.is_symlink() or not path.is_file():
                continue

            try:
                result = subprocess.run(
                    [file_tool, "-b", str(path)],
                    check=False,
                    capture_output=True,
                    text=True,
                )
            except OSError as error:
                errors.append(f"{path}: cannot run file: {error}")
                continue

            if result.returncode != 0:
                errors.append(f"{path}: file failed: {result.stderr.strip()}")
                continue
            if not is_binary_description(result.stdout, path):
                continue

            checked.append(str(path))
            try:
                result = subprocess.run(
                    [lipo_tool, "-archs", str(path)],
                    check=False,
                    capture_output=True,
                    text=True,
                )
            except OSError as error:
                errors.append(f"{path}: cannot run lipo: {error}")
                continue

            if result.returncode != 0:
                detail = result.stderr.strip() or result.stdout.strip()
                errors.append(f"{path}: lipo failed: {detail}")
                continue

            found = set(re.findall(r"\\b(?:arm64|x86_64)\\b", result.stdout))
            missing = sorted(REQUIRED_ARCHITECTURES - found)
            if missing:
                errors.append(
                    f"{path}: missing architecture(s): {', '.join(missing)} "
                    f"(lipo reported: {result.stdout.strip() or 'none'})"
                )

    if not checked:
        errors.append(f"No Mach-O binaries or static archives found in: {app}")
    return checked, errors


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(
        description="Check that every Mach-O binary in a .app is universal (arm64 + x86_64)."
    )
    parser.add_argument("app", type=pathlib.Path, help="Path to the .app bundle")
    args = parser.parse_args(argv)

    file_tool = shutil.which("file")
    lipo_tool = shutil.which("lipo")
    if not file_tool or not lipo_tool:
        print("ERROR: this check requires Apple's 'file' and 'lipo' tools.", file=sys.stderr)
        return 2

    checked, errors = inspect_app(args.app.expanduser(), file_tool, lipo_tool)
    for path in checked:
        print(f"CHECKED: {path}")
    for error in errors:
        print(f"FAIL: {error}", file=sys.stderr)

    if errors:
        print(
            f"Universal app check: FAILED ({len(errors)} issue(s), "
            f"{len(checked)} binary/binaries checked)"
        )
        return 1

    print(
        f"Universal app check: OK ({len(checked)} binary/binaries checked: arm64 + x86_64)"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
