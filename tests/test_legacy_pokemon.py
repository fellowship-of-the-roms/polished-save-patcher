"""Exercise v7's move-dependent Pikachu conversion in both stored record formats."""

import subprocess
import tempfile
import unittest
from pathlib import Path

from save_data import BOX_MON_SIZE, DEFAULT_PATCHER, ROOT, sign_box, symbols


PARTY_MON_SIZE = 48
FORM_OFFSET = 21
EGG_AND_GENDER_FLAGS = 0xc0
PIKACHU = 25
SURF, FLY = 0x39, 0x13
PLAIN_FORM, FLY_FORM, SURF_FORM = 1, 2, 3
FLY_PIKACHU_DEX_ID, SURF_PIKACHU_DEX_ID = 0x143, 0x144


class PikachuMigrationTests(unittest.TestCase):
    def test_plain_surf_and_fly_evidence(self):
        old = symbols(ROOT / "resources/version7/version7.sym")
        new = symbols(ROOT / "resources/version8/version8.sym")

        def address(layout, name):
            bank, offset = layout[name]
            if name.startswith("w"):
                return address(layout, "sPokemonData") + offset - layout["wPokemonData"][1]
            return bank * 0x2000 + offset - 0xa000

        def migrate(moves, boxed):
            source = bytearray(next((ROOT / "tests/verified-saves/MrKat-Save/v7").glob("*.sav")).read_bytes())
            party = address(old, "wPartyMon1")
            box = address(old, "sBoxMons1")
            source[party] = 0
            source[box:box + BOX_MON_SIZE] = bytes(BOX_MON_SIZE)
            if moves is not None:
                record = bytearray(BOX_MON_SIZE if boxed else PARTY_MON_SIZE)
                record[0] = PIKACHU
                record[2:6] = bytes(moves)
                record[FORM_OFFSET] = EGG_AND_GENDER_FLAGS | PLAIN_FORM
                start = box if boxed else party
                source[start:start + len(record)] = sign_box(record) if boxed else record
            for first, end, checksum in (("sGameData", "sGameDataEnd", "sChecksum"),
                                         ("sBackupGameData", "sBackupGameDataEnd", "sBackupChecksum")):
                total = sum(source[address(old, first):address(old, end)]) & 0xffff
                offset = address(old, checksum)
                source[offset:offset + 2] = total.to_bytes(2, "little")
            with tempfile.TemporaryDirectory() as directory:
                before, after = Path(directory) / "in.sav", Path(directory) / "out.sav"
                before.write_bytes(source)
                subprocess.run([DEFAULT_PATCHER, before, after, "8"], check=True, capture_output=True)
                return after.read_bytes()

        control = migrate(None, False)
        for boxed in (False, True):
            for moves, form, dex_id in (((1, 2, 3, 4), PLAIN_FORM, PIKACHU if boxed else None),
                                        ((1, SURF, FLY, 4), SURF_FORM, SURF_PIKACHU_DEX_ID),
                                        ((1, FLY, SURF, 4), FLY_FORM, FLY_PIKACHU_DEX_ID)):
                with self.subTest(boxed=boxed, moves=moves):
                    result = migrate(moves, boxed)
                    mon = address(new, "sBoxMons1A" if boxed else "wPartyMon1")
                    self.assertEqual(result[mon + FORM_OFFSET], EGG_AND_GENDER_FLAGS | form)
                    for name in ("wPokedexSeen", "wPokedexCaught"):
                        start = address(new, name)
                        end = address(new, name.replace("wPokedex", "wEndPokedex"))
                        expected = bytearray(control[start:end])
                        if dex_id is not None:
                            bit = dex_id - 1
                            expected[bit // 8] |= 1 << (bit % 8)
                        self.assertEqual(result[start:end], expected)


if __name__ == "__main__":
    unittest.main()
