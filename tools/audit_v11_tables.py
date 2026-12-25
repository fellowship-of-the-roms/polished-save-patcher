#!/usr/bin/env python3
"""Verify v11 event, map, option and facility tables against the pinned upstream sources.

Usage: python3 tools/audit_v11_tables.py /path/to/polishedcrystal
Optional: append /path/to/old.gbc /path/to/new.gbc to verify assembled sets too.
Add --faithful for a pair of Faithful ROMs.
The ROMs must be built from the pinned revisions with matching .sym files.
No checkout, network access, or writes are performed.
"""

import argparse
import re
import subprocess
from pathlib import Path

from event_flags import load_events
from generate_v11_maps import OLD_REV, NEW_REV, generate
from rom_source import read


def check_event_table(repo):
    before, after = [load_events(rev, repo) for rev in (OLD_REV, NEW_REV)]
    assert len(before) == len(after) == 2303
    assert [i for i, name in enumerate(before) if not name] == list(range(2259, 2303))
    reserved = {*range(606, 610), 1729, 1730, *range(1860, 1867), 2024, *range(2184, 2188),
                2217, 2218, 2239, 2260, *range(2297, 2303)}
    assert {i for i, name in enumerate(after) if not name} == reserved
    # The old trainer was renamed Cyd. The new Dick is a separate encounter.
    positions = {name: i for i, name in enumerate(after) if name}
    moved = [(name, i, positions[name]) for i, name in enumerate(before)
             if name in positions and positions[name] != i]
    assert moved == [("EVENT_BEAT_FIREBREATHER_DICK", 1070, 2268)], moved
    assert after[1070] == "EVENT_BEAT_FIREBREATHER_CYD"
    assert before[609] == "EVENT_EMERGENCY_SWITCH"
    assert after[610:621] == [f"EVENT_DOOR_{i}_OPEN" for i in range(1, 12)]
    assert after[2296] == "EVENT_GOLDENROD_CITY_HIDDEN_SILVER_LEAF"
    for events in (before, after):
        assert events[123] == "EVENT_GOT_OLD_AMBER"
        assert events[1936:1938] == ["EVENT_MOUNT_MOON_B2F_HELIX_FOSSIL", "EVENT_MOUNT_MOON_B2F_DOME_FOSSIL"]
    print(f"Events: {len(after) - len(reserved)} assigned, {len(reserved)} reserved, one reused name")


def check_map_table(repo):
    header = Path(__file__).resolve().parents[1] / "include/patching/Version11Maps.h"
    actual = header.read_text()
    assert actual == generate(repo), "Regenerate Version11Maps.h for the audited ROM"

    # Find every old path to the shared upstairs, even if its current map name
    # no longer contains PokeCenter. Trade and battle rooms use different exits.
    paths = subprocess.check_output([
        "git", "-C", str(repo), "grep", "-lE",
        r"^[[:space:]]*warp_event .* POKECENTER_2F, 1$", OLD_REV, "--", "maps/*.asm",
    ], text=True).splitlines()
    centers = {Path(path).stem for path in paths}
    centers.remove("Route3PokeCenter1F")
    centers.add("Route3CableCarGate")
    rows = re.findall(r"^\s+\{.+\}, // (\w+)", actual.split("struct CenterWarp")[1], re.M)
    assert set(rows) == centers and len(rows) == len(centers), (set(rows) ^ centers)
    print(f"Map table matches the pinned revisions and covers all {len(rows)} old Center returns")


def tiers(source):
    return [[line.strip() for line in re.findall(r"^\s+dp (.+)$", part, re.M)]
            for part in source.split("db -1")[:4]]


def option_constants(source):
    source = source.split("; wOptionsMenuDescriptionState::")[0].split("; wForgettingMove::")[0]
    return [line.split(";")[0].strip() for line in source.splitlines()
            if line.split(";")[0].strip()
            and not any(name in line for name in ("NICKNAMES_ALWAYS", "NICKNAMES_NEVER", "NO_TEXT_PAUSE_F"))]


def rom_tiers(path):
    rom = path.read_bytes()
    symbol = re.search(r"^([0-9a-f]+):([0-9a-f]+) BattleTowerMons$",
                       path.with_suffix(".sym").read_text(), re.M)
    bank, address = (int(value, 16) for value in symbol.groups())
    offset = bank * 0x4000 + address - 0x4000
    result = []
    for _ in range(4):
        records = []
        while rom[offset] != 255:
            records.append(rom[offset:offset + 9])
            offset += 9
        result.append(records)
        offset += 1
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("repo", type=Path)
    parser.add_argument("roms", type=Path, nargs="*", metavar="ROM")
    parser.add_argument("--faithful", action="store_true", help="compare two Faithful ROMs")
    args = parser.parse_args()
    if len(args.roms) != 2 and (args.roms or args.faithful):
        parser.error("supply both the old and new ROM for a binary comparison")
    repo = args.repo
    check_event_table(repo)
    check_map_table(repo)
    before, after = [tiers(read(repo, rev, "data/battle_tower/parties.asm")) for rev in (OLD_REV, NEW_REV)]
    assert [len(tier) for tier in before] == [61, 140, 143, 88]
    assert [len(tier) for tier in after] == [61, 140, 144, 89]
    insertions = {2: 101, 3: 51}
    for tier in range(4):
        expected = list(before[tier])
        if tier in insertions:
            expected.insert(insertions[tier], "URSALUNA, MALE | URSALUNA_BLOODMOON_FORM")
        assert expected == after[tier], f"Unreviewed set change in tier {tier}"
    print("Facility sets: all 432 old identities preserved; insert B:101 and A:51")

    trainers = []
    for rev in (OLD_REV, NEW_REV):
        trainers.append([(name.rstrip("@"), kind) for name, kind in
                         re.findall(r'rawchar "([^"]+)", (\w+)', read(repo, rev, "data/battle_tower/classes.asm"))])
    assert trainers[0] == trainers[1] and len(trainers[0]) == 134
    print("Facility trainers: all 134 indexes unchanged (name padding/class IDs live in ROM)")

    assert option_constants(read(repo, OLD_REV, "constants/ram_constants.asm")) == option_constants(
        read(repo, NEW_REV, "constants/ram_constants.asm"))
    print("Options: existing encodings unchanged; only nickname and NO_TEXT_PAUSE bits added")

    for path in (
        "constants/move_constants.asm", "constants/nature_constants.asm",
        "constants/phone_constants.asm", "constants/deco_constants.asm",
        "constants/tmhm_constants.asm", "constants/battle_tower_constants.asm",
        "data/radio/buenas_passwords.asm", "data/decorations/attributes.asm",
    ):
        assert read(repo, OLD_REV, path) == read(repo, NEW_REV, path), path
    print("Stable saved indexes: moves, natures, phones, decorations, TMs/HMs, facility modes and Buena passwords")

    # The new Continue path reloads both upstairs blockmaps. Check the
    # changed block at offset 8 in each region.
    for region, blocks in (("Johto", (0x24, 0x15)), ("Kanto", (0x34, 0x1d))):
        path = f"maps/{region}PokeCenter2F.ablk"
        old, new = [subprocess.check_output(["git", "-C", str(repo), "show", f"{rev}:{path}"])
                    for rev in (OLD_REV, NEW_REV)]
        assert (old[8], new[8]) == blocks and new == old[:8] + new[8:9] + old[9:], path
    print("Both upstairs maps replace one block and reload from ROM on patched Continue")

    # Discovered via gh pr list --state merged --label version/minor. Check
    # ancestry, not merge dates: #1301 predates the tag date but is absent from it.
    for number, commit, in_old in (
        (1703, "63c0913792638167fcb4984a5d2c42b81a05718c", False),
        (1694, "42f133a474d4d3a13bd2daef02d46dcbff0093c3", False),
        (1686, "fa2095150153415a68b69fcd8c919936f1ab05b7", False),
        (1651, "2165aad84539479dae51108567609ce77829c1a6", False),
        (1634, "f7745f128030c2ba8b0bd7ec8c3f161b58791d07", False),
        (1608, "7d1f7827a2f4fa73782b134384a4466d761f293c", False),
        (1606, "6fb81b37aacfbb71d873342814baefb609b204ce", False),
        (1566, "9b25b5273f11942ef7013b28ce04272035a24da8", False),
        (1551, "2f6171d9e57f56530307be7716f46dfa62593381", False),
        (1489, "9e2aad02c03649c24744c136af4e84b1af192a60", False),
        (1417, "d3f88b6479383b1dafb54d849f35977078d31e2b", False),
        (1416, "353436de0902e4e175f1c5dc3561734cf2f4c710", False),
        (1403, "d3078ca353472a15bf4d280f8cc4ba30590802e7", False),
        (1390, "034e5afa4ec0e311d80173211aeded3c7ceff1e5", False),
        (1366, "9b77ef6caf5958843ba6fb7ff0c2724ccf831ca9", False),
        (1359, "38d847cf69eb0ca05144e8f32309c5e86a7893cc", False),
        (1347, "2432b4a4657aea800e790f4c011a15dd781a9148", False),
        (1313, "88efa64840fd0b0f36386ae0f36db8af78616ff9", False),
        (1301, "c91896377b05bea2d1fa5e55770e506b366b6a22", False),
        (1137, "16d44d82d30921785362ba5af668724b8c16199e", True),
        (993, "462a1329f1dff7791ea681b4ded81781faeaaca7", True),
    ):
        for rev, expected in ((OLD_REV, in_old), (NEW_REV, True)):
            status = subprocess.run(["git", "-C", str(repo), "merge-base", "--is-ancestor", commit, rev]).returncode
            assert status in (0, 1) and (status == 0) == expected, (number, rev, status)
        print(f"PR #{number}: {'already in v3.2.3' if in_old else 'requires v11 audit'}")

    if args.roms:
        old_rom, new_rom = map(rom_tiers, args.roms)
        # The same named abilities moved from hidden to slot 2. The save
        # references these sets by tier and index, independent of ability.
        expected_changes = ["RAICHU, FEMALE"]  # Lightning Rod
        if args.faithful:
            expected_changes.insert(0, "MEGANIUM, FEMALE")  # Leaf Guard
        changes = []
        for tier in range(4):
            assert len(old_rom[tier]) == len(before[tier]) and len(new_rom[tier]) == len(after[tier])
            for index, record in enumerate(old_rom[tier]):
                new_index = index + int(tier in insertions and index >= insertions[tier])
                target = new_rom[tier][new_index]
                if record[0] == 24 and not record[1] & 0x20 and 3 <= record[1] & 0x1f <= 5:
                    record = record[:1] + bytes((record[1] + 1,)) + record[2:]  # Arbok form insertion
                assert record[:8] == target[:8], (tier, index, record, target)
                if record != target:
                    assert before[tier][index] in expected_changes, (tier, index, record, target)
                    assert record[8] ^ target[8] == 0x20  # only the ability slot changed
                    assert (record[8] & 0x60, target[8] & 0x60) == (0x60, 0x40)
                    changes.append(before[tier][index])
        assert changes == expected_changes, changes
        print("Built ROMs: all 432 migrated sets retain species/form identity, item, moves and DVs")
        print("Ability-only differences:", changes)


if __name__ == "__main__":
    main()
