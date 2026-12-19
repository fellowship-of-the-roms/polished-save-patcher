"""Check what the ROM can recover after each supported upgrade."""

import subprocess
import tempfile
import unittest
from pathlib import Path

from save_data import DEFAULT_PATCHER, ROOT, pokemon_save_address, sign_game_data, symbols


def fixture(version):
    folder = ROOT / f"tests/verified-saves/MrKat-Save/v{version}"
    filename = "Polished Crystal.sav" if version == 7 else "patched_save.sav"
    return bytearray((folder / filename).read_bytes())


class RecoveryTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.layouts = {v: symbols(ROOT / f"resources/version{v}/version{v}.sym") for v in range(7, 12)}

    def patch(self, data, target):
        with tempfile.TemporaryDirectory() as directory:
            before, after = Path(directory) / "original.sav", Path(directory) / "converted.sav"
            before.write_bytes(data)
            subprocess.run([DEFAULT_PATCHER, before, after, str(target)], capture_output=True, check=True)
            self.assertEqual(before.read_bytes(), data)
            return after.read_bytes()

    def test_recovery_matches_final_primary_at_every_destination(self):
        for source in range(7, 11):
            data = fixture(source)
            old = self.layouts[source]
            # A stale backup can still have a valid checksum. A primary-only change
            # must make it into recovery even if the migrated fields were all zero.
            data[pokemon_save_address(old, "sBackupGameData")] ^= 0xff
            sign_game_data(data, old)
            for target in range(source + 1, 12):
                with self.subTest(source=source, target=target):
                    result = self.patch(data, target)
                    layout = self.layouts[target]
                    version = pokemon_save_address(layout, "sSaveVersion")
                    self.assertEqual(result[version:version + 2], target.to_bytes(2, "big"))
                    copies = []
                    for prefix in ("s", "sBackup"):
                        start = pokemon_save_address(layout, prefix + "GameData")
                        end = pokemon_save_address(layout, prefix + "GameDataEnd")
                        checksum = pokemon_save_address(layout, prefix + "Checksum")
                        copies.append(result[start:end])
                        stored = int.from_bytes(result[checksum:checksum + 2], "little")
                        self.assertEqual(stored, sum(copies[-1]) & 0xffff)
                    self.assertEqual(*copies)
                    self.assertEqual(result[0x8000:], data[0x8000:])  # emulator RTC trailer

    def test_v7_classic_and_review_in_both_options_headers(self):
        data = fixture(7)
        for block in ("sOptions", "sBackupOptions"):
            options = pokemon_save_address(self.layouts[7], block)
            data[options + 5] |= 0x20  # Nuzlocke becomes Affection
            data[options + 6] = 0xff
        for target in range(8, 12):
            result = self.patch(data, target)
            for block in ("sOptions", "sBackupOptions"):
                options = pokemon_save_address(self.layouts[target], block)
                self.assertEqual(result[options + 5], data[options + 5] & ~0x20)
                self.assertEqual(result[options + 6], 0x81)  # Classic = 1, review = bit 7

    def test_incomplete_sources_never_replace_an_output(self):
        for version in range(7, 11):
            layout = self.layouts[version]
            for field in ("sWritingBackup", "sCheckValue1", "wPartyCount", "sChecksum", "sBackupChecksum"):
                with self.subTest(version=version, field=field), tempfile.TemporaryDirectory() as directory:
                    data = fixture(version)
                    if field == "sCheckValue1":
                        data[pokemon_save_address(layout, "sBackupCheckValue2")] = 0
                        data[pokemon_save_address(layout, field)] = 0
                    elif field == "wPartyCount":
                        data[pokemon_save_address(layout, field)] = 7
                        sign_game_data(data, layout)
                    elif field == "sWritingBackup":
                        data[pokemon_save_address(layout, field)] = 1
                    else:
                        data[pokemon_save_address(layout, field)] ^= 1
                    before, after = Path(directory) / "before.sav", Path(directory) / "after.sav"
                    before.write_bytes(data)
                    after.write_bytes(b"previous result")
                    run = subprocess.run([DEFAULT_PATCHER, before, after, str(version + 1)], capture_output=True)
                    self.assertNotEqual(run.returncode, 0)
                    self.assertEqual(after.read_bytes(), b"previous result")

    def test_v9_reverses_each_delay_and_preserves_existing_ev_choices(self):
        for delay in range(4):
            for evs in (0, 1, 2):  # Disabled, Classic, Modern
                data = fixture(9)
                expected = {}
                for copy, prefix in enumerate(("s", "sBackup")):
                    pos = pokemon_save_address(self.layouts[9], prefix + "Options")
                    extra = pokemon_save_address(self.layouts[9], prefix + "Options3")
                    # Make copying one header into the other observable.
                    data[pos] = (0xa0 | delay) ^ (0xff if copy else 0)
                    data[pos + 6] = (0x1c if copy else 0x0c) | evs
                    data[extra] = copy
                    header = data[pos:pos + 7]
                    header[0] ^= 3
                    header[6] = (header[6] & ~4) | 0x80  # No Exp off, review on
                    expected[pos] = header
                    expected[extra] = data[extra:extra + 1]
                with self.subTest(delay=delay, evs=evs):
                    result = self.patch(data, 10)
                    for start, values in expected.items():
                        self.assertEqual(result[start:start + len(values)], values)


if __name__ == "__main__":
    unittest.main()
