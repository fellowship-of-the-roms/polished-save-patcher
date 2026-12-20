"""Read ROM symbol tables and construct checksummed newbox records for save tests."""

import os
import re
import subprocess
import tempfile
from functools import lru_cache
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
DEFAULT_PATCHER = ROOT / "build" / ("polished_save_patcher.exe" if os.name == "nt" else "polished_save_patcher")
DEFAULT_TARGET = 11
SRAM_SIZE = 32 * 1024
BOX_MON_SIZE = 49
BOX_NAME_OFFSET = 32
NAME_DATA_MASK = 0x7f
CHECKSUM_BITS = 16


def fixture(version):
    """A mutable copy of an upstairs save in the requested source format."""
    folder = ROOT / f"tests/verified-saves/MrKat-Save/v{version}"
    filename = "Polished Crystal.sav" if version == 7 else "patched_save.sav"
    return bytearray((folder / filename).read_bytes())


def convert(data, target, patcher=DEFAULT_PATCHER, *, success=True):
    """Exercise the CLI on a private copy and check its result, input and trailer."""
    return convert_with_log(data, target, patcher, success=success)[0]


def convert_with_log(data, target, patcher=DEFAULT_PATCHER, *, success=True):
    """Return the checked conversion and the messages shown to the player."""
    with tempfile.TemporaryDirectory() as directory:
        before, after = Path(directory) / "original.sav", Path(directory) / "converted.sav"
        before.write_bytes(data)
        args = [patcher, before, after]
        if target is not None:
            args.append(str(target))
        result = subprocess.run(args, capture_output=True, encoding="utf-8", errors="replace")
        logs = result.stdout + result.stderr
        if before.read_bytes() != data:
            raise AssertionError("Conversion modified its input")
        if (result.returncode == 0) != success or after.exists() != success:
            raise AssertionError(f"Unexpected CLI status {result.returncode}, output={after.exists()}\n{logs}")
        if not success:
            return None, logs
        if "error:" in logs.lower():
            raise AssertionError(logs)
        patched = after.read_bytes()
        if len(patched) != len(data) or patched[SRAM_SIZE:] != data[SRAM_SIZE:]:
            raise AssertionError("Conversion changed the save size or emulator trailer")
        verify_game_data(patched, DEFAULT_TARGET if target is None else int(target))
        return patched, logs


@lru_cache(maxsize=None)
def layout_for(version):
    return symbols(ROOT / f"resources/version{version}/version{version}.sym")


def symbols(path):
    """Index the bank and address of each named RGBDS symbol."""
    result = {}
    for line in path.read_text(encoding="utf-8").splitlines():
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


def address(layout, name):
    """Resolve saved WRAM fields by block, including the separately stored Options3."""
    if name == "wOptions3":
        return address(layout, "sOptions3")
    bank, offset = layout[name]
    if name.startswith("s") and 0xa000 <= offset < 0xc000:
        return bank * 0x2000 + offset - 0xa000
    for first, block in (("wOptions", "sOptions"), ("wPlayerData", "sPlayerData"),
                         ("wCurMapData", "sMapData"), ("wPokemonData", "sPokemonData")):
        start_bank, start = layout[first]
        end = first + "End"
        if name == end or (bank == start_bank and start <= offset < layout[end][1]):
            return address(layout, block) + offset - start
    raise ValueError(f"{name} is outside saved memory")


def game_blocks(layout):
    """Yield the primary and recovery spans, each paired with its checksum address."""
    for prefix in ("s", "sBackup"):
        block = slice(address(layout, prefix + "GameData"), address(layout, prefix + "GameDataEnd"))
        yield block, address(layout, prefix + "Checksum")


def sign_game_data(data, layout):
    """Recompute both game-data checksums after modifying a fixture."""
    for block, offset in game_blocks(layout):
        total = sum(data[block]) & 0xffff
        data[offset:offset + 2] = total.to_bytes(2, "little")


def verify_game_data(data, target):
    """Every successful upgrade must be loadable from either copy."""
    layout = layout_for(target)
    version = address(layout, "sSaveVersion")
    if data[version:version + 2] != target.to_bytes(2, "big"):
        raise AssertionError(f"Expected save version {target}")
    copies = []
    for block, offset in game_blocks(layout):
        copies.append(data[block])
        if sum(data[block]) & 0xffff != int.from_bytes(data[offset:offset + 2], "little"):
            raise AssertionError(f"Incorrect checksum at {offset:#x} for save version {target}")
    if copies[0] != copies[1]:
        raise AssertionError(f"Recovery game data differs from primary in save version {target}")
