"""Check all four Select-menu shortcuts across the v8 to v9 key-item insertions."""

import subprocess
import tempfile
import unittest
from pathlib import Path

from save_data import DEFAULT_PATCHER, ROOT, pokemon_save_address, sign_game_data, symbols


class RegisteredItemTests(unittest.TestCase):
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
