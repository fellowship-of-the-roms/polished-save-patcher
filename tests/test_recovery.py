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

    def map_field(self, version, name):
        layout = self.layouts[version]
        return pokemon_save_address(layout, "sMapData") + layout[name][1] - layout["wCurMapData"][1]

    def player_field(self, version, name):
        layout = self.layouts[version]
        return pokemon_save_address(layout, "sPlayerData") + layout[name][1] - layout["wPlayerData"][1]

    def test_alphabetical_dex_does_not_select_the_locked_unown_page(self):
        for version in range(7, 11):
            data = fixture(version)
            data[self.player_field(version, "wStatusFlags")] &= ~2  # Unown mode locked
            field = "wLastDexMode" if version == 7 else "wPokedexMode"
            for old, expected in ((0, 0), (1, 1), (2, 1)):
                data[self.player_field(version, field)] = old
                sign_game_data(data, self.layouts[version])
                for target in range(version + 1, 12):
                    with self.subTest(version=version, mode=old, target=target):
                        result = self.patch(data, target)
                        self.assertEqual(result[self.player_field(target, "wPokedexMode")], expected)
                        self.assertFalse(result[self.player_field(target, "wStatusFlags")] & 2)

    def test_bill_remains_available_until_eevee_is_received(self):
        # v7 hid Bill in both places before the discontinued Ecruteak entrance scene.
        # The same pair of flags can survive a previous upgrade into versions 8–10.
        def events(version):
            never_met, hidden = {7: (1698, 1699), 8: (1718, 1719), 9: (1718, 1719),
                                 10: (1770, 1771), 11: (1770, 1771)}[version]
            return never_met, hidden, 84  # EVENT_GOT_EEVEE

        for version in range(7, 11):
            for before, expected in [((1, 1, 0), (1, 0, 0)), ((1, 0, 0), (1, 0, 0)),
                                     ((0, 1, 1), (0, 1, 1)), ((1, 1, 1), (1, 1, 1))]:
                data = fixture(version)
                start = self.player_field(version, "wEventFlags")
                for bit, value in zip(events(version), before):
                    pos = start + bit // 8
                    data[pos] = (data[pos] & ~(1 << (bit % 8))) | (value << (bit % 8))
                if version == 7:
                    data[self.player_field(7, "wEcruteakPokecenter1FSceneID")] = int(before != (1, 1, 0))
                sign_game_data(data, self.layouts[version])
                for target in range(version + 1, 12):
                    with self.subTest(version=version, target=target, before=before):
                        result = self.patch(data, target)
                        dest = self.player_field(target, "wEventFlags")
                        actual = tuple(result[dest + bit // 8] >> (bit % 8) & 1 for bit in events(target))
                        self.assertEqual(actual, expected)

    def test_only_shamouti_changes_the_v7_cached_view(self):
        # Visible at (1, 3), including the two v7 changeblock overrides and the stair.
        old = bytes.fromhex("000000000000 0000304a3233 000034353637 000001010101 00003c010145")
        new = bytes.fromhex("000000000000 000020212223 000024252627 000001010101 00002c010144")
        data = fixture(7)
        pos = self.map_field(7, "wScreenSave")
        data[pos:pos + len(old)] = old
        stairs = self.map_field(7, "wBackupWarpNumber")
        for group, number, expected in ((31, 8, new), (7, 7, old)):
            data[stairs:stairs + 3] = bytes((3, group, number))
            sign_game_data(data, self.layouts[7])
            for version in (8, 9, 10, 11):
                result = self.patch(data, version)
                start = self.map_field(version, "wScreenSave")
                self.assertEqual(result[start:start + len(expected)], expected)

    def test_historical_stairs_and_non_centers(self):
        # Route 10 and Viridian formerly sent valid saves to the fallback.
        # The neighboring Power Plant and Route 2 house must fail that check.
        goldenrod = (4, 11, 24)
        cases = (((7, 7), (3, 7, 7), (3, 7, 7)),
                 ((23, 10), (3, 23, 10), (3, 23, 9)),
                 ((11, 24), goldenrod, goldenrod),
                 ((7, 8), goldenrod, goldenrod),
                 ((23, 11), goldenrod, goldenrod))
        for version in (7, 8, 9):
            data = fixture(version)
            layout = self.layouts[version]
            badges = self.player_field(version, "wJohtoBadges")
            data[badges] |= 1 << 2
            for previous, expected, latest in cases:
                stairs = self.map_field(version, "wBackupWarpNumber")
                data[stairs:stairs + 3] = bytes((0xff, *previous))
                sign_game_data(data, layout)
                for target in (version + 1, 11):
                    with self.subTest(version=version, previous=previous, target=target):
                        result = self.patch(data, target)
                        dest = self.map_field(target, "wBackupWarpNumber")
                        self.assertEqual(tuple(result[dest:dest + 3]), latest if target == 11 else expected)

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
