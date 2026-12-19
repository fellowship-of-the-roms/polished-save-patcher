"""Check all four Select-menu shortcuts across the v8 to v9 key-item insertions."""

import unittest

from save_data import address, convert, fixture, layout_for, sign_game_data


class RegisteredItemTests(unittest.TestCase):
    def test_key_items_stop_at_terminator_or_v8_capacity(self):
        old = layout_for(8)
        new = layout_for(9)
        source = fixture(8)

        def pocket(layout):
            return slice(address(layout, "wKeyItems"), address(layout, "wKeyItemsEnd"))

        for entries, expected in (
            ([9, 0, 12], [10]),                     # stale bytes after the terminator
            ([9, 255, 12], [10, 13]),               # invalid entry between valid keys
            ([1] * 36 + [2], [1] * 36),             # no room for another item
        ):
            with self.subTest(entries=entries):
                source[pocket(old)] = bytes(entries).ljust(37, b"\0")
                sign_game_data(source, old)
                self.assertEqual(convert(source, 9)[pocket(new)], bytes(expected).ljust(39, b"\0"))

    def test_shortcuts_follow_key_item_ids(self):
        old = layout_for(8)
        new = layout_for(9)
        source = fixture(8)
        start = address(old, "wRegisteredItems")
        end = address(new, "wRegisteredItems")
        for slots, expected in (
            # Empty, Bicycle, Type Chart, Harsh Lure.
            ((0, 0x01, 0x09, 0x1f), (0, 0x01, 0x0a, 0x21)),
            # Squirtbottle, invalid sentinel, last v8 item, unmapped ID.
            ((0x0c, 0xff, 0x24, 0x80), (0x0d, 0, 0x26, 0)),
        ):
            with self.subTest(slots=slots):
                source[start:start + len(slots)] = bytes(slots)
                sign_game_data(source, old)
                self.assertEqual(convert(source, 9)[end:end + len(expected)], bytes(expected))


if __name__ == "__main__":
    unittest.main()
