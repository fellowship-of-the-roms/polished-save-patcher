"""Read named revisions and map indexes for the save migration tools."""

import re
import subprocess
import tempfile


UPSTREAM = "https://github.com/Rangi42/polishedcrystal.git"


def read(repo, revision, path):
    """Read from a local checkout, or fetch one revision without a working tree."""
    if repo is None:
        with tempfile.TemporaryDirectory() as tmp:
            subprocess.run(["git", "init", "-q", tmp], check=True)
            subprocess.run(["git", "-C", tmp, "fetch", "-q", "--no-tags", "--depth=1",
                            "--", UPSTREAM, revision], check=True)
            return read(tmp, "FETCH_HEAD", path)
    return subprocess.check_output(
        ["git", "-C", str(repo), "show", "--end-of-options", f"{revision}:{path}"],
        text=True, encoding="utf-8")


def maps(source):
    """Number maps in declaration order, restarting at one for each new group."""
    group = number = 0
    result = {}
    for line in source.splitlines():
        line = line.partition(";")[0]
        if re.match(r"\s*newgroup\b", line):
            group += 1
            number = 0
        elif re.match(r"\s*map_const\b", line):
            match = re.match(r"\s*map_const\s+(\w+)\s*,", line)
            if not match or not group or match[1] in result:
                raise ValueError(f"Invalid or duplicate map in {line.strip()}")
            number += 1
            result[match[1]] = (group, number)
    if not result:
        raise ValueError("Missing map constants")
    return result
