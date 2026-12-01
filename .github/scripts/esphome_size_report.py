#!/usr/bin/env python3
"""Markdown report with the RAM and flash usage of ESPHome builds.

The sizes come from the JSON files that the build jobs write with
esphome_size_guard.py --output and upload as artifacts, one per build:

  {"name": "Basic (IDF) (latest)", "flash_used": 1066089, "flash_total": 1835008, "ram_used": 40308}

The list of builds comes from the jobs of the run, so a build that failed
before it wrote its sizes is reported as failed, and one without sizes as n/a.

With --baseline, each size also shows its change against the sizes of the PR's
target branch, from the file that esphome_size_baseline.py keeps on the metrics
branch (esphome_build_sizes/<branch>.json):

  {"commit": "<sha>", "builds": {"Basic (IDF)": {"flash_used": 1066089, "flash_total": 1835008, "ram_used": 40308}}}

The artifacts may come from PRs from forks, so they are untrusted: only numbers
are taken from them, build names are reduced to a safe set of characters, and
the number and the size of the files read are limited.

Usage:
  esphome_size_report.py JOBS SIZES_DIR [--baseline FILE --baseline-branch NAME] [--output FILE]

  JOBS                    tab-separated file, one line per job: conclusion, job name
  SIZES_DIR               directory with the JSON files of the builds (searched recursively)
  --baseline FILE         sizes of the target branch; a missing or invalid file shows no changes
  --baseline-branch NAME  target branch, for the note under the table
  --output FILE           write the report to FILE instead of printing it
"""

import argparse
import json
import re
import sys
from pathlib import Path

SUFFIX = " (latest)"
MAX_FILES = 200
MAX_FILE_BYTES = 4096
MAX_SIZE = 1 << 32
MAX_BASELINE_BYTES = 65536
KB = 1000  # Bytes per kB in the changes


def safe_name(name):
    """Job name reduced to characters that cannot break the Markdown table."""
    name = name.strip()
    if name.endswith(SUFFIX):
        name = name[: -len(SUFFIX)]
    return re.sub(r"[^A-Za-z0-9 ._()+-]", "", name)[:80] or "unnamed"


def size(value):
    """A size in bytes as a positive integer, or None."""
    if isinstance(value, bool) or not isinstance(value, int) or not 0 < value < MAX_SIZE:
        return None
    return value


def load_sizes(sizes_dir):
    """{safe build name: {"flash_used", "flash_total", "ram_used"}} from the JSON files under sizes_dir."""
    sizes = {}
    for path in sorted(Path(sizes_dir).rglob("*.json"))[:MAX_FILES]:
        try:
            if not path.is_file() or path.is_symlink() or path.stat().st_size > MAX_FILE_BYTES:
                continue
            data = json.loads(path.read_text(encoding="utf-8", errors="replace"))
        except (OSError, ValueError):
            continue
        if not isinstance(data, dict) or not isinstance(data.get("name"), str):
            continue
        sizes[safe_name(data["name"])] = {key: size(data.get(key)) for key in ("flash_used", "flash_total", "ram_used")}
    return sizes


def load_baseline(path):
    """({safe build name: sizes}, commit) from the baseline file, or ({}, None) when missing or invalid."""
    try:
        file = Path(path)
        if not file.is_file() or file.is_symlink() or file.stat().st_size > MAX_BASELINE_BYTES:
            return {}, None
        data = json.loads(file.read_text(encoding="utf-8", errors="replace"))
    except (OSError, ValueError):
        return {}, None
    if not isinstance(data, dict) or not isinstance(data.get("builds"), dict):
        return {}, None
    builds = {}
    for name, sizes in list(data["builds"].items())[:MAX_FILES]:
        if isinstance(name, str) and isinstance(sizes, dict):
            builds[safe_name(name)] = {key: size(sizes.get(key)) for key in ("flash_used", "flash_total", "ram_used")}
    commit = data.get("commit")
    commit = commit[:7] if isinstance(commit, str) and re.fullmatch(r"[0-9a-f]{7,40}", commit) else None
    return builds, commit


def kb_change(delta):
    """A change in bytes as signed kB, e.g. "+7.2 kB"."""
    return f"{delta / KB:+.1f} kB"


def flash_change(build, base):
    """Change of the flash usage against the baseline, e.g. " (+0.4 pp, +7.2 kB)", or "" without a baseline."""
    if base is None:
        return ""
    if base["flash_used"] is None or base["flash_total"] is None:
        return " (new)"
    delta = build["flash_used"] - base["flash_used"]
    if delta == 0 and build["flash_total"] == base["flash_total"]:
        return " (no change)"
    points = 100 * build["flash_used"] / build["flash_total"] - 100 * base["flash_used"] / base["flash_total"]
    return f" ({points:+.1f} pp, {kb_change(delta)})"


def ram_change(build, base):
    """Change of the static RAM usage against the baseline, e.g. " (+0.1 kB)", or "" without a baseline."""
    if base is None:
        return ""
    if base["ram_used"] is None:
        return " (new)"
    delta = build["ram_used"] - base["ram_used"]
    return " (no change)" if delta == 0 else f" ({kb_change(delta)})"


def flash_cell(build, base=None):
    """Table cell with the flash usage, relative to the app partition, and its change against the baseline."""
    if not build or build["flash_used"] is None or build["flash_total"] is None:
        return "n/a"
    return f"{100 * build['flash_used'] / build['flash_total']:.1f}%{flash_change(build, base)}"


def ram_cell(build, base=None):
    """Table cell with the static RAM usage, in kB, and its change against the baseline."""
    if not build or build["ram_used"] is None:
        return "n/a"
    return f"{build['ram_used'] / KB:.1f} kB{ram_change(build, base)}"


def report(jobs_path, sizes_dir, baseline_path=None, baseline_branch=None):
    sizes = load_sizes(sizes_dir)
    baseline, baseline_commit = load_baseline(baseline_path) if baseline_path else ({}, None)
    # A build missing from a valid baseline is new; without a baseline, no changes are shown
    missing = {"flash_used": None, "flash_total": None, "ram_used": None} if baseline else None
    rows = []
    with open(jobs_path, encoding="utf-8", errors="replace") as f:
        for line in f:
            parts = line.rstrip("\n").split("\t", 1)
            if len(parts) != 2:
                continue
            conclusion, name = parts
            build = sizes.get(safe_name(name))
            if build is None and conclusion != "success":
                rows.append((safe_name(name), "build failed", "build failed"))
            else:
                # A build over the size limit fails after its sizes were written, so they are still shown
                base = baseline.get(safe_name(name), missing)
                rows.append((safe_name(name), ram_cell(build, base), flash_cell(build, base)))

    lines = ["### ESPHome build sizes (ESPHome latest)", ""]
    if not rows:
        lines.append("No ESPHome builds ran for this commit.")
        return "\n".join(lines) + "\n"
    lines += ["| Build | Static RAM | Flash |", "|---|---:|---:|"]
    lines += [f"| {name} | {ram} | {flash} |" for name, ram, flash in sorted(rows, key=lambda row: row[0].lower())]
    lines += ["", "Flash is relative to the app partition. Static RAM is the data and BSS of the firmware, "
                  "without the heap used at run time. Builds with ESPHome dev are not included."]
    branch = re.sub(r"[^A-Za-z0-9._/-]", "", baseline_branch or "")[:60] or "the target branch"
    if baseline:
        at = f" at `{baseline_commit}`" if baseline_commit else ""
        lines += ["", f"Changes are against `{branch}`{at}, in percentage points (pp) of the app partition "
                      f"and in kB (1 kB = 1,000 bytes). They also include any change of ESPHome latest since then."]
    elif baseline_path:
        lines += ["", f"No sizes of `{branch}` to compare with yet."]
    return "\n".join(lines) + "\n"


def main():
    parser = argparse.ArgumentParser(description="RAM and flash usage of ESPHome builds.")
    parser.add_argument("jobs")
    parser.add_argument("sizes_dir")
    parser.add_argument("--baseline", help="sizes of the target branch (JSON), to show the changes against it")
    parser.add_argument("--baseline-branch", help="name of the target branch, for the note under the table")
    parser.add_argument("--output", help="write the report to this file instead of printing it")
    args = parser.parse_args()

    text = report(args.jobs, args.sizes_dir, args.baseline, args.baseline_branch)
    if args.output:
        with open(args.output, "w", encoding="utf-8") as f:
            f.write(text)
    else:
        print(text, end="")
    return 0


if __name__ == "__main__":
    sys.exit(main())
