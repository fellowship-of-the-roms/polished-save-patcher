#!/usr/bin/env python3
"""Print unused event IDs, including the tail reserved by const_next."""

import argparse

from event_flags import load_events


def unused_events(events):
    return [i for i, name in enumerate(events) if name is None]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("revision")
    parser.add_argument("--repo", help="Use an existing Polished Crystal repository offline")
    args = parser.parse_args()
    unused = unused_events(load_events(args.revision, args.repo))
    print(f"// {len(unused)} reserved IDs in {args.revision} (excludes byte padding)")
    print("constexpr unsigned unusedEventIndexes[] = {")
    for i in range(0, len(unused), 10):
        print("\t" + ", ".join(map(str, unused[i:i + 10])) + ",")
    print("};")


if __name__ == "__main__":
    main()
