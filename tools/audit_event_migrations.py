#!/usr/bin/env python3
"""Check every saved event against the ROM definitions using the built CLI.

Usage: python3 tools/audit_event_migrations.py /path/to/polishedcrystal
All revisions are read from local git objects. No checkout or network is needed.
"""

import argparse
import re
import sys
from pathlib import Path

from event_flags import load_events
from generate_v11_maps import OLD_REV, NEW_REV

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tests"))
from save_data import DEFAULT_PATCHER, address, convert, fixture, layout_for, sign_game_data


REVISIONS = {
    7: "22d6f8e1bce3d1e9a52fdb8e1bf41db5d29332e4",
    8: "1a8b7755a5e0f1c811003c41a23b1b060754e016",
    9: "77da69ffb3c6e952bba65435862709f65b26ed58",
    10: OLD_REV,
    11: NEW_REV,
}

# Destination name -> earlier name, independently of the C++ range boundaries.
ALIASES = {
    7: {
        "ROUTE_35_COAST_SOUTH_HIDDEN_STAR_PIECE": "ROUTE_35_COAST_HIDDEN_STAR_PIECE",
        "ROUTE_35_COAST_NORTH_HIDDEN_BIG_PEARL": "OLIVINE_CITY_HIDDEN_BIG_PEARL",
        "ROUTE_35_COAST_NORTH_HIDDEN_SOFT_SAND": "OLIVINE_CITY_HIDDEN_SOFT_SAND",
        "GOT_TM57_WILD_CHARGE": "GOT_TM43_WILD_CHARGE",
        "DECO_POSTER_5": "DECO_PLANT_4",  # Town Map poster
        "BEAT_SUPER_NERD_KOUTA": "BEAT_SUPER_NERD_MAKO",
        "BEAT_SWIMMERF_MAYU": "BEAT_SWIMMERF_MINA",
        "BEAT_VETERANF_JONET": "BEAT_VETERANF_SYLVIE",
        "BATTLED_PROF_ELM": "BEAT_PROF_ELM",
        "ROUTE_41_SILVER_LEAF": "OLIVINE_LIGHTHOUSE_ROOF_SILVER_LEAF",
        "ROUTE_35_COAST_SOUTH_BIG_PEARL": "ROUTE_35_COAST_BIG_PEARL",
        "FAST_SHIP_MADE_FIRST_TRIP": "OLIVINE_PORT_PASSAGE_POKEFAN_M",
        "BATTLE_TOWER_OUTSIDE_ANABEL": "NOISY_FOREST_ANABEL",
        "SHAMOUTI_ISLAND_ALOLAN_EXEGGUTOR": "SHAMOUTI_ISLAND_VILEPLUME",
        "EUSINES_HOUSE_EUSINE": "SET_WHEN_FOUGHT_HO_OH",
        "ICE_PATH_1F_HEAT_ROCK": "GOT_HEAT_ROCK_FROM_RADIO_TOWER",
    },
    9: {
        "GOT_UPGRADE": "GOT_UP_GRADE",
        "BEAT_BLACKBELT_RYLAN": "BEAT_BLACK_BELT_RYLAN",
        "CELADON_HOTEL_ROOM_3_ROOM_SERVICE": "GOT_ROOM_SERVICE_IN_CELADON_HOTEL",
        "ROUTE_7_SNORLAX": "ROUTE_8_SNORLAX",
        "CELADON_GAME_CORNER_RICH_BOY_TOBIN": "RICH_BOY_TOBIN",
        "ROUTE_16_WEST_CUT_TREE": "ROUTE_16_WEST_CUT_TREE_2",
    },
}


def source_names(version, before, after):
    aliases = dict(ALIASES.get(version, {}))
    if version == 7:
        aliases.update({n.replace("X_SPCL_", "X_SP_"): n for n in before if n and "X_SPCL_" in n})
    if version == 9:
        for name in before:
            match = name and re.fullmatch(r"PICKED_UP_(.+)_FROM_ROCKET_HIDEOUT_(B\dF)", name)
            if match:
                aliases[f"ROCKET_HIDEOUT_{match[2]}_{match[1]}"] = name
    if version == 10:
        # Retained v10 flags keep their slots even when renamed. The old Dick
        # is now Cyd. Copying by name would also defeat the newly added Dick.
        aliases.update({new: old for old, new in zip(before, after)
                        if old and new and old != new and not new.startswith("DOOR_")})
    assert aliases.keys() <= set(after) and set(aliases.values()) <= set(before)
    return [aliases.get(name, name) for name in after]


def expected_flags(version, old, sources, after):
    result = {name for name, original in zip(after, sources) if name and original in old}
    if "NEVER_MET_BILL" in old and "GOT_EEVEE" not in old:
        result.discard("ECRUTEAK_POKE_CENTER_BILL")
    if version == 7:
        result.add("CRYS_IN_NAVEL_ROCK")
    if version == 8:
        result.difference_update(("BEAT_CANDELA", "BEAT_BLANCHE", "BEAT_SPARK"))
    if version == 10:
        result.difference_update(("BEAT_FIREBREATHER_DICK", "TIN_TOWER_1F_EUSINE", "EUSINES_HOUSE_EUSINE"))
        result.update(("BETA_IN_NAVEL_ROCK", "CINNABAR_LAB_BETA", "BURNED_TOWER_FIREBREATHER_DICK_ASHES"))
        if "BEAT_CHUCK" in old:
            result.add("BOULDERS_IN_CIANWOOD_GYM")
        if "EMERGENCY_SWITCH" in old:
            result.add("DOOR_11_OPEN")

        # This sweep holds the native catch flags at zero. The separate v11
        # tests exhaust their combinations with the Eusine milestones.
        farewell = "DECO_ABRA_DOLL" in old
        encounter = farewell or "FOUGHT_HO_OH" in old
        left = encounter or {"FOUGHT_SUICUNE", "EUSINES_HOUSE_EUSINE", "GOT_RAINBOW_WING"} <= old
        if left:
            result.add("EUSINE_LEFT_CELADON")
        if encounter:
            result.add("EUSINE_HO_OH_ENCOUNTER")
        if farewell:
            result.add("EUSINE_HO_OH_FAREWELL")
        if not encounter or farewell:
            result.add("TIN_TOWER_1F_EUSINE")
        if left or "FOUGHT_SUICUNE" not in old:
            result.add("EUSINES_HOUSE_EUSINE")
    return result


def patterns(bits):
    # The binary digits of i+1 give each source bit a unique nonzero signature.
    # The uniform cases distinguish a constant from a copied or combined flag.
    yield 0
    yield (1 << bits) - 1
    for digit in range(bits.bit_length()):
        yield sum(1 << i for i in range(bits) if (i + 1) & (1 << digit))


def event_span(layout):
    return slice(address(layout, "wEventFlags"), address(layout, "wCurBox"))


def check(version, before, after, patcher):
    source, target = layout_for(version), layout_for(version + 1)
    data = fixture(version)
    if version == 10:
        data[address(source, "wPlayerCaught")] = 0
        # Check every pickup's original bit mapping. With all species caught,
        # the independent fossil recovery cases in test_version11 stay inactive.
        caught, seen = address(source, "wPokedexCaught"), address(source, "wPokedexSeen")
        data[caught:seen] = b"\xff" * (seen - caught)
    span, dest = event_span(source), event_span(target)
    size = span.stop - span.start
    assert size == dest.stop - dest.start == (len(before) + 7) // 8 == (len(after) + 7) // 8
    sources = source_names(version, before, after)
    for index, mask in enumerate(patterns(size * 8)):
        data[span] = mask.to_bytes(size, "little")
        sign_game_data(data, source)
        output = convert(data, version + 1, patcher)
        actual = int.from_bytes(output[dest], "little")
        old = {name for bit, name in enumerate(before) if name and mask & (1 << bit)}
        expected = expected_flags(version, old, sources, after)
        want = sum(1 << i for i, name in enumerate(after) if name in expected)
        if want != actual:
            errors = [(i, after[i] if i < len(after) else "padding", (actual >> i) & 1)
                      for i in range(size * 8) if (want ^ actual) & (1 << i)]
            raise AssertionError(f"v{version}, pattern {index}, unexpected bits: {errors}")
    print(f"v{version} to v{version + 1}: {size * 8} bits, {index + 1} patterns, all match")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("repo", type=Path)
    parser.add_argument("--patcher", type=Path, default=DEFAULT_PATCHER)
    args = parser.parse_args()
    layouts = {v: [name and name.removeprefix("EVENT_") for name in load_events(rev, args.repo)]
               for v, rev in REVISIONS.items()}
    for version in range(7, 11):
        check(version, layouts[version], layouts[version + 1], args.patcher.resolve())


if __name__ == "__main__":
    main()
