"""Check the ROM table tools against RGBDS layout edge cases."""

import sys
import unittest

from save_data import ROOT

sys.path.insert(0, str(ROOT / "tools"))
from event_flags import parse_event_flags
from map_events import matching_ranges
from rom_source import maps
from unused_events import unused_events


class MapToolTests(unittest.TestCase):
    def test_maps_use_one_based_group_and_map_numbers(self):
        source = """MACRO map_const
        ENDM
        newgroup
        map_const A, 4, 4
        ; map_const REMOVED, 3, 2
        map_const B, 2, 3
        newgroup ; test
        map_const C, 2, 2"""
        self.assertEqual(maps(source), {"A": (1, 1), "B": (1, 2), "C": (2, 1)})
        for invalid in ("map_const M, 1, 2", source + "\nmap_const B, 2, 2", source + "\nmap_const"):
            with self.subTest(invalid=invalid), self.assertRaises(ValueError):
                maps(invalid)


class EventToolTests(unittest.TestCase):
    def test_gaps_do_not_depend_on_comments(self):
        events = parse_event_flags("""
            const_def
            const EVENT_A
            const_skip ; EVENT_RETIRED
            const_skip 2 ; unused
            const EVENT_B
            const_skip
            const_next $08 ; leave space
            const EVENT_C
            const_next 10
            DEF NUM_EVENTS EQU const_value
        """)
        self.assertEqual(len(events), 10)
        self.assertEqual(unused_events(events), [1, 2, 3, 5, 6, 7, 9])
        self.assertEqual((events[0], events[4], events[8]), ("EVENT_A", "EVENT_B", "EVENT_C"))

    def test_match_both_sides_of_a_range(self):
        before = parse_event_flags("const_def\nconst A\nconst B\nconst C\nconst_skip\nconst D\n"
                                   "const E\nconst F\nNUM_EVENTS EQU const_value")
        after = ["A", "X", "B", "C", "D", None, "F", "E"]
        self.assertEqual(matching_ranges(before, after),
                         [(0, 0, 0), (1, 2, 2), (4, 4, 4), (5, 5, 7), (6, 6, 6)])

    def test_unrecognized_layouts_fail_instead_of_shifting_bits(self):
        for line in ("const_next 0", "const A", "const_skip -1", "const_shift", "IF FLAG"):
            with self.subTest(line=line), self.assertRaises(ValueError):
                parse_event_flags(f"const_def\nconst A\n{line}\nDEF NUM_EVENTS EQU const_value")
        with self.assertRaises(ValueError):
            parse_event_flags("const_def\nconst A")


if __name__ == "__main__":
    unittest.main()
