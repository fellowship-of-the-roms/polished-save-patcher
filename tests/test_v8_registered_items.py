"""Check all four Select-menu shortcuts across the v8 to v9 key-item insertions."""

import subprocess
import tempfile
import unittest
from pathlib import Path

from save_data import DEFAULT_PATCHER, ROOT, pokemon_save_address, sign_game_data, symbols


class RegisteredItemTests(unittest.TestCase):
    def test_key_items_stop_at_terminator_or_v8_capacity(self):
        old = symbols(ROOT / "resources/version8/version8.sym")
        new = symbols(ROOT / "resources/version9/version9.sym")
        source = bytearray((ROOT / "tests/verified-saves/MrKat-Save/v8/patched_save.sav").read_bytes())

        def pocket(layout):
            start = pokemon_save_address(layout, "sPlayerData") + layout["wKeyItems"][1] - layout["wPlayerData"][1]
            return slice(start, start + layout["wKeyItemsEnd"][1] - layout["wKeyItems"][1])

        with tempfile.TemporaryDirectory() as directory:
            before, after = Path(directory) / "before.sav", Path(directory) / "after.sav"
            for entries, expected in (
                ([9, 0, 12], [10]),                     # stale bytes after the terminator
                ([9, 255, 12], [10, 13]),               # invalid entry between valid keys
                ([1] * 36 + [2], [1] * 36),             # no room for another item
            ):
                with self.subTest(entries=entries):
                    source[pocket(old)] = bytes(entries).ljust(37, b"\0")
                    sign_game_data(source, old)
                    before.write_bytes(source)
                    subprocess.run([DEFAULT_PATCHER, before, after, "9"], capture_output=True, check=True)
                    self.assertEqual(after.read_bytes()[pocket(new)], bytes(expected).ljust(39, b"\0"))

    def test_shortcuts_follow_key_item_ids(self):
        old = symbols(ROOT / "resources/version8/version8.sym")
        new = symbols(ROOT / "resources/version9/version9.sym")
        source = bytearray((ROOT / "tests/verified-saves/MrKat-Save/v8/patched_save.sav").read_bytes())
        start = pokemon_save_address(old, "wRegisteredItems")
        end = pokemon_save_address(new, "wRegisteredItems")
        with tempfile.TemporaryDirectory() as directory:
            before, after = Path(directory) / "before.sav", Path(directory) / "after.sav"
            for slots, expected in (
                # Empty, Bicycle, Type Chart, Harsh Lure.
                ((0, 0x01, 0x09, 0x1f), (0, 0x01, 0x0a, 0x21)),
                # Squirtbottle, invalid sentinel, last v8 item, unmapped ID.
                ((0x0c, 0xff, 0x24, 0x80), (0x0d, 0, 0x26, 0)),
            ):
                with self.subTest(slots=slots):
                    source[start:start + len(slots)] = bytes(slots)
                    sign_game_data(source, old)
                    before.write_bytes(source)
                    subprocess.run([DEFAULT_PATCHER, before, after, "9"], capture_output=True, check=True)
                    self.assertEqual(after.read_bytes()[end:end + len(expected)], bytes(expected))


if __name__ == "__main__":
    unittest.main()
