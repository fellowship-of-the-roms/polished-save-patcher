#!/usr/bin/env python3

import argparse
import json
import sys
from pathlib import Path

from save_data import DEFAULT_PATCHER, ROOT, convert


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(description="Compare CLI output with the expected patched saves.")
    parser.add_argument(
        "--patcher",
        type=Path,
        default=DEFAULT_PATCHER,
        help="Path to the CLI patcher binary.",
    )
    parser.add_argument(
        "--manifest",
        type=Path,
        default=ROOT / "tests" / "verified_save_manifest.json",
        help="Path to the verified save manifest JSON file.",
    )
    parser.add_argument(
        "--repo-root",
        type=Path,
        default=ROOT,
        help="Repository root used to resolve manifest paths.",
    )
    return parser.parse_args()


def first_diff_offset(expected: bytes, actual: bytes) -> int | None:
    for offset, (expected_byte, actual_byte) in enumerate(zip(expected, actual)):
        if expected_byte != actual_byte:
            return offset
    if len(expected) != len(actual):
        return min(len(expected), len(actual))
    return None


def run_case(case: dict[str, object], patcher: Path, repo_root: Path) -> None:
    case_name = str(case["name"])
    input_path = repo_root / str(case["input"])
    expected_path = repo_root / str(case["expected"])
    expected = expected_path.read_bytes()
    try:
        actual = convert(input_path.read_bytes(), case["target_version"], patcher)
    except AssertionError as error:
        raise AssertionError(f"{case_name}: {error}") from error
    if expected != actual:
        raise AssertionError(
            f"{case_name}: output mismatch at offset {first_diff_offset(expected, actual)}\n"
            f"input={input_path}\nexpected={expected_path}\n"
            f"expected_size={len(expected)} actual_size={len(actual)}"
        )


def main() -> int:
    args = parse_args()
    patcher = Path(args.patcher).resolve()
    manifest_path = Path(args.manifest).resolve()
    repo_root = Path(args.repo_root).resolve()

    if not patcher.is_file():
        print(f"Patcher binary not found: {patcher}", file=sys.stderr)
        return 1

    if not manifest_path.is_file():
        print(f"Verified save manifest not found: {manifest_path}", file=sys.stderr)
        return 1

    cases = json.loads(manifest_path.read_text(encoding="utf-8"))
    if not isinstance(cases, list) or not cases:
        print(f"Verified save manifest is empty: {manifest_path}", file=sys.stderr)
        return 1

    for case in cases:
        run_case(case, patcher, repo_root)
        print(f"PASS {case['name']}")

    print(f"Verified {len(cases)} save cases.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
