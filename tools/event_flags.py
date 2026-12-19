"""Read Polished Crystal event layouts without inferring allocation from comments."""

import re
import subprocess
import tempfile
from pathlib import Path


UPSTREAM = "https://github.com/Rangi42/polishedcrystal.git"
EVENT_PATH = "constants/event_flags.asm"


def number(token):
    if token.startswith("$"):
        return int(token[1:], 16)
    return int(token, 10)


def parse_event_flags(source):
    """Return one name per bit, with None for each skipped ID up to NUM_EVENTS."""
    events = []
    names = set()
    started = False
    for line_number, raw in enumerate(source.splitlines(), 1):
        line = raw.partition(";")[0].strip()
        if not line:
            continue
        if not started and line == "const_def":
            started = True
            continue
        if started and re.fullmatch(r"(?:DEF\s+)?NUM_EVENTS\s+EQU\s+const_value", line):
            return events
        directive, *args = line.split()
        if started and directive == "const" and len(args) == 1 and args[0] not in names:
            names.add(args[0])
            events.append(args[0])
        elif started and directive == "const_skip" and len(args) <= 1:
            count = number(args[0]) if args else 1
            if count < 1:
                raise ValueError(f"Invalid event skip on line {line_number}")
            events.extend([None] * count)
        elif started and directive == "const_next" and len(args) == 1:
            index = number(args[0])
            if index < len(events):
                raise ValueError(f"Overlapping events on line {line_number}")
            events.extend([None] * (index - len(events)))
        else:
            raise ValueError(f"Unrecognized or duplicate event on line {line_number}: {line}")
    raise ValueError("Missing NUM_EVENTS")


def load_events(revision, repo=None):
    """Read a local revision, or fetch just the requested revision in a temporary repo."""
    if repo is None:
        with tempfile.TemporaryDirectory() as tmp:
            subprocess.run(["git", "init", "-q", tmp], check=True)
            subprocess.run(["git", "-C", tmp, "fetch", "-q", "--no-tags", "--depth=1",
                            "--", UPSTREAM, revision], check=True)
            return load_events("FETCH_HEAD", Path(tmp))
    return parse_event_flags(subprocess.check_output(
        ["git", "-C", str(repo), "show", "--end-of-options", f"{revision}:{EVENT_PATH}"],
        text=True, encoding="utf-8"))
