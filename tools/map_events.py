#!/usr/bin/env python3
"""Draft EventFlagRange entries by name. Review moved, renamed and reused flags."""

import argparse

from event_flags import load_events


def matching_ranges(before, after):
    """Group adjacent name matches only when both source and destination advance."""
    positions = {name: i for i, name in enumerate(after) if name}
    ranges = []
    for old, name in enumerate(before):
        if name not in positions:
            continue
        new = positions[name]
        if ranges:
            first, last, target = ranges[-1]
            if last + 1 == old and new - old == target - first:
                ranges[-1] = (first, old, target)
                continue
        ranges.append((old, old, new))
    return ranges


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("before")
    parser.add_argument("after")
    parser.add_argument("mode", nargs="?", choices=["list_diff"])
    parser.add_argument("--repo", help="Use an existing Polished Crystal repository offline")
    parser.add_argument("--rename", nargs=2, action="append", default=[], metavar=("OLD", "NEW"),
                        help="Match a renamed event explicitly, even if its old name was reused")
    args = parser.parse_args()
    before, after = (load_events(rev, args.repo) for rev in (args.before, args.after))
    for old, new in args.rename:
        if old not in before or new not in after or new in before:
            parser.error(f"Invalid or ambiguous rename: {old} -> {new}")
        before[before.index(old)] = new
    if args.mode == "list_diff":
        after_names = set(after)
        for index, name in enumerate(before):
            if name and name not in after_names:
                print(f"{index}: {name}")
        return

    print("// Name matches only. Review renames, reused names, defaults and puzzle state.")
    print("static constexpr EventFlagRange ranges[] = {")
    for first, last, target in matching_ranges(before, after):
        shift = f", {target}" if target != first else ""
        label = before[first] if first == last else f"{before[first]} through {before[last]}"
        print(f"\t{{{first}, {last}{shift}}}, // {label}")
    print("};")


if __name__ == "__main__":
    main()
