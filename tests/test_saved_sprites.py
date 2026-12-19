"""Verify persistent sprite assignments against the ROM's variable-sprite slots."""

import unittest

from save_data import address, convert, fixture, layout_for, sign_game_data


class SavedSpriteTests(unittest.TestCase):
    def patch_sprites(self, version, target, sprites, decorations=None):
        before, after = layout_for(version), layout_for(target)
        data = fixture(version)
        start = address(before, "wVariableSprites")
        self.assertEqual(len(sprites), (10 if version == 7 else 11))
        data[start:start + len(sprites)] = bytes(sprites)
        if version == 7:
            data[address(before, "wEnteredMapFromContinue")] = 2
        if decorations:
            deco = address(before, "wDecoConsole")
            data[deco:deco + 4] = bytes(decorations)
        sign_game_data(data, before)
        result = convert(data, target)
        start = address(after, "wVariableSprites")
        end = address(after, "wStatusFlags3")
        self.assertEqual(end - start, 11)
        if version == 7:
            self.assertEqual(result[address(after, "wEnteredMapFromContinue")], 2)
        return result[start:end]

    def test_janine_disguises_post_badge_trainers_and_copycat(self):
        # Gym 1-4, Copycat, the Fuchsia Center impersonator and the link trainer.
        cases = (
            ("1c 1c 1c 1c 73 64 00", "1c 1c 1c 1c 74 65 00"),
            ("64 64 64 86 73 64 00", "65 65 65 87 74 65 00"),
            ("73 73 7a 86 c6 1c c6", "74 74 7b 87 c7 1c c7"),
        )
        for version in range(7, 11):
            for old, new in cases:
                source = bytes(4) + bytes.fromhex(old)
                expected = bytes(4) + bytes.fromhex(new)
                for target in range(version + 1, 12):
                    with self.subTest(version=version, target=target, old=old):
                        result = self.patch_sprites(version, target, source[:10] if version == 7 else source)
                        wanted = expected if target >= 10 else source
                        self.assertEqual(result, wanted[:10] + b"\0" if version == 7 else wanted)
        # A native v10 save has already made all these changes.
        for _, new in cases:
            expected = bytes(4) + bytes.fromhex(new)
            self.assertEqual(self.patch_sprites(10, 11, expected), expected)

    def test_previous_doll_ids_and_new_link_slot(self):
        for version in range(7, 11):
            source = bytes.fromhex("00 f1 f2 00") + bytes(6 if version == 7 else 7)
            self.assertEqual(self.patch_sprites(version, version + 1, source),
                             bytes.fromhex("00 f0 f1 00") + bytes(7))

    def test_ambiguous_decorations_and_generic_icon(self):
        # The old N64 ID is the new SNES ID. Big dolls and trophies also overlap.
        for choices, old, new in (
            ("16 21 3d 1b", "b6 a9 bb ab", "b7 aa bc ac"),
            ("17 3e 21 1c", "b7 ba a9 ad", "b8 bb aa ae"),
            ("18 3d 3e 1d", "b8 bb ba ac", "b9 bc bb ad"),
            ("19 1f 20 00", "b9 f0 f1 00", "ba f0 f1 00"),
        ):
            deco = bytes.fromhex(choices)
            original, fixed = (bytes.fromhex(value) + bytes(7) for value in (old, new))
            for version, source in ((9, original), (10, original), (10, fixed)):
                with self.subTest(version=version, source=source, choices=choices):
                    self.assertEqual(self.patch_sprites(version, 11, source, deco), fixed)
        self.assertEqual(self.patch_sprites(10, 11, [0xef] * 11), bytes([0xee] * 11))


if __name__ == "__main__":
    unittest.main()
