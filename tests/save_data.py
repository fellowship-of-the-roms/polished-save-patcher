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
