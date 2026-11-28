#!/usr/bin/env python3
"""Update the file with the sizes of the ESPHome builds of dev.

Run by esphome_build.yml after a push to dev (or a manual run on dev), once the
builds with ESPHome latest are done. The file is committed to dev, and reaches
main with each release, so the PR comment (esphome_size_report.py --baseline)
can show the changes of a PR against the sizes of its target branch:

  {"commit": "<sha>", "builds": {"Basic (IDF)": {"flash_used": 1066089, "flash_total": 1835008, "ram_used": 40308}}}

The builds are those of the jobs of the run. A build without new sizes (failed
before it wrote them) keeps the sizes of the file, and builds no longer in the
run are dropped. The file is only rewritten when a size changed, so a push that
changes no size adds no commit; "commit" is the commit the sizes were measured on.

Usage:
  esphome_size_baseline.py JOBS SIZES_DIR BASELINE COMMIT

  JOBS       tab-separated file, one line per job: conclusion, job name
  SIZES_DIR  directory with the JSON files of the builds (searched recursively)
  BASELINE   the file to update (created when missing)
  COMMIT     commit the builds were made from

Prints whether the file changed.
"""

import argparse
import json
import re
import sys
from pathlib import Path

from esphome_size_report import load_baseline, load_sizes, safe_name  # Same parsing as the PR comment


def main():
    parser = argparse.ArgumentParser(description="Update the file with the sizes of the ESPHome builds of dev.")
    parser.add_argument("jobs")
    parser.add_argument("sizes_dir")
    parser.add_argument("baseline")
    parser.add_argument("commit")
    args = parser.parse_args()

    if not re.fullmatch(r"[0-9a-f]{40}", args.commit):
        print(f"ERROR: invalid commit '{args.commit}'")
        return 1

    names = []
    with open(args.jobs, encoding="utf-8", errors="replace") as f:
        for line in f:
            parts = line.rstrip("\n").split("\t", 1)
            if len(parts) == 2 and safe_name(parts[1]) not in names:
                names.append(safe_name(parts[1]))
    if not names:
        print("No builds with ESPHome latest in this run: file unchanged")
        return 0

    sizes = load_sizes(args.sizes_dir)
    previous, _ = load_baseline(args.baseline)
    builds = {}
    for name in sorted(names, key=str.lower):
        build = sizes.get(name)
        if build is None or None in build.values():
            build = previous.get(name)  # No new sizes: keep the measured ones, if any
        if build is not None and None not in build.values():
            builds[name] = build

    if builds == previous:
        print("Sizes unchanged: file unchanged")
        return 0
    path = Path(args.baseline)
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps({"commit": args.commit, "builds": builds}, indent=2) + "\n", encoding="utf-8")
    print(f"Sizes of {len(builds)} builds written to {path}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
