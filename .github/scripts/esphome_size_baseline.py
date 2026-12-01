#!/usr/bin/env python3
"""Update the file with the sizes of the ESPHome builds of dev.

Run by esphome_build.yml after a push to dev (or a manual run on dev), once the
builds with ESPHome latest are done. The file is kept on the metrics branch
(esphome_build_sizes/dev.json, see metrics_branch_update.sh), and copied to
main.json by versioning.yml at each release, so the PR comment
(esphome_size_report.py --baseline) can show the changes of a PR against the
sizes of its target branch:

  {"commit": "<sha>", "builds": {"Basic (IDF)": {"flash_used": 1066089, "flash_total": 1835008, "ram_used": 40308}}}

"commit" is the commit all the sizes were measured on. esphome_build.yml also
uses it to decide whether a push to dev changed the firmware since then.

The builds are those of the jobs of the run. The file is only written when every
build has its flash sizes, so it never mixes sizes measured on different commits:
when a build has none (it failed before measuring, timed out, or its artifact
could not be downloaded), the file is left as it is and a warning is printed, and
the next push to dev that changes the firmware, or a manual run, measures again.
A missing static RAM size (null) does not prevent the update.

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

from esphome_size_report import load_sizes, safe_name  # Same parsing as the PR comment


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
    builds = {}
    incomplete = []
    for name in sorted(names, key=str.lower):
        build = sizes.get(name)
        if build is None or build["flash_used"] is None or build["flash_total"] is None:
            incomplete.append(name)
        else:
            builds[name] = build
    if incomplete:
        print(f"::warning title=Build sizes::No sizes for {', '.join(incomplete)}: "
              f"the sizes of dev are not updated (the next build of dev measures again)")
        return 0

    path = Path(args.baseline)
    text = json.dumps({"commit": args.commit, "builds": builds}, indent=2) + "\n"
    if path.is_file() and path.read_text(encoding="utf-8", errors="replace") == text:
        print("Sizes and commit unchanged: file unchanged")
        return 0
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(text, encoding="utf-8")
    print(f"Sizes of {len(builds)} builds, measured on {args.commit[:7]}, written to {path}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
