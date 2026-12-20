#!/usr/bin/env python3
"""Behavioral/save-integrity regression tests for the v3.3.0 migration.

Uses real v10 saves plus controlled boundary cases. Expected values are checked
independently of the C++ patch, including all stored Pokemon formats and maps.
Run after building the CLI: python3 tests/test_version11.py [patcher-path]
"""

import re
import sys
import unittest
from itertools import product
from pathlib import Path
from typing import NamedTuple

from save_data import (BOX_MON_SIZE, DEFAULT_PATCHER, ROOT, address, box_checksum, convert,
                       convert_with_log, fixture, layout_for, sign_box, sign_game_data)


PATCHER = DEFAULT_PATCHER
if __name__ == "__main__" and len(sys.argv) > 1:
    PATCHER = Path(sys.argv.pop(1)).resolve()


SYM = layout_for(11)


def saved(name):
    return address(SYM, name)


def getflag(data, start, index):
    return bool(data[start + index // 8] & (1 << (index % 8)))


def setflag(data, start, index, value=True):
    mask = 1 << (index % 8)
    data[start + index // 8] = (data[start + index // 8] & ~mask) | (mask if value else 0)


def checksum_save(data):
    sign_game_data(data, SYM)


class Fossil(NamedTuple):
    item: int
    pickup: int
    caught: int
    name: str
    location: str


HELIX = Fossil(0xf2, 1936, 137, "Helix Fossil", "Mt. Moon B2F")
DOME = Fossil(0xf3, 1937, 139, "Dome Fossil", "Mt. Moon B2F")
AMBER = Fossil(0xf4, 123, 141, "Old Amber", "Pewter City")
FOSSILS = (HELIX, DOME, AMBER)


class FossilTests(unittest.TestCase):
    def setUp(self):
        self.data = fixture(10)
        self.events = saved("wEventFlags")
        self.caught = saved("wPokedexCaught")
        for fossil in FOSSILS:
            setflag(self.data, self.events, fossil.pickup)
            setflag(self.data, self.caught, fossil.caught, False)
            setflag(self.data, saved("wPokedexSeen"), fossil.caught)
        for pocket in ("Items", "PCItems"):
            self.data[saved("wNum" + pocket)] = 0
            self.data[saved("w" + pocket)] = 0xff
        self.data[saved("wPartyCount")] = 1
        self.data[saved("wPartyMon1Item")] = 0
        for name in ("wDayCareMan", "wDayCareLady"):
            self.data[saved(name)] = 0
        size = saved("sNewBoxEnd") - saved("sNewBox1")
        for name in ("sNewBox1", "sBackupNewBox1"):
            start = saved(name)
            self.data[start:start + size] = bytes(size)

    def check_recovery(self, *expected):
        checksum_save(self.data)
        result, log = convert_with_log(self.data, 11, PATCHER)
        for fossil in FOSSILS:
            claimed = getflag(self.data, self.events, fossil.pickup)
            self.assertEqual(getflag(result, self.events, fossil.pickup),
                             claimed and fossil not in expected, fossil.name)
            self.assertEqual(getflag(result, self.caught, fossil.caught), getflag(self.data, self.caught, fossil.caught))
            lines = [line for line in log.splitlines() if fossil.name in line]
            self.assertEqual(len(lines), int(fossil in expected), log)
            if lines:
                self.assertIn(fossil.location, lines[0])
        return result

    def test_only_reopen_lost_pickups_even_with_room_and_seen_entries(self):
        result = self.check_recovery(*FOSSILS)
        # Reopening all three must be identical to never having picked them up.
        for fossil in FOSSILS:
            setflag(self.data, self.events, fossil.pickup, False)
        self.assertEqual(result, self.check_recovery())

    def test_independent_claim_catch_and_ownership_checks(self):
        for fossil in FOSSILS:
            for claimed, caught, owned in product((False, True), repeat=3):
                with self.subTest(fossil=fossil.name, claimed=claimed, caught=caught, owned=owned):
                    for other in FOSSILS:
                        setflag(self.data, self.events, other.pickup, other != fossil or claimed)
                        setflag(self.data, self.caught, other.caught, other == fossil and caught)
                    self.data[saved("wPartyMon1Item")] = fossil.item if owned else 0
                    lost = claimed and not caught and not owned
                    self.check_recovery(*(f for f in FOSSILS if f != fossil or lost))

    def test_counted_items_and_last_slots_of_full_pockets(self):
        for pocket, item in (("Items", HELIX.item), ("PCItems", DOME.item)):
            start = saved("w" + pocket)
            end = saved("w" + pocket + "End") - 1
            count = (end - start) // 2
            self.data[saved("wNum" + pocket)] = count
            self.data[start:end] = bytes((1, 1)) * count
            self.data[end - 2:end + 1] = bytes((item, 1, 0xff))
        self.check_recovery(AMBER)
        self.data[saved("wNumItems")] -= 1  # stale pair beyond the count
        self.data[saved("wPCItemsEnd") - 2] = 0  # no remaining quantity
        self.check_recovery(*FOSSILS)
        self.data[saved("wNumItems")] = 0xff
        self.data[saved("wItems")] = 0xff  # early terminator
        self.data[saved("wNumPCItems")] = 0xff
        # Without a terminator, a phantom stack would cross the pocket boundary.
        end = saved("wPCItemsEnd")
        self.data[end - 1:end + 1] = bytes((AMBER.item, 1))
        self.check_recovery(*FOSSILS)

    def test_party_and_day_care_only_count_occupied_slots(self):
        for mon, item in (("wPartyMon6", HELIX.item), ("wBreedMon1", DOME.item), ("wBreedMon2", AMBER.item)):
            self.data[saved(mon)] = 25
            self.data[saved(mon + "Form")] = 1
            self.data[saved(mon + "Item")] = item
        self.data[saved("wDayCareMan")] = self.data[saved("wDayCareLady")] = 0x80
        self.check_recovery(*FOSSILS)
        self.data[saved("wPartyCount")] = 6
        self.data[saved("wDayCareLady")] |= 1
        self.check_recovery(DOME)
        self.data[saved("wDayCareMan")] |= 1
        self.check_recovery()

    def test_empty_and_egg_records_cannot_hold_items(self):
        self.data[saved("wPartyMon1Item")] = HELIX.item
        for species, form in ((0, 1), (0xff, 1), (25, 0x41)):
            with self.subTest(species=species, form=form):
                self.data[saved("wPartyMon1")] = species
                self.data[saved("wPartyMon1Form")] = form
                self.check_recovery(*FOSSILS)

    def test_saved_box_references_both_banks_and_all_regions(self):
        # Entry numbers are one-based across A, B and C. The last slot's bank
        # bit is in a different byte from the first sixteen.
        for bank in (1, 2):
            for region, first, last, fossil in (("A", 1, 167, HELIX), ("B", 168, 195, DOME), ("C", 196, 207, AMBER)):
                for index in (first, last):
                    with self.subTest(bank=bank, index=index):
                        start = saved(f"sBoxMons{bank}{region}Mons") + (index - first) * BOX_MON_SIZE
                        mon = bytearray(BOX_MON_SIZE)
                        mon[0], mon[1], mon[21] = 25, fossil.item, 1
                        self.data[start:start + BOX_MON_SIZE] = sign_box(mon)
                        self.data[saved("sBackupNewBox20Entries") + 19] = index
                        setflag(self.data, saved("sBackupNewBox20Banks"), 19, bank == 2)
                        self.check_recovery(*(f for f in FOSSILS if f != fossil))
                        self.data[start:start + BOX_MON_SIZE] = bytes(BOX_MON_SIZE)

    def test_ignored_box_records(self):
        start = saved("sBoxMons1AMons")
        mon = bytearray(BOX_MON_SIZE)
        mon[0], mon[1], mon[21] = 25, HELIX.item, 1
        self.data[start:start + BOX_MON_SIZE] = sign_box(mon)
        self.data[saved("sNewBox1Entries")] = 1  # unsaved working directory
        saved_slot = saved("sBackupNewBox1Entries")
        for index in (0, 208, 255):
            self.data[saved_slot] = index
            self.check_recovery(*FOSSILS)
        self.data[saved_slot] = 1
        setflag(self.data, saved("sBackupNewBox1Banks"), 0)
        self.check_recovery(*FOSSILS)
        setflag(self.data, saved("sBackupNewBox1Banks"), 0, False)
        self.data[start + 2] ^= 1  # stale checksum
        self.check_recovery(*FOSSILS)


class Version11Tests(unittest.TestCase):
    def test_story_scene_insertions(self):
        # These bytes did not move, but new scenes changed their meaning.
        # Sweep even invalid values so the migration cannot reset other progress.
        for before in range(256):
            source = self.base()
            source[saved("wBurnedTower1FSceneID")] = before
            source[saved("wOlivineCitySceneID")] = before
            scene_names = [name for name in SYM if name.startswith("w") and name.endswith("SceneID")
                           and SYM[name][0] == SYM["wPlayerData"][0]
                           and SYM["wPlayerData"][1] <= SYM[name][1] < SYM["wPlayerDataEnd"][1]
                           and name not in ("wBurnedTower1FSceneID", "wOlivineCitySceneID", "wPokecenter2FSceneID",
                                            "wSeagallopFerryGatesSceneID", "wCableCarGatesSceneID")]
            for index, name in enumerate(scene_names):
                source[saved(name)] = index % 9
            checksum_save(source)
            output = self.patch(source)
            self.assertEqual(output[saved("wBurnedTower1FSceneID")],
                             before + 1 if before in (1, 2) else before)
            self.assertEqual(output[saved("wOlivineCitySceneID")], 2 if before == 1 else before)
            for name in scene_names:
                self.assertEqual(output[saved(name)], source[saved(name)], name)

    def test_eusine_milestones(self):
        events = saved("wEventFlags")
        for mask in range(256):
            beasts, league, wing, suicune, hidden, native = (
                mask & 7, mask & 8, mask & 16, mask & 32, mask & 64, mask & 128)
            for doll, fought in ((False, False), (True, False), (False, True)):
                data = self.base()
                data[saved("wPlayerCaught")] = beasts << 2 | bool(native)
                for bit, value in ((73, league), (589, doll), (671, fought), (717, suicune),
                                   (718, wing), (2154, mask & 1), (2156, hidden),
                                   (2291, mask & 1), (2292, mask & 2), (2293, mask & 4)):
                    setflag(data, events, bit, value)
                checksum_save(data)
                result = self.patch(data)
                if doll:
                    expected = (1, 1, 1, 1, 1)
                elif native or fought:
                    expected = (1, 1, 0, 0, 1)
                elif suicune and hidden and (wing or league and beasts == 7):
                    expected = (1, 0, 0, 1, 1)
                else:
                    expected = (0, 0, 0, 1, not suicune)
                self.assertEqual(tuple(getflag(result, events, i) for i in
                                       (2291, 2292, 2293, 2154, 2156)), expected)
                for bit in (73, 589, 671, 717, 718, 1854, 2143, 2146):
                    self.assertEqual(getflag(result, events, bit), getflag(data, events, bit))
                self.assertEqual(result[saved("wPlayerCaught")], data[saved("wPlayerCaught")])

    def test_saved_layout_matches_version10(self):
        old = layout_for(10)
        aliases = {
            "wUndergroundSwitchPositions": "wFollowInSync",
            "wSeagallopFerryNavelGateSceneID": "wSeagallopFerryGatesSceneID",
            "wSeagallopFerryShamoutiGateSceneID": "wCableCarGatesSceneID",
            "wFarawayIslandSceneID": "wFarawayIslandSouthSceneID",
            "wUndergroundPathSwitchRoomEntrancesSceneID": "wGoldenrodUndergroundSwitchRoomSceneID",
        }
        for name, (bank, address) in old.items():
            if name.startswith("s") and 0xa000 <= address < 0xc000:
                self.assertEqual(SYM[name], (bank, address), name)
            for first, last in (("wOptions3", "wOptionsEnd"), ("wPlayerData", "wPlayerDataEnd"), ("wCurMapData", "wCurMapDataEnd"),
                                ("wPokemonData", "wPokemonDataEnd")):
                if bank == old[first][0] and old[first][1] <= address <= old[last][1]:
                    if old["wMapObjects"][1] <= address <= old["wMapObjectsEnd"][1] and name != "wObjectMasks":
                        # Every object loses its separate type byte. Padding absorbs all 21 bytes.
                        if name == "wMapObjectsEnd":
                            self.assertEqual(SYM[name][1], address - 21)
                        else:
                            slot, field = divmod(address - old["wMapObjects"][1], 14)
                            self.assertEqual(SYM[name][1], address - slot - int(field >= 8), name)
                        continue
                    if name == "wSeagallopFerryVermilionGateSceneID":
                        self.assertEqual(address, SYM["wCableCarGatesSceneID"][1] + 1)
                        continue
                    destination = aliases.get(name, name)
                    self.assertEqual(address - old[first][1], SYM[destination][1] - SYM[first][1], name)

    def base(self):
        return fixture(10)

    def patch(self, data, target="11", success=True):
        return convert(data, target, PATCHER, success=success)

    def test_all_existing_versions_chain_to_11(self):
        for player in (ROOT / "tests/verified-saves").iterdir():
            expected = self.patch((player / "v10/patched_save.sav").read_bytes())
            for version in (7, 8, 9):
                path = next((player / f"v{version}").glob("*.sav")) if version == 7 else player / f"v{version}/patched_save.sav"
                with self.subTest(player=player.name, version=version):
                    self.assertEqual(self.patch(path.read_bytes(), target=None), expected)

    def test_reject_invalid_inputs_and_repeat_or_downgrade(self):
        base = self.base()
        for offset in (saved("sGameData"), saved("sBackupGameData")):
            data = base.copy()
            data[offset] ^= 1
            self.patch(data, success=False)
        data = base.copy()
        data[saved("sWritingBackup")] = 1
        self.patch(data, success=False)
        data = base.copy()
        data[saved("wMapGroup")] = 1
        checksum_save(data)
        self.patch(data, success=False)
        self.patch(b"too short", success=False)
        self.patch(base, target="10", success=False)
        self.patch(base, target="9", success=False)
        self.patch(base, target="12", success=False)
        self.patch(self.patch(base), success=False)

    def test_dex_and_fly_bit_insertions(self):
        data = self.base()
        for name in ("wPokedexSeen", "wPokedexCaught"):
            address = saved(name)
            # Different pattern for seen/caught, with all boundary positions set.
            for bit in range(400):
                setflag(data, address, bit, bit % (3 if name.endswith("Seen") else 5) == 0
                        or bit in (318, 319, 320, 321, 322, 392, 399))
        for bit in range(40):
            setflag(data, saved("wVisitedSpawns"), bit, bit % 2 == 0 or bit == 33)
        checksum_save(data)
        result = self.patch(data)
        for name in ("wPokedexSeen", "wPokedexCaught"):
            address = saved(name)
            expected = [getflag(data, address, i) for i in range(393)]
            expected.insert(319, False)
            self.assertEqual([getflag(result, address, i) for i in range(400)], expected + [False] * 6)
        address = saved("wVisitedSpawns")
        expected = [getflag(data, address, i) for i in range(34)]
        expected.insert(15, expected[14])
        self.assertEqual([getflag(result, address, i) for i in range(40)], expected + [False] * 5)

    def test_league_gate_flypoint_from_released_story_progress(self):
        visited = saved("wVisitedSpawns")
        for indigo in (False, True):
            for gate in (0, 1, 2, 255):
                for route23 in (*range(10), 255):
                    data = self.base()
                    setflag(data, visited, 14, indigo)
                    data[saved("wPokemonLeagueGateSceneID")] = gate
                    data[saved("wRoute23SceneID")] = route23
                    checksum_save(data)
                    result = self.patch(data)
                    self.assertEqual(getflag(result, visited, 15),
                                     indigo or gate == 1 or 1 <= route23 <= 8)
                    self.assertEqual(getflag(result, visited, 14), indigo)

    def test_continue_requires_one_recognized_save_copy(self):
        pairs = ((97, 127), (99, 127), (0, 127), (97, 0))
        for primary in pairs:
            for backup in pairs:
                data = self.base()
                for prefix, pair in (("s", primary), ("sBackup", backup)):
                    data[saved(prefix + "CheckValue1")], data[saved(prefix + "CheckValue2")] = pair
                self.patch(data, success=primary in pairs[:2] or backup in pairs[:2])

    def test_forms_in_every_saved_pokemon_format(self):
        data = self.base()
        records = []
        # Include normal, special, egg/female, and extended-species lookalikes.
        for i, form in enumerate((1, 2, 3, 4, 0xc5, 0x23)):
            address = saved("wPartyMon1") + 48 * i
            data[address], data[address + 21] = 24, form
            records.append((address + 21, form + 1 if i in (2, 3, 4) else form))
        for name in ("wBreedMon1", "wBreedMon2", "wLevelUpMon", "wContestMon"):
            address = saved(name)
            data[address], data[address + 21] = 24, 0x85
            records.append((address + 21, 0x86))
        for name in ("wRoamMon1", "wRoamMon2", "wRoamMon3"):
            address = saved(name)
            data[address], data[address + 9] = 24, 3
            records.append((address + 9, 4))
        address = saved("wHiddenGrottoContents")
        data[address:address + 3] = bytes((1, 24, 5))
        records.append((address + 2, 6))
        for team in range(10):
            for slot in range(6):
                address = saved("sHallOfFame") + 98 * team + 1 + 16 * slot
                data[address], data[address + 4] = 24, 4
                records.append((address + 4, 5))
        boxes = []
        for bank in (1, 2):
            for part in "ABC":
                start, end = saved(f"sBoxMons{bank}{part}Mons"), saved(f"sBoxMons{bank}{part}End")
                for address in (start, end - 49):
                    mon = bytearray((i * 7) & 127 for i in range(49))
                    mon[0], mon[21] = 24, 0xc3
                    data[address:address + 49] = sign_box(mon)
                    boxes.append(address)
        bad = saved("sBoxMons1AMons") + 49
        data[bad:bad + 49] = data[boxes[0]:boxes[0] + 49]
        data[bad + 1] ^= 1
        checksum_save(data)
        result = self.patch(data)
        for address, expected in records:
            self.assertEqual(result[address], expected, hex(address))
        for address in boxes:
            expected = bytearray(data[address:address + 49])
            expected[21] = 0xc4
            self.assertEqual(result[address:address + 49], sign_box(expected))
        self.assertEqual(result[bad:bad + 49], data[bad:bad + 49])

    def test_grotto_item_ids_and_neighboring_records(self):
        start, end = saved("wHiddenGrottoContents"), saved("wLastMapYCoord")
        self.assertEqual(end - start, 22 * 3)
        for kind in (0, 1, 2, 3, 4, 255):
            data = self.base()
            # Include an item ID matching Arbok. Only actual Pokemon have a form.
            data[start:end] = bytes((kind, 24, 5)) * 22
            data[start - 1] = data[end] = 0xad
            checksum_save(data)
            result = self.patch(data)
            high = {1: 6, 2: 0, 3: 0}.get(kind, 5)
            self.assertEqual(result[start:end], bytes((kind, 24, high)) * 22)
            self.assertEqual((result[start - 1], result[end]), (0xad, 0xad))

    def test_events_defaults_puzzle_and_new_scratch_space(self):
        data = self.base()
        events = saved("wEventFlags")
        for bit in range(606, 621):
            setflag(data, events, bit)
        for bit in range(2259, 2304):
            setflag(data, events, bit)
        setflag(data, events, 1070)  # old Firebreather Dick, now Cyd
        setflag(data, events, 745, False)  # Chuck is still training
        for start, end in (("wOvercastRandomDay", "wCandyAmounts"), ("wPaletteSwapAddress", "wTimeOfDayPalFlags")):
            data[saved(start):saved(end)] = b"\xa5" * (saved(end) - saved(start))
        data[saved("wFollowInSync")] = 0xf3
        data[saved("wDailyTrainerHouseOpponent")] = 4
        data[saved("sOptions3")] = 7
        checksum_save(data)
        result = self.patch(data)
        for bit in range(606, 621):
            self.assertEqual(getflag(result, events, bit), bit == 620)
        for bit in range(2259, 2297):  # includes Goldenrod City's new hidden Silver Leaf
            if bit in (2291, 2292, 2293):  # checked with controlled story evidence below
                continue
            self.assertEqual(getflag(result, events, bit), bit in (2259, 2261, 2270))
        self.assertTrue(getflag(result, events, 1070))
        self.assertFalse(getflag(result, events, 2268))  # new Dick is a different trainer
        self.assertEqual(result[saved("wFollowInSync")], 0)
        self.assertEqual(result[saved("wDailyTrainerHouseOpponent")], 5)
        self.assertEqual(result[saved("sOptions3")], 1)
        self.assertEqual(result[saved("wOvercastRandomDay")], 255)
        self.assertEqual(set(result[saved("wOvercastRandomDay") + 1:saved("wCandyAmounts")]), {0})
        self.assertEqual(result[saved("wCandyAmounts"):saved("wWingAmounts")], data[saved("wCandyAmounts"):saved("wWingAmounts")])

    def test_cianwood_waterfall_follows_chuck_victory(self):
        events = saved("wEventFlags")
        for beaten in (False, True):
            for old_unused_bit in (False, True):
                data = self.base()
                setflag(data, events, 745, beaten)
                setflag(data, events, 2265, old_unused_bit)
                checksum_save(data)
                result = self.patch(data)
                self.assertEqual(getflag(result, events, 745), beaten)
                self.assertEqual(getflag(result, events, 2265), beaten)

    def test_reserved_events_and_their_neighbors(self):
        events = saved("wEventFlags")
        end = saved("wCurBox")
        self.assertEqual(end - events, 288)
        reserved = {1729, 1730, *range(1860, 1867), 2024, *range(2184, 2188), 2217, 2218, 2239}
        # Puzzle, Eusine, and newly allocated events have their own conversion tests.
        converted = {*range(606, 621), 2154, 2156, *range(2259, 2297)}
        for pattern in (0x00, 0xff, 0x55, 0xaa):
            data = self.base()
            # Exercise the normal retention path for all three pickup flags.
            for fossil in FOSSILS:
                setflag(data, saved("wPokedexCaught"), fossil.caught)
            data[events:end] = bytes([pattern]) * (end - events)
            data[events - 1] = data[end] = 0x5a
            checksum_save(data)
            output = self.patch(data)
            for bit in range(8 * (end - events)):
                if bit in reserved or bit in range(606, 610) or bit == 2260 or bit >= 2297:
                    self.assertFalse(getflag(output, events, bit), bit)
                elif bit not in converted:
                    self.assertEqual(getflag(output, events, bit), getflag(data, events, bit), bit)
            self.assertEqual((output[events - 1], output[end]), (0x5a, 0x5a))

    def test_rebuild_and_retired_snapshot_storage(self):
        data = self.base()
        screen = saved("wScreenSave")
        scene_ptr = saved("wCurMapSceneScriptPointer")
        snapshots = (slice(screen, screen + 30), slice(scene_ptr, scene_ptr + 2),
                     slice(saved("wObjectFollow_Leader"), saved("wObjectStructsEnd")),
                     slice(saved("wMapObjects"), saved("wVariableSprites")))
        for region in snapshots:
            data[region] = bytes([0xd5]) * (region.stop - region.start)
        gates = saved("wSeagallopFerryGatesSceneID")
        data[gates - 1:gates + 4] = b"\xad" * 5
        data[saved("wStatusFlags3")] &= ~2
        checksum_save(data)
        result = self.patch(data)
        expected = bytearray(data)
        # Check the exact changed bits in the player and all twelve NPC structs.
        for name in ["wPlayerFlags"] + [f"wObject{i}Flags" for i in range(1, 13)]:
            expected[saved(name) + 1] &= 0x7f
        tail = saved("wMapObjectsEnd")
        self.assertEqual(saved("wObjectMasks") - tail, 21)
        expected[tail:tail + 21] = bytes(21)
        for region in snapshots:
            self.assertEqual(result[region], expected[region])
        self.assertEqual(result[gates - 1:gates + 4], b"\xad\x00\x00\x00\xad")
        self.assertTrue(result[saved("wStatusFlags3")] & 2)

    def test_map_translation_all_changed_pairs_and_sentinels(self):
        # Generated map table is source-derived, not the C++ translation logic.
        header = (ROOT / "include/patching/Version11Maps.h").read_text(encoding="utf-8").split("struct CenterWarp")[0]
        changes = [tuple(map(int, row)) for row in re.findall(r"\{(\d+), (\d+), (\d+), (\d+)\}", header)]
        changes += [(0, 0, 0, 0), (255, 255, 255, 255), (1, 1, 1, 1)]
        # Upstream #1403 renamed Route 16 South to Route 17 North in place.
        changes.append((21, 3, 21, 3))
        names = ("wLastSpawnMapGroup", "wYanmaMapGroup", "wDunsparceMapGroup",
                 "wRoamMon1MapGroup", "wRoamMon2MapGroup", "wRoamMon3MapGroup")
        for index in range(0, len(changes), len(names)):
            data = self.base()
            batch = list(zip(names, changes[index:index + len(names)]))
            for name, (a, b, _, _) in batch:
                data[saved(name):saved(name) + 2] = bytes((a, b))
            checksum_save(data)
            result = self.patch(data)
            for name, (_, _, a, b) in batch:
                self.assertEqual(result[saved(name):saved(name) + 2], bytes((a, b)), name)

    def test_all_option_bytes_primary_and_backup(self):
        # Exercise every byte value, including dirty reserved bits, independently
        # in the two copies. No reset of initial choices is needed for v11.
        for value in range(256):
            data = self.base()
            expected = []
            for copy, (block, extra) in enumerate((("sOptions", "sOptions3"),
                                                  ("sBackupOptions", "sBackupOptions3"))):
                for offset in range(SYM["wOptionsEnd"][1] - SYM["wOptions"][1]):
                    address = saved(block) + offset
                    original = (value + offset * 31 + copy * 113) % 256
                    data[address] = original
                    is_textbox_flags = offset == SYM["wTextboxFlags"][1] - SYM["wOptions"][1]
                    expected.append((address, original & ~0x20 if is_textbox_flags else original))
                address = saved(extra)
                data[address] = (value + copy * 113) % 256
                expected.append((address, data[address] & ~0x06))
            result = self.patch(data)
            for address, expected_byte in expected:
                self.assertEqual(result[address], expected_byte, (value, hex(address)))

    def test_existing_legendary_roamers_gain_plain_form(self):
        # The entire old form byte was uninitialized, including extspecies.
        for stale in (0, 1, 0x20, 0xff):
            data = self.base()
            for i in range(3):
                address = saved(f"wRoamMon{i + 1}")
                data[address] = 243 + i
                data[address + 9] = stale
                data[address + 2:address + 4] = bytes((1, 1))  # unchanged map
            checksum_save(data)
            result = self.patch(data)
            for i in range(3):
                address = saved(f"wRoamMon{i + 1}")
                self.assertEqual(result[address:address + 9], data[address:address + 9])
                self.assertEqual(result[address + 9], 1)
        data = self.base()
        for i, species in enumerate((0, 255, 25)):
            address = saved(f"wRoamMon{i + 1}")
            data[address], data[address + 9] = species, 0xe5
        checksum_save(data)
        result = self.patch(data)
        for i in range(3):
            self.assertEqual(result[saved(f"wRoamMon{i + 1}") + 9], 0xe5)

    def test_facility_set_ids_all_tiers_and_slots(self):
        # Independent enumeration of old tables: D=61, C=140, B=143, A=88.
        # Check all 432 valid IDs in the rental party AND every history slot.
        # Include empty/random sentinels and out-of-range values unchanged.
        pairs = [(tier, index) for tier, size in enumerate((61, 140, 143, 88)) for index in range(size)]
        pairs += [(tier, index) for tier in range(4) for index in (254, 255)]
        pairs += [(2, 143), (3, 88), (4, 51), (255, 101), (255, 255)]
        parties = ("sBT_MonParty", "sBT_OTMonParty1", "sBT_OTMonParty2", "sBT_OTMonParty3")
        for first in range(0, len(pairs), 3):
            data = self.base()
            data[saved("sBattleTowerChallengeState")] = 0x0a  # rental, in progress
            data[saved("sBT_CurTrainerAndSwap")] = 0x2b
            data[saved("sBTTrainers"):saved("sBTTrainers") + 7] = bytes((0, 3, 51, 101, 131, 132, 133))
            batch = pairs[first:first + 3]
            for name in parties:
                for slot, pair in enumerate(batch):
                    data[saved(name) + slot * 2:saved(name) + slot * 2 + 2] = bytes(pair)
            result = self.patch(data)
            self.assertEqual(result[saved("sBattleTowerChallengeState"):saved("sBT_MonParty")],
                             data[saved("sBattleTowerChallengeState"):saved("sBT_MonParty")])
            for name in parties:
                for slot, (tier, index) in enumerate(batch):
                    expected = index + int(tier == 2 and 101 <= index < 143 or tier == 3 and 51 <= index < 88)
                    self.assertEqual(result[saved(name) + slot * 2:saved(name) + slot * 2 + 2],
                                     bytes((tier, expected)), (name, tier, index))
            for name in ("wBattleTowerCurStreak", "wBattleTowerTopStreak", "wBattleFactoryCurStreak",
                         "wBattleFactoryTopStreak", "wBattleFactorySwapCount"):
                self.assertEqual(result[saved(name):saved(name) + 2], data[saved(name):saved(name) + 2])
        # Same bytes alias party selection data when rental mode is not set.
        for state in range(5):
            data = self.base()
            data[saved("sBattleTowerChallengeState")] = state
            address = saved("sBT_PartySelections")
            data[address:address + 6] = bytes((2, 101, 3, 51, 2, 142))
            result = self.patch(data)
            self.assertEqual(result[address:address + 6], data[address:address + 6])

    def test_route_2_north_and_pewter_group(self):
        # From the ROM's map constants. Check concrete destinations independently
        # of the generated translation table, including newly overlapping IDs.
        data = self.base()
        references = {
            "wLastSpawnMapGroup": ((14, 4), (14, 3)),   # Pewter
            "wRoamMon1MapGroup": ((14, 1), (42, 1)),   # Route 2 North
            "wRoamMon2MapGroup": ((14, 2), (14, 1)),   # Route 3
            "wRoamMon3MapGroup": ((14, 9), (14, 5)),   # Snooze house
            "wYanmaMapGroup": ((14, 10), (14, 9)),     # Museum 1F
            "wDunsparceMapGroup": ((14, 11), (14, 10)),  # Museum 2F
        }
        for name, (old, _) in references.items():
            data[saved(name):saved(name) + 2] = bytes(old)
        checksum_save(data)
        result = self.patch(data)
        for name, (_, new) in references.items():
            self.assertEqual(result[saved(name):saved(name) + 2], bytes(new), name)

    def test_return_warps_including_removed_snowtop_stairs(self):
        # Old Indigo map 16:3 moved to 16:5; Snowtop 36:5 lost its upstairs.
        for before, after, warp in (((16, 3), (16, 5), 3), ((36, 5), (36, 5), 1),
                                    ((14, 3), (14, 2), 1), ((14, 8), (14, 8), 3),
                                    ((0, 0), (11, 24), 4)):
            data = self.base()
            data[saved("wJohtoBadges")] |= 4
            data[saved("wBackupMapGroup"):saved("wBackupMapGroup") + 2] = bytes(before)
            data[saved("wBackupWarpNumber")] = 250
            data[saved("wStatusFlags3")] = 0xfd
            for field in ("wCableCarGatesSceneID", "wSeagallopFerryGatesSceneID"):
                data[saved(field)] = 1
            checksum_save(data)
            result = self.patch(data)
            self.assertEqual(result[saved("wBackupMapGroup"):saved("wBackupMapGroup") + 2], bytes(after))
            self.assertEqual(result[saved("wBackupWarpNumber")], warp)
            self.assertEqual(result[saved("wStatusFlags3")], 0xfb if before in ((16, 3), (14, 8)) else 0xff)
            if before[0] == 14:
                outside = (14, 1, 2) if before == (14, 3) else (14, 3, 4)
                self.assertEqual(tuple(result[saved(n)] for n in
                                       ("wDigMapGroup", "wDigMapNumber", "wDigWarpNumber")), outside)
            for field in ("wCableCarGatesSceneID", "wSeagallopFerryGatesSceneID"):
                self.assertEqual(result[saved(field)], 0)
        data[saved("wJohtoBadges")] = 0
        checksum_save(data)
        result = self.patch(data)
        self.assertEqual(result[saved("wBackupMapGroup"):saved("wBackupMapGroup") + 2], bytes((26, 6)))
        self.assertEqual(result[saved("wBackupWarpNumber")], 3)

    def test_preserve_unrelated_save_data(self):
        data = self.base()
        result = self.patch(data)
        for start, end in (("wPlayerID", "wObjectFollow_Leader"), ("wMoney", "wPlayerState"),
                           ("wCandyAmounts", "wCurMapSceneScriptPointer"), ("wPartyMonOTs", "wPokedexFlags")):
            # Daily trainer ID is zero in this fixture and remains zero.
            self.assertEqual(result[saved(start):saved(end)], data[saved(start):saved(end)], start)
        for start, end in (("sPartyMail", "sMailbox10BackupEnd"), ("sNewBox1", "sNewBoxEnd")):
            self.assertLess(saved(start), saved(end))
            self.assertEqual(result[saved(start):saved(end)], data[saved(start):saved(end)], start)


if __name__ == "__main__":
    unittest.main()
