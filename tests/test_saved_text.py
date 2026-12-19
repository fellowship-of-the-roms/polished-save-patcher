"""Exercise saved text at its historical migration and on already-upgraded inputs."""
import subprocess
import tempfile
import unittest
from pathlib import Path

from save_data import DEFAULT_PATCHER, ROOT, pokemon_save_address, sign_box, sign_game_data, symbols


def address(layout, name):
    if name in ("wPlayerName", "wBackupName", "wRivalName", "wTrendyPhrase"):
        return pokemon_save_address(layout, "sPlayerData") + layout[name][1] - layout["wPlayerData"][1]
    return pokemon_save_address(layout, name)


class SavedTextTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.layouts = {v: symbols(ROOT / f"resources/version{v}/version{v}.sym") for v in (7, 8, 9, 10, 11)}

    def migrate(self, version, target, replacements):
        directory = ROOT / f"tests/verified-saves/MrKat-Save/v{version}"
        filename = "Polished Crystal.sav" if version == 7 else "patched_save.sav"
        data = bytearray((directory / filename).read_bytes())
        for name, raw in replacements.items():
            pos = address(self.layouts[version], name)
            data[pos:pos + len(raw)] = raw
        sign_game_data(data, self.layouts[version])
        with tempfile.TemporaryDirectory() as temp:
            src, dst = Path(temp) / "src.sav", Path(temp) / "dst.sav"
            src.write_bytes(data)
            subprocess.run([DEFAULT_PATCHER, src, dst, str(target)], check=True, capture_output=True)
            return dst.read_bytes()

    def field(self, data, version, name, length):
        pos = address(self.layouts[version], name)
        return data[pos:pos + length]

    def test_default_encodings(self):
        cases = [
            (7, 8, "8d ae 4c 53", "8d ae b3 a7 a8 ad a6 53"),
            (8, 9, "8d ae 4c 53", "8d ae b3 a7 a8 ad a6 53"),
            (9, 10, "8d ae 0d 3f 53", "8d ae b3 a7 a8 ad a6 53"),
            (9, 10, "8f b1 1a ac 53", "8f b1 a8 b2 ac 53"),
            (10, 11, "8d ae 4c 53", "8d ae b3 a7 a8 ad a6 53"),
            (10, 11, "8d ae 0d 3f 53", "8d ae b3 a7 a8 ad a6 53"),
            (10, 11, "8d ae 0b 40 53", "8d ae b3 a7 a8 ad a6 53"),
            (10, 11, "8f b1 1a ac 53", "8f b1 a8 b2 ac 53"),
            (10, 11, "8f b1 2a ac 53", "8f b1 a8 b2 ac 53"),
        ]
        for version, target, old, new in cases:
            with self.subTest(version=version, old=old):
                data = self.migrate(version, target, {"wRivalName": bytes.fromhex("92 a8 ab 1c b1 53"),
                                                      "wTrendyPhrase": bytes.fromhex(old)})
                phrase = bytes.fromhex(new)
                self.assertEqual(self.field(data, target, "wTrendyPhrase", len(phrase)), phrase)
                if target >= 10:
                    self.assertEqual(self.field(data, target, "wRivalName", 7), bytes.fromhex("92 a8 ab b5 a4 b1 53"))
                if target == 11:
                    layout = self.layouts[target]
                    delta = address(layout, "sBackupPlayerData") - address(layout, "sPlayerData")
                    start = address(layout, "wTrendyPhrase") + delta
                    self.assertEqual(data[start:start + len(phrase)], phrase)

        data = self.migrate(10, 11, {"wRivalName": bytes.fromhex("92 a8 ab b5 0e 53")})
        self.assertEqual(self.field(data, 11, "wRivalName", 7), bytes.fromhex("92 a8 ab b5 a4 b1 53"))

    def test_custom_names_and_near_matches(self):
        for version, target in ((9, 10), (10, 11)):
            for rival, phrase in [
                ("83 a0 b6 ad 53 1c f6", "92 a7 a8 ad a4 53 2a f6"),  # Dawn / Shine and stale padding
                ("92 a8 ab 1c b1 a0 53", "8f b1 2a ac a0 53"),  # longer than either default
                ("8f b1 2a ac 53", "92 a8 ab 1c b1 53"),  # match only in the correct field
            ]:
                fields = {"wRivalName": bytes.fromhex(rival), "wTrendyPhrase": bytes.fromhex(phrase)}
                data = self.migrate(version, target, fields)
                for name, expected in fields.items():
                    self.assertEqual(self.field(data, target, name, len(expected)), expected)

    def test_stars_in_plain_and_packed_names(self):
        for version, target in ((7, 8), (8, 9), (9, 10), (10, 11)):
            fields = ["wPlayerName", "wPartyMon6OT", "wPartyMon6Nickname", "wBreedMon1OT",
                      "wMagikarpRecordHoldersName", "sPartyMon6MailBackupAuthor", "sMailbox10Author",
                      "sLinkBattleRecord5Name", "sHallOfFame01Mon1Nickname", "sNewBox1Name", "sBackupNewBox1Name"]
            old = bytes.fromhex("80 f6 53 f6")
            replacements = dict.fromkeys(fields, old)
            replacements["sLinkBattleRecord5ID"] = bytes.fromhex("f6 17")
            replacements["sLinkBattleRecord5Wins"] = bytes.fromhex("00 07")
            mon = bytearray(49)
            mon[0], mon[21] = 25, 1
            mon[32:36] = mon[42:46] = bytes.fromhex("00 76 7b 76")
            replacements["sBoxMons1" if version == 7 else "sBoxMons1A"] = sign_box(mon)
            data = self.migrate(version, target, replacements)
            for name in fields:
                self.assertEqual(self.field(data, target, name, 4), bytes.fromhex("80 ec 53 f6"), name)
            for name in ("sLinkBattleRecord5ID", "sLinkBattleRecord5Wins"):
                self.assertEqual(self.field(data, target, name, 2), replacements[name])
            packed = self.field(data, target, "sBoxMons1A", 49)
            self.assertEqual(packed, sign_box(bytearray(packed)))
            for start in (32, 42):
                self.assertEqual(bytes(c & 0x7f for c in packed[start:start+4]), bytes.fromhex("00 6c 7b 76"))

    def test_invalid_box_is_preserved(self):
        record = bytearray(49)
        record[0], record[32] = 25, 0x76
        invalid = sign_box(record)
        invalid[32] ^= 0x80  # Damage an embedded checksum bit.
        data = self.migrate(10, 11, {"sBoxMons1A": invalid})
        self.assertEqual(self.field(data, 11, "sBoxMons1A", len(invalid)), invalid)

    def test_mail_uses_source_table_and_keeps_custom_spelling(self):
        message = "sPartyMon1MailMessage"
        for version, target, old, new in [
            (7, 8, "4c 4d 53", "0d 3f 4c 53"),
            (9, 10, "3a 53", "b3 c5 53"),
            (10, 11, "b3 c0 b2 53", "b3 c0 b2 53"),
        ]:
            data = self.migrate(version, target, {message: bytes.fromhex(old)})
            expected = bytes.fromhex(new)
            self.assertEqual(self.field(data, target, message, len(expected)), expected)


if __name__ == "__main__":
    unittest.main()
