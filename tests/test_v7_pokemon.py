"""Check which v7 Pokémon records establish form history and native catches."""

import subprocess
import tempfile
import unittest
from pathlib import Path

from save_data import BOX_MON_SIZE, DEFAULT_PATCHER, ROOT, pokemon_save_address, sign_box, sign_game_data, symbols


RAIKOU, ENTEI, LUGIA = 243, 244, 249
SUDOWOODO_V7, SUDOWOODO = 183, 185
UNOWN_V7, UNOWN_A, UNOWN_B, UNOWN_H, UNOWN_QUESTION = 198, 201, 0x124, 0x12a, 0x13e
MAGIKARP = 129
EGG = 1 << 6
ALWAYS_OT = 1 << 4
PLAYER_ID = b"\x12\x34"
PLAYER = b"\x80\x7f\x81\x53"  # A B@


class PokemonTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.layouts = {v: symbols(ROOT / f"resources/version{v}/version{v}.sym") for v in (7, 8, 11)}

    def pos(self, name, version=7):
        layout = self.layouts[version]
        for section in ("PlayerData", "Options"):
            if name.startswith("w") and layout["w" + section][1] <= layout[name][1] < layout["w" + section + "End"][1]:
                return pokemon_save_address(layout, "s" + section) + layout[name][1] - layout["w" + section][1]
        return pokemon_save_address(layout, name)

    def put(self, name, value):
        start = self.pos(name)
        self.data[start:start + len(value)] = value

    def setUp(self):
        self.data = bytearray((ROOT / "tests/verified-saves/MrKat-Save/v7/Polished Crystal.sav").read_bytes())
        self.put("sBackupNewBox1", bytes(self.pos("sNewBoxEnd") - self.pos("sNewBox1")))
        for start, end in (("sNewBox1", "sNewBoxEnd"), ("sHallOfFame", "sHallOfFameEnd"),
                           ("wPokedexCaught", "wDayCareMan")):
            self.put(start, bytes(self.pos(end) - self.pos(start)))
        for name in ("wDayCareMan", "wDayCareLady", "wInitialOptions"):
            self.put(name, b"\0")
        self.put("wPlayerID", PLAYER_ID)
        self.put("wPlayerName", PLAYER)
        self.put("wPartyCount", b"\x01")
        self.put("wPartyMon1", b"\x01")
        self.put("wPartyMon1Form", b"\x01")

    def patch(self, version=8):
        sign_game_data(self.data, self.layouts[7])
        with tempfile.TemporaryDirectory() as temp:
            src, dst = Path(temp) / "source.sav", Path(temp) / "target.sav"
            src.write_bytes(self.data)
            subprocess.run([DEFAULT_PATCHER, src, dst, str(version)], capture_output=True, check=True)
            return dst.read_bytes()

    def dex(self, data, name, version=8):
        start, end = self.pos("wPokedex" + name, version), self.pos("wEndPokedex" + name, version)
        bits = int.from_bytes(data[start:end], "little")
        return {bit + 1 for bit in range((end - start) * 8) if bits & (1 << bit)}

    def native(self, data, version=8):
        return tuple(data[self.pos(name, version)] for name in ("wPlayerCaught", "wPlayerCaught2"))

    def test_party_and_daycare_require_occupied_non_egg_slots(self):
        for name, species in (("wPartyMon1", RAIKOU), ("wPartyMon2", ENTEI), ("wBreedMon1", SUDOWOODO_V7),
                              ("wBreedMon2", LUGIA), ("wContestMon", ENTEI)):
            self.put(name, bytes([species]))
            self.data[self.pos(name) + 21] = 1
        for name in ("wPartyMon1", "wBreedMon1", "wBreedMon2"):
            self.put(name + "ID", PLAYER_ID)
            self.put(name + "OT", PLAYER)
        self.put("wDayCareMan", b"\x01")
        self.put("wDayCareLady", b"\x80")
        for version in (8, 11):
            result = self.patch(version)
            self.assertEqual(self.dex(result, "Caught", version), {RAIKOU, SUDOWOODO})
            self.assertEqual(self.native(result, version), (1 << 2, 1 << 3))
        self.put("wPartyMon1Form", bytes([EGG | 1]))
        self.put("wDayCareMan", b"\0")
        self.put("wDayCareLady", b"\x01")
        result = self.patch()
        self.assertEqual(self.dex(result, "Seen"), {LUGIA})
        self.assertEqual(self.native(result), (1 << 1, 0))

    def test_native_catches_require_matching_id_and_ot_unless_always_ot(self):
        self.put("wPartyMon1", bytes([RAIKOU]))
        for trainer_id, ot in ((PLAYER_ID, b"\x80\x53"), (b"\x12\x35", PLAYER)):
            self.put("wPartyMon1ID", trainer_id)
            self.put("wPartyMon1OT", ot)
            self.put("wInitialOptions", b"\0")
            result = self.patch()
            self.assertIn(RAIKOU, self.dex(result, "Caught"))
            self.assertEqual(self.native(result), (0, 0))
            self.put("wInitialOptions", bytes([ALWAYS_OT]))
            self.assertEqual(self.native(self.patch()), (1 << 2, 0))

    def test_last_box_slot_second_bank_and_released_record(self):
        entry, slot = 167, 19
        mon = bytearray(BOX_MON_SIZE)
        mon[0], mon[21] = SUDOWOODO_V7, 1
        mon[6:8] = PLAYER_ID
        mon[42:46] = b"\x00\x7a\x01\x7b"  # compressed A B@
        start = self.pos("sBoxMons2") + (entry - 1) * BOX_MON_SIZE
        self.data[start:start + BOX_MON_SIZE] = sign_box(mon)
        # Unsaved PC edits are discarded on Continue.
        box = self.pos("sNewBox16")
        self.data[box + slot] = entry
        self.data[box + 20 + slot // 8] = 1 << (slot % 8)
        released = self.patch()
        self.assertEqual(self.native(released), (0, 0))
        self.assertNotIn(SUDOWOODO, self.dex(released, "Caught"))
        # A released entry remains recoverable, with converted species and checksum.
        dest = self.pos("sBoxMons2A", 8) + (entry - 1) * BOX_MON_SIZE
        mon[0] = SUDOWOODO
        self.assertEqual(released[dest:dest + BOX_MON_SIZE], sign_box(mon))
        self.data[box + slot] = 0
        box = self.pos("sBackupNewBox16")
        self.data[box + slot] = entry
        self.data[box + 20 + slot // 8] = 1 << (slot % 8)
        result = self.patch()
        self.assertEqual(self.native(result), (0, 1 << 3))
        self.assertIn(SUDOWOODO, self.dex(result, "Caught"))
        # The PC rejects either an incorrect sum or a set padding bit. Neither
        # may establish dex progress or be rewritten into a usable record.
        for offset, damage in ((10, 1), (BOX_MON_SIZE - 1, 0x80)):
            with self.subTest(offset=offset):
                self.data[start + offset] ^= damage
                result = self.patch()
                self.assertEqual(self.native(result), (0, 0))
                self.assertNotIn(SUDOWOODO, self.dex(result, "Caught"))
                self.assertEqual(result[dest:dest + BOX_MON_SIZE], self.data[start:start + BOX_MON_SIZE])
                self.data[start + offset] ^= damage

    def test_new_box_defaults_preserve_custom_boxes(self):
        custom = b"\x80\x81\x82\x53"
        for prefix in ("sNewBox", "sBackupNewBox"):
            self.put(prefix + "16Name", custom)
            self.put(prefix + "16Theme", b"\x17")  # v7 Grass
        for version in (8, 11):
            result = self.patch(version)
            for prefix in ("sNewBox", "sBackupNewBox"):
                start = self.pos(prefix + "16Name", version)
                self.assertEqual(result[start:start + len(custom)], custom)
                self.assertEqual(result[self.pos(prefix + "16Theme", version)], 0x1a)
                for box, theme in enumerate((0x17, 0x20, 7, 8), 17):
                    start = self.pos(prefix + str(box), version)
                    self.assertEqual(result[start:start + 23], bytes(23))
                    name = bytes((0x81, 0xae, 0xb7, 0x7f, 0xe0 + box // 10, 0xe0 + box % 10, 0x53))
                    self.assertEqual(result[start + 23:start + 30], name)
                    self.assertEqual(result[start + 32], theme)

    def test_first_sightings_and_ordered_unown_list(self):
        for name, species in (("wPokedexCaught", UNOWN_V7), ("wPokedexSeen", UNOWN_V7), ("wPokedexSeen", MAGIKARP)):
            self.data[self.pos(name) + (species - 1) // 8] |= 1 << ((species - 1) % 8)
        self.put("wUnownDex", bytes((2, 28, 0, 1)))
        self.put("wFirstUnownSeen", bytes([8]))
        self.put("wFirstMagikarpSeen", bytes([15]))  # Saucy
        for version, saucy in ((8, 0x15a), (11, 0x15b)):
            result = self.patch(version)
            caught = {1, UNOWN_B, UNOWN_QUESTION}
            self.assertEqual(self.dex(result, "Caught", version), caught)
            self.assertEqual(self.dex(result, "Seen", version), caught | {UNOWN_H, saucy})
        self.put("wUnownDex", bytes([0]))
        self.put("wFirstUnownSeen", bytes([0]))
        self.assertIn(UNOWN_A, self.dex(self.patch(), "Caught"))

    def test_event_location_is_distinct_from_a_removed_landmark(self):
        mon = bytearray(BOX_MON_SIZE)
        mon[0], mon[21], mon[27] = RAIKOU, 1, 0xff
        self.put("sBoxMons1", sign_box(mon))
        self.put("wBreedMon1", bytes([RAIKOU]))
        self.put("wBreedMon2", bytes([ENTEI]))
        self.put("wPartyMon1CaughtLocation", b"\xff")  # LANDMARK_EVENT
        self.put("wBreedMon1CaughtLocation", b"\x61")  # Celadon Outskirts was removed
        self.put("wBreedMon2CaughtLocation", b"\x5f")  # Celadon City moved to 0x61
        for version in (8, 11):
            result = self.patch(version)
            self.assertEqual(result[self.pos("wPartyMon1CaughtLocation", version)], 0xff)
            self.assertEqual(result[self.pos("sBoxMons1AMon1CaughtLocation", version)], 0xff)
            self.assertEqual(result[self.pos("wBreedMon1CaughtLocation", version)], 0)
            self.assertEqual(result[self.pos("wBreedMon2CaughtLocation", version)], 0x61)

    def test_roamer_status_and_hall_of_fame_terminator(self):
        self.put("wRoamMon1", bytes((RAIKOU, 40, 11, 3, 60, 1, 2, 3, 4, 0, 0x40)))
        self.put("sHallOfFame", bytes((1, SUDOWOODO_V7, 0, 0, 0, 0x80)))
        self.put("sHallOfFame01Mon2", b"\xff")
        self.put("sHallOfFame01Mon3", bytes([ENTEI]))
        for version, route in ((8, (4, 10)), (11, (39, 1))):
            result = self.patch(version)
            roamer = self.pos("wRoamMon1", version)
            self.assertEqual(result[roamer:roamer + 11], bytes((RAIKOU, 40, *route, 60, 1, 2, 3, 4, 1, 0x40)))
            team = self.pos("sHallOfFame", version)
            self.assertEqual(result[team:team + 6], bytes((1, SUDOWOODO, 0, 0, 0, 0x81)))
            self.assertEqual(self.dex(result, "Caught", version), {1, SUDOWOODO})
            self.assertEqual(self.native(result, version), (0, 0))


if __name__ == "__main__":
    unittest.main()
