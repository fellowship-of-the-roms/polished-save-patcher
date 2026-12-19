#!/usr/bin/env python3
"""Compare group and map numbers for names shared by two ROM revisions."""

import argparse

from rom_source import maps, read


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("before")
    parser.add_argument("after")
    parser.add_argument("format", nargs="?", choices=["unordered_map"])
    parser.add_argument("--repo", help="Use an existing Polished Crystal repository offline")
    parser.add_argument("--changed", action="store_true", help="Skip identical pairs")
    args = parser.parse_args()
    before, after = (maps(read(args.repo, rev, "constants/map_constants.asm"))
                     for rev in (args.before, args.after))
    for name, old in before.items():
        if name not in after or (args.changed and old == after[name]):
            continue
        new = after[name]
        if args.format == "unordered_map":
            print(f"{{{{{old[0]}, {old[1]}}}, {{{new[0]}, {new[1]}}}}},  // {name}")
        else:
            print(f"Branch 1: {(*old, name)} | Branch 2: {(*new, name)}")


if __name__ == "__main__":
    main()
