"""Read ROM symbol tables and construct checksummed newbox records for save tests."""

import re
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
DEFAULT_PATCHER = ROOT / "build/polished_save_patcher"
BOX_MON_SIZE = 49
BOX_NAME_OFFSET = 32
NAME_DATA_MASK = 0x7f
CHECKSUM_BITS = 16


def symbols(path):
    """Index the bank and address of each named RGBDS symbol."""
    result = {}
    for line in path.read_text().splitlines():
        match = re.fullmatch(r"([0-9a-fA-F]+):([0-9a-fA-F]+) (\S+)", line)
        if match:
            result[match[3]] = (int(match[1], 16), int(match[2], 16))
    return result


def box_checksum(mon):
    """Reproduce the ROM's weighted checksum, including only the low seven name bits."""
    return (127 + sum((i + 1) * mon[i] for i in range(BOX_NAME_OFFSET))
            + sum((i + 2) * (mon[i] & NAME_DATA_MASK)
                  for i in range(BOX_NAME_OFFSET, BOX_MON_SIZE))) & 0xffff


def sign_box(mon):
    """Write the checksum in the name bytes' high bits and clear the final reserved bit."""
    checksum = box_checksum(mon)
    for index in range(BOX_NAME_OFFSET, BOX_MON_SIZE):
        shift = CHECKSUM_BITS - 1 - (index - BOX_NAME_OFFSET)
        bit = (checksum >> shift) & 1 if shift >= 0 else 0
        mon[index] = (mon[index] & NAME_DATA_MASK) | (bit << 7)
    return mon


def pokemon_save_address(layout, name):
    """Locate an SRAM label or a saved Pokémon-data field in this ROM layout."""
    bank, offset = layout[name]
    if name.startswith("w"):
        return pokemon_save_address(layout, "sPokemonData") + offset - layout["wPokemonData"][1]
    return bank * 0x2000 + offset - 0xa000


def sign_game_data(data, layout):
    """Recompute both game-data checksums after modifying a fixture."""
    for first, end, checksum in (("sGameData", "sGameDataEnd", "sChecksum"),
                                 ("sBackupGameData", "sBackupGameDataEnd", "sBackupChecksum")):
        total = sum(data[pokemon_save_address(layout, first):pokemon_save_address(layout, end)]) & 0xffff
        offset = pokemon_save_address(layout, checksum)
        data[offset:offset + 2] = total.to_bytes(2, "little")
