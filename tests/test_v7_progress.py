"""Exercise v7 progress bits and counters that overlap different fields in v8."""

import subprocess
import tempfile
import unittest
from pathlib import Path

from save_data import DEFAULT_PATCHER, ROOT, pokemon_save_address, sign_game_data, symbols


class ProgressTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.layouts = {v: symbols(ROOT / f"resources/version{v}/version{v}.sym") for v in (7, 8, 11)}

    def setUp(self):
        self.data = bytearray((ROOT / "tests/verified-saves/MrKat-Save/v7/Polished Crystal.sav").read_bytes())

    def player(self, version, name):
        layout = self.layouts[version]
        return pokemon_save_address(layout, "sPlayerData") + layout[name][1] - layout["wPlayerData"][1]

    def patch(self, version=8, success=True):
        sign_game_data(self.data, self.layouts[7])
        with tempfile.TemporaryDirectory() as temp:
            src, dst = Path(temp) / "source.sav", Path(temp) / "target.sav"
            src.write_bytes(self.data)
            run = subprocess.run([DEFAULT_PATCHER, src, dst, str(version)], capture_output=True)
            self.assertEqual(run.returncode == 0, success, run.stderr)
            self.assertEqual(dst.exists(), success)
            if success:
                return dst.read_bytes()

    def test_misty_and_surge_have_independent_rewards(self):
        def flag(data, version, bit):
            return (data[self.player(version, "wEventFlags") + bit // 8] >> (bit % 8)) & 1

        for mask in range(4):
            for index, bit in enumerate((303, 304)):
                pos = self.player(7, "wEventFlags") + bit // 8
                self.data[pos] &= ~(1 << (bit % 8))
                self.data[pos] |= ((mask >> index) & 1) << (bit % 8)
            for version, first in ((8, 315), (11, 335)):
                result = self.patch(version)
                for index in range(2):
                    self.assertEqual(flag(result, version, first + index), (mask >> index) & 1)

    def test_type_chart_and_registered_shortcut(self):
        keys = self.player(7, "wKeyItems")
        # First and last valid bits, followed by two dirty padding bits.
        self.data[keys:keys + 4] = bytes((1, 0, 0, 0xe0))
        slot = pokemon_save_address(self.layouts[7], "wRegisteredItems")
        self.data[slot:slot + 4] = bytes((30, 0, 1, 0))
        for version, chart in ((8, 9), (11, 10)):
            result = self.patch(version)
            keys = self.player(version, "wKeyItems")
            slot = pokemon_save_address(self.layouts[version], "wRegisteredItems")
            self.assertEqual(result[keys:keys + 3], bytes((1, chart, 0)))
            self.assertEqual(result[slot:slot + 4], bytes((chart, 0, 1, 0)))

    def test_both_swarms_follow_their_maps(self):
        for name, pair in (("wYanmaMapGroup", (11, 3)), ("wDunsparceMapGroup", (3, 69))):
            start = self.player(7, name) if name.startswith("wYanma") else pokemon_save_address(self.layouts[7], name)
            self.data[start:start + 2] = bytes(pair)
        for version, route35, dark_cave in ((8, (4, 10), (3, 68)), (11, (39, 1), (3, 65))):
            result = self.patch(version)
            yanma = self.player(version, "wYanmaMapGroup")
            dunsparce = pokemon_save_address(self.layouts[version], "wDunsparceMapGroup")
            self.assertEqual(result[yanma:yanma + 2], bytes(route35))
            self.assertEqual(result[dunsparce:dunsparce + 2], bytes(dark_cave))

    def test_only_old_tree_flags_survive_and_new_wings_are_empty(self):
        start = self.player(7, "wFruitTreeFlags")
        end = self.player(7, "wHiddenGrottoContents")
        self.data[start:end] = b"\xff" * (end - start)
        celebi = self.player(7, "wCelebiEvent")
        self.data[celebi:celebi + 2] = b"\x01\xff"
        result = self.patch()
        trees = self.player(8, "wFruitTreeFlags")
        self.assertEqual(result[trees:trees + 6], b"\xff\xff\xff\xff\x07\x00")
        self.assertFalse(any(result[trees + 6:self.player(8, "wHiddenGrottoContents")]))
        celebi = self.player(8, "wCelebiEvent")
        self.assertFalse(any(result[self.player(8, "wWingAmounts"):celebi]))
        self.assertEqual(result[celebi:celebi + 2], b"\x01\x00")

    def test_sparse_phone_list_stays_inside_contact_flags(self):
        first = self.player(7, "wPhoneList")
        self.data[first:first + 30] = bytes(30)
        self.data[first:first + 4] = bytes((1, 0, 38, 255))
        self.data[first + 29] = 37
        result = self.patch()
        first = self.player(8, "wPhoneList")
        self.assertEqual(result[first:first + 6], bytes((1, 0, 0, 0, 0x10, 0)))

    def test_new_map_scenes_start_at_zero_between_existing_scenes(self):
        start = self.player(7, "wBattleFacilitySceneID")
        self.data[start:start + 5] = bytes((2, 0xff, 0xab, 1, 1))
        for version in (8, 11):
            result = self.patch(version)
            scenes = ("wBattleFacilitySceneID", "wRoute39RuggedRoadGateSceneID", "wRuggedRoadSouthSceneID",
                      "wSnowtopMountainOutsideSceneID", "wBattleTowerOutsideSceneID")
            self.assertEqual([result[self.player(version, name)] for name in scenes], [2, 0, 0, 0, 1])

    def test_journal_padding_is_not_progress(self):
        pos = self.player(7, "wPokemonJournals")
        self.data[pos:pos + 5] = b"\x81\x42\x24\x18\xff"
        for version in (8, 11):
            result = self.patch(version)
            start = self.player(version, "wPokemonJournals")
            self.assertEqual(result[start:start + 5], b"\x81\x42\x24\x18\x01")

    def test_grotto_contents_follow_the_day_and_location(self):
        start = self.player(7, "wHiddenGrottoContents")
        daily = self.player(7, "wDailyFlags4")
        self.data[start:start + 8] = bytes((1, 23, 2, 77, 3, 82, 4, 0xfe))
        self.data[start + 8:start + 10] = bytes((1, 123))  # unused row in v7
        for version in (8, 11):
            dest = self.player(version, "wHiddenGrottoContents")
            end = self.player(version, "wLastMapYCoord")
            self.data[daily] = 0
            self.assertEqual(self.patch(version)[dest:end], bytes(22 * 3))
            self.data[daily] = 1 << 5
            expected = bytearray(22 * 3)
            # Johto Ekans, Leaf Stone, hidden Sun Stone, and a looted Lake of Rage.
            expected[:9] = bytes((1, 23, 1, 2, 110, 0, 3, 116, 0))
            expected[15 * 3] = 4
            self.assertEqual(self.patch(version)[dest:end], expected)
            self.data[start + 6:start + 8] = bytes((1, 200))  # Girafarig
            expected[15 * 3:16 * 3] = bytes((1, 203, 0))
            self.assertEqual(self.patch(version)[dest:end], expected)
            self.data[start + 6:start + 8] = bytes((4, 0xfe))

    def test_tower_scratch_space_and_permanent_records(self):
        streaks = ("wBattleTowerCurStreak", "wBattleTowerTopStreak",
                   "wBattleFactoryCurStreak", "wBattleFactoryTopStreak", "wBattlePoints")
        for index, name in enumerate(streaks, 1):
            pos = self.player(7, name)
            self.data[pos:pos + 2] = bytes((index, 7 * index))
        old = pokemon_save_address(self.layouts[7], "sBattleTower")
        self.data[old:old + 35] = bytes(range(35))
        end = pokemon_save_address(self.layouts[8], "sBT_OTMonParty3") + 6
        self.data[end:end + 3] = b"end"
        for version in (8, 11):
            result = self.patch(version)
            first = pokemon_save_address(self.layouts[version], "sBattleTowerChallengeState")
            self.assertEqual(result[first:end], b"\0" + b"\xff" * (end - first - 1))
            self.assertEqual(result[end:end + 3], b"end")
            for index, name in enumerate(streaks, 1):
                pos = self.player(version, name)
                self.assertEqual(result[pos:pos + 2], bytes((index, 7 * index)))

    def test_counted_pockets_stop_before_the_next_field(self):
        for pocket in ("Items", "Medicine", "Balls", "Berries", "PCItems"):
            count = self.player(7, "wNum" + pocket)
            start = self.player(7, "w" + pocket)
            end = self.player(7, "w" + pocket + "End")
            capacity = (end - start - 1) // 2
            self.data[count] = capacity
            self.data[start:end] = bytes((1, 42)) * capacity + b"\xff"
            result = self.patch()
            output = self.player(8, "w" + pocket)
            self.assertEqual(result[output - 1], capacity)
            self.assertEqual(result[output + 1:output + 2 * capacity:2], bytes([42]) * capacity)
            self.assertEqual(result[output + 2 * capacity], 0xff)
            self.data[count] += 1
            self.patch(success=False)
            self.data[count] = capacity


if __name__ == "__main__":
    unittest.main()
