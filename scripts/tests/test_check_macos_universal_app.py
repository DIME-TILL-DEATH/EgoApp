"""Tests for check_macos_universal_app.py; no macOS toolchain is required."""
from __future__ import annotations

import pathlib
import subprocess
import tempfile
import unittest
from unittest.mock import patch

from scripts.check_macos_universal_app import inspect_app, is_binary_description


class UniversalAppCheckTests(unittest.TestCase):
    def setUp(self) -> None:
        self.temp_dir = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp_dir.cleanup)
        self.app = pathlib.Path(self.temp_dir.name) / "EgoGIG.app"
        self.binary = self.app / "Contents" / "MacOS" / "EgoGIG"
        self.binary.parent.mkdir(parents=True)
        self.binary.write_bytes(b"fixture")

    def run_inspection(
        self,
        architectures: str,
        *,
        file_description: str = "Mach-O 64-bit executable arm64",
    ) -> tuple[list[str], list[str]]:
        def run(command: list[str], **_kwargs: object) -> subprocess.CompletedProcess[str]:
            if command[0] == "file":
                return subprocess.CompletedProcess(command, 0, file_description, "")
            return subprocess.CompletedProcess(command, 0, architectures, "")

        with patch("scripts.check_macos_universal_app.subprocess.run", side_effect=run):
            return inspect_app(self.app, "file", "lipo")

    def test_accepts_universal_binary(self) -> None:
        checked, errors = self.run_inspection("arm64 x86_64")
        self.assertEqual(len(checked), 1)
        self.assertEqual(errors, [])

    def test_rejects_arm64_only_binary(self) -> None:
        checked, errors = self.run_inspection("arm64")
        self.assertEqual(len(checked), 1)
        self.assertEqual(len(errors), 1)
        self.assertIn("missing architecture(s): x86_64", errors[0])

    def test_rejects_x86_64_only_binary(self) -> None:
        _, errors = self.run_inspection("x86_64")
        self.assertIn("missing architecture(s): arm64", errors[0])

    def test_ignores_non_macho_resources(self) -> None:
        checked, errors = self.run_inspection(
            "", file_description="PNG image data, 32 x 32, 8-bit/color RGBA"
        )
        self.assertEqual(checked, [])
        self.assertTrue(any("No Mach-O binaries" in error for error in errors))

    def test_checks_static_archives(self) -> None:
        self.assertTrue(
            is_binary_description("current ar archive", pathlib.Path("libExample.a"))
        )

    def test_rejects_invalid_bundle_path(self) -> None:
        checked, errors = inspect_app(self.binary, "file", "lipo")
        self.assertEqual(checked, [])
        self.assertIn("Not a macOS .app bundle", errors[0])

    def test_reports_lipo_failure(self) -> None:
        def run(command: list[str], **_kwargs: object) -> subprocess.CompletedProcess[str]:
            if command[0] == "file":
                return subprocess.CompletedProcess(
                    command, 0, "Mach-O 64-bit executable arm64", ""
                )
            return subprocess.CompletedProcess(command, 1, "", "not an object file")

        with patch("scripts.check_macos_universal_app.subprocess.run", side_effect=run):
            _, errors = inspect_app(self.app, "file", "lipo")
        self.assertIn("lipo failed: not an object file", errors[0])


if __name__ == "__main__":
    unittest.main()
