"""Verify the command line reports a failure unless a full save was written."""

import os
import subprocess
import tempfile
import unittest
from pathlib import Path

from save_data import DEFAULT_PATCHER, ROOT


class CommandLineTests(unittest.TestCase):
    def setUp(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.folder = Path(directory.name)
        self.original = (ROOT / "tests/verified-saves/MrKat-Save/v10/patched_save.sav").read_bytes()
        self.src, self.dst = self.folder / "input.sav", self.folder / "output.sav"
        self.src.write_bytes(self.original)

    def reject(self, *args):
        result = subprocess.run([DEFAULT_PATCHER, *args], capture_output=True)
        self.assertNotEqual(result.returncode, 0)
        self.assertNotIn(b"File saved successfully!", result.stdout + result.stderr)

    def test_bad_arguments_and_inputs_leave_destination_untouched(self):
        self.dst.write_bytes(b"previous output")
        for args in (("11junk",), ("11.0",), ("11", "extra"), ("",), ("99999999999",)):
            self.reject(self.src, self.dst, *args)
        for src in (self.folder / "missing", self.folder):
            self.reject(src, self.dst)
        self.src.write_bytes(self.original[:32767])
        self.reject(self.src, self.dst)
        self.assertEqual(self.dst.read_bytes(), b"previous output")

    def test_in_place_writes_and_aliases_are_rejected(self):
        self.reject(self.src, self.src)
        os.link(self.src, self.dst)
        self.reject(self.src, self.dst)
        self.assertEqual(self.src.read_bytes(), self.original)

    def test_output_errors_are_reported(self):
        self.reject(self.src, self.folder)
        self.reject(self.src, self.folder / "missing" / self.dst.name)
        if Path("/dev/full").is_char_device():
            self.reject(self.src, "/dev/full")
        self.assertEqual(self.src.read_bytes(), self.original)

    def test_default_target_and_explicit_target_are_identical(self):
        other = self.folder / "output with spaces.srm"
        subprocess.run([DEFAULT_PATCHER, self.src, self.dst], capture_output=True, check=True)
        subprocess.run([DEFAULT_PATCHER, self.src, other, "11"], capture_output=True, check=True)
        self.assertEqual(self.dst.read_bytes(), other.read_bytes())
        self.assertEqual(self.src.read_bytes(), self.original)


if __name__ == "__main__":
    unittest.main()
