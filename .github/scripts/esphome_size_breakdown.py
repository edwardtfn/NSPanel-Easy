#!/usr/bin/env python3
"""Break the flash usage of an ESPHome build down by archive, file and symbol.

Run in the build job, right after the build, by esphome_size_breakdown.sh: it
appends to the job summary the largest archives (libraries, ESPHome components),
the largest object files and the largest symbols of libsrc.a (where ESPHome,
this component and the code generated from the YAML lambdas are linked), as
reported by Espressif's esp-idf-size (pinned in
.github/requirements-esp-idf-size.txt). It shows where flash goes, so size work
targets the real contributors.

esphome_size_breakdown.sh finds the build's linker map, runs esp-idf-size with
its CSV output and c++filt (to demangle the symbol names), and writes their
output to files: this script only reads those files and writes the Markdown, so
it starts no process. The tables keep the columns that matter here (total, flash
code, flash data, DRAM), so the size columns never get cut off by a long symbol
name.

Informational only: a table that is missing or cannot be read is reported as not
available. The tables come from the build, so from the PR: every name is
sanitized before it is written to the summary.

Usage:
  esphome_size_breakdown.py names CSV
      Prints the names (first column) of an esp-idf-size CSV table, one per line, for c++filt.

  esphome_size_breakdown.py render --name NAME --tables-dir DIR --summary FILE [--map PATH] [--rows N]
      --name NAME        build name, for the summary heading
      --tables-dir DIR   directory holding the files written by esphome_size_breakdown.sh:
                         archives.csv, files.csv, symbols.csv (missing when not available) and,
                         when c++filt ran, symbol_names.txt with symbol_names_demangled.txt
      --summary FILE     file to append the Markdown to (e.g. $GITHUB_STEP_SUMMARY)
      --map PATH         the linker map used (empty or missing: no linker map was found)
      --rows N           rows kept from each table (default 30)
"""

import argparse
import csv
import sys
from pathlib import Path

COLUMNS = ("Total Size", "Flash Code", "Flash Data", "DRAM")
NAME_LENGTH = 110

# (file written by esphome_size_breakdown.sh, title, whether its names are symbols to demangle)
TABLES = (("archives.csv", "By archive", False),
          ("files.csv", "By file", False),
          ("symbols.csv", "By symbol in libsrc.a (ESPHome, this component and the YAML lambdas)", True))
SYMBOL_NAMES = "symbol_names.txt"
SYMBOL_NAMES_DEMANGLED = "symbol_names_demangled.txt"


def read_table(path):
    """(header, rows) of an esp-idf-size CSV table, or None when it is missing or cannot be read."""
    try:
        with open(path, encoding="utf-8", newline="") as f:
            table = [row for row in csv.reader(f) if row]
    except FileNotFoundError:  # Not written: esphome_size_breakdown.sh already logged why
        return None
    except (OSError, UnicodeDecodeError, csv.Error) as error:
        print(f"{path}: {error}")
        return None
    if len(table) < 2:
        return None
    return table[0], table[1:]


def plain_name(name):
    """A name without the trailing "()" esp-idf-size adds to functions (c++filt would keep it after the name)."""
    return name[:-2] if name.endswith("()") else name


def read_demangled(tables_dir):
    """{mangled name: demangled name} from the files c++filt worked on, or {} when they do not match."""
    try:
        names = (Path(tables_dir) / SYMBOL_NAMES).read_text(encoding="utf-8").splitlines()
        demangled = (Path(tables_dir) / SYMBOL_NAMES_DEMANGLED).read_text(encoding="utf-8").splitlines()
    except (OSError, UnicodeDecodeError):
        return {}
    return dict(zip(names, demangled)) if len(names) == len(demangled) else {}


def sanitize(text):
    """A cell that cannot break the Markdown table nor carry Markdown or HTML out of it.

    Symbol and file names come from the build, so from the PR: characters with a meaning in
    Markdown or HTML are replaced, control characters dropped and the length capped.
    """
    for character, replacement in (("|", "/"), ("`", "'"), ("<", "("), (">", ")"), ("[", "("), ("]", ")"),
                                   ("*", "x"), ("~", "-"), ("\\", "/")):
        text = text.replace(character, replacement)
    text = "".join(character for character in text if character.isprintable())
    return text if len(text) <= NAME_LENGTH else text[: NAME_LENGTH - 3] + "..."


def number(text):
    """A size cell as an integer, or 0."""
    try:
        return int(text.replace(",", "").strip())
    except ValueError:
        return 0


def markdown(header, rows, limit, demangled):
    """The largest rows of a table as Markdown lines, with names demangled when `demangled` has them."""
    indexes = [header.index(column) for column in COLUMNS if column in header]
    shown = sorted(rows, key=lambda row: number(row[indexes[0]]) if indexes else 0, reverse=True)[:limit]
    names = [plain_name(row[0]) for row in shown]
    names = [demangled.get(name, name) for name in names]
    lines = ["| " + " | ".join([header[0], *[header[index] for index in indexes]]) + " |",
             "|" + "---|" + "---:|" * len(indexes)]
    for name, row in zip(names, shown):
        cells = [f"{number(row[index]):,}" for index in indexes]
        lines.append("| " + " | ".join([sanitize(name), *cells]) + " |")
    return lines


def print_names(csv_path):
    """Print the names of a table, without the trailing "()", for c++filt."""
    table = read_table(csv_path)
    if table is None:
        return 1
    for row in table[1]:
        print(plain_name(row[0]))
    return 0


def render(args):
    """Append the breakdown of the tables in args.tables_dir to the summary."""
    lines = [f"### Flash breakdown: {sanitize(args.name)}", ""]
    if not args.map:
        lines.append("No linker map found.")
    else:
        demangled = read_demangled(args.tables_dir)
        for file_name, title, symbols in TABLES:
            table = read_table(Path(args.tables_dir) / file_name)
            if table is None:
                lines += [f"{title}: not available.", ""]
                continue
            header, rows = table
            lines += [f"<details><summary>{title} (largest {args.rows})</summary>", "",
                      *markdown(header, rows, args.rows, demangled if symbols else {}), "", "</details>", ""]
    with open(args.summary, "a", encoding="utf-8") as f:
        f.write("\n".join(lines) + "\n")
    return 0


def main():
    parser = argparse.ArgumentParser(description="Flash usage of an ESPHome build by archive, file and symbol.")
    commands = parser.add_subparsers(dest="command", required=True)
    names = commands.add_parser("names", help="print the names of an esp-idf-size CSV table, for c++filt")
    names.add_argument("csv")
    render_parser = commands.add_parser("render", help="append the breakdown to the job summary")
    render_parser.add_argument("--name", required=True)
    render_parser.add_argument("--tables-dir", required=True)
    render_parser.add_argument("--summary", required=True)
    render_parser.add_argument("--map", default="")
    render_parser.add_argument("--rows", type=int, default=30)
    args = parser.parse_args()
    if args.command == "names":
        return print_names(args.csv)
    return render(args)


if __name__ == "__main__":
    sys.exit(main())
