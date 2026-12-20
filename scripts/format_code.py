#!/usr/bin/env python3
"""Format or verify tracked project C/C++ and QML sources.

Generated/deployment outputs and third-party/vendor trees are excluded from
formatting only; this script never removes or untracks repository files.

Set CLANG_FORMAT and QMLFORMAT to explicit executable paths when they are not
available on PATH. Both tools are checked before any file is modified.
"""
from __future__ import annotations

import argparse
import difflib
import os
import pathlib
import shutil
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parents[1]
CPP_SUFFIXES = {".c", ".cc", ".cpp", ".cxx", ".h", ".hh", ".hpp", ".hxx"}
QML_SUFFIXES = {".qml"}
EXCLUDED_PARTS = {
    ".git", "build", "build-tests", "build-release",
    "deploy_linux", "deploy_windows", "deploy_mac",
    "sox_lib", "third_party", "third-party", "vendor",
}
EXCLUDED_PREFIXES = ("WavConverterLib/src/sox_lib/",)


def resolve_formatter(environment_variable: str, default_name: str) -> str | None:
    candidate = os.environ.get(environment_variable, default_name)
    executable = shutil.which(candidate)
    if executable:
        return executable

    print(
        f"Required formatter not found: {candidate!r} "
        f"(set {environment_variable} to its executable path or add it to PATH).",
        file=sys.stderr,
    )
    return None


def tracked_sources() -> tuple[list[pathlib.Path], list[pathlib.Path]]:
    result = subprocess.run(
        ["git", "ls-files", "-z"], cwd=ROOT, check=True, stdout=subprocess.PIPE
    )
    cpp: list[pathlib.Path] = []
    qml: list[pathlib.Path] = []
    for raw_path in result.stdout.decode("utf-8").split("\0"):
        if not raw_path:
            continue
        path = pathlib.PurePosixPath(raw_path)
        if any(part in EXCLUDED_PARTS for part in path.parts):
            continue
        if raw_path.startswith(EXCLUDED_PREFIXES):
            continue
        if path.suffix.lower() in CPP_SUFFIXES:
            cpp.append(ROOT / raw_path)
        elif path.suffix.lower() in QML_SUFFIXES:
            qml.append(ROOT / raw_path)
    return cpp, qml


def format_cpp(paths: list[pathlib.Path], formatter: str, write: bool) -> bool:
    ok = True
    for path in paths:
        command = [formatter, "--style=file"]
        command.extend(["-i"] if write else ["--dry-run", "--Werror"])
        result = subprocess.run(command + [str(path)], cwd=ROOT)
        if result.returncode:
            print(f"C++ formatting required or formatter failed: {path.relative_to(ROOT)}")
            formatted = subprocess.run(
                [formatter, "--style=file", str(path)], cwd=ROOT,
                stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True,
            )
            if formatted.returncode == 0:
                original = path.read_text(encoding="utf-8")
                sys.stdout.writelines(difflib.unified_diff(
                    original.splitlines(keepends=True),
                    formatted.stdout.splitlines(keepends=True),
                    fromfile=str(path.relative_to(ROOT)), tofile="clang-format output",
                ))
            ok = False
    return ok


def format_qml(paths: list[pathlib.Path], formatter: str, write: bool) -> bool:
    ok = True
    for path in paths:
        result = subprocess.run(
            [formatter, str(path)], cwd=ROOT, check=False,
            stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True,
        )
        if result.returncode:
            print(f"qmlformat failed for {path.relative_to(ROOT)}: {result.stderr.strip()}")
            ok = False
            continue
        if write:
            path.write_text(result.stdout, encoding="utf-8", newline="")
            continue
        original = path.read_text(encoding="utf-8")
        if result.stdout != original:
            print(f"QML formatting required: {path.relative_to(ROOT)}")
            sys.stdout.writelines(difflib.unified_diff(
                original.splitlines(keepends=True),
                result.stdout.splitlines(keepends=True),
                fromfile=str(path.relative_to(ROOT)), tofile="qmlformat output",
            ))
            ok = False
    return ok


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--check", action="store_true")
    mode.add_argument("--write", action="store_true")
    args = parser.parse_args()

    clang_format = resolve_formatter("CLANG_FORMAT", "clang-format")
    qmlformat = resolve_formatter("QMLFORMAT", "qmlformat")
    if clang_format is None or qmlformat is None:
        return 2

    cpp, qml = tracked_sources()
    print(f"Processing {len(cpp)} C/C++ source/header files and {len(qml)} QML files")
    cpp_ok = format_cpp(cpp, clang_format, args.write)
    qml_ok = format_qml(qml, qmlformat, args.write)
    ok = cpp_ok and qml_ok
    if not ok:
        return 1
    print("Formatting check passed." if args.check else "Formatting applied.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
