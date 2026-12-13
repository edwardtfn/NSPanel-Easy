#!/usr/bin/env python3
"""
Tests of the dynamic translations engine (`dynamic_translations` substitution).

Two parts, each run where its requirements are available:

  validator
      Unit tests of the configuration validation in components/nspanel_easy/__init__.py: the accepted forms
      (quoted and unquoted on/off, numbers, the text a substitution turns a boolean into), the sorting of the
      table and every error message. Requires ESPHome (`pip install esphome`), as the component imports it.
      Run by .github/workflows/validate_python.yml.

  table SEARCH_DIR
      End-to-end test of the code generation and the lookup: takes the table ESPHome generated in main.cpp
      for the Customizations build (found under SEARCH_DIR/.esphome/build), checks it holds exactly the
      entries of the sample in .test/esphome_common_customizations.yaml, in order, then compiles it with
      components/nspanel_easy/translations.cpp for the host and runs the lookups (matches, misses, invalid
      arguments, fallbacks), once with the table and once without it (no substitution). Requires g++ (C++17)
      on the host. Run by .github/workflows/esphome_build.yml after the Customizations build.

Usage:
  dynamic_translations_tests.py validator
  dynamic_translations_tests.py table .test

Exit code: 0 when every test passes, 1 otherwise.
"""

import os
import re
import subprocess
import sys
import tempfile

REPO_ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
COMPONENT_DIR = os.path.join(REPO_ROOT, "components", "nspanel_easy")
TRANSLATIONS_CPP = os.path.join(COMPONENT_DIR, "translations.cpp")

# The sample in .test/esphome_common_customizations.yaml, as the firmware must hold it: sorted by entity ID
# and state (UTF-8 bytes), with unquoted `on` mapped back to the state. Keep both in sync.
CUSTOMIZATIONS_TABLE = [
    ("binary_sensor.office_door", "off", "Fechada"),
    ("binary_sensor.office_door", "on", "Aberta"),
    ("select.room_mode", "1", "One"),
    ("select.room_mode", "cool", "制冷"),
    ("select.room_mode", "fan_only", 'Fan "only" \\ test'),
]

# Lookups that must find nothing, with or without the table
MISSES = [
    ("select.room_mode", "heat"),           # State without a translation
    ("select.room_mode", "Cool"),           # States are case-sensitive
    ("select.room_mode_2", "cool"),         # Other entity sharing the prefix
    ("select.room", "cool"),                # Prefix of a translated entity
    ("binary_sensor.office_door", "True"),  # Booleans are mapped at build time only
    ("a.b", "on"),                          # Entity before the first one in the table
    ("zone.home", "on"),                    # Entity after the last one in the table
    ("", ""),
]


# ---------------------------------------------------------------------------
# validator
# ---------------------------------------------------------------------------

def run_validator_tests() -> int:
    """Run the unit tests of `_validate_dynamic_translations`.

    Returns:
        Number of failed tests.
    """
    sys.path.insert(0, os.path.join(REPO_ROOT, "components"))
    import esphome.config_validation as cv  # noqa: E402 (ESPHome is only needed by this part)
    import nspanel_easy  # noqa: E402

    validate = nspanel_easy._validate_dynamic_translations
    failures = 0

    def expect(name, value, expected):
        nonlocal failures
        try:
            result = validate(value)
        except cv.Invalid as err:
            print(f"FAIL {name}: unexpected error: {err}")
            failures += 1
            return
        if result != expected:
            print(f"FAIL {name}: got {result!r}, expected {expected!r}")
            failures += 1
            return
        print(f"ok   {name}")

    def expect_error(name, value, message):
        nonlocal failures
        try:
            result = validate(value)
        except cv.Invalid as err:
            if message not in str(err):
                print(f"FAIL {name}: error {str(err)!r} does not contain {message!r}")
                failures += 1
                return
            print(f"ok   {name}")
            return
        print(f"FAIL {name}: no error, got {result!r}")
        failures += 1

    # Accepted forms
    expect("empty mapping disables it", {}, [])
    expect("None disables it", None, [])
    expect("empty text disables it", "", [])
    expect("quoted states", {"binary_sensor.door": {"on": "Aberta", "off": "Fechada"}},
           [("binary_sensor.door", "off", "Fechada"), ("binary_sensor.door", "on", "Aberta")])
    expect("unquoted on/off (booleans)", {"binary_sensor.door": {True: "Aberta", False: "Fechada"}},
           [("binary_sensor.door", "off", "Fechada"), ("binary_sensor.door", "on", "Aberta")])
    expect("booleans as passed on by a substitution", {"binary_sensor.door": {"True": "Aberta", "False": "Fechada"}},
           [("binary_sensor.door", "off", "Fechada"), ("binary_sensor.door", "on", "Aberta")])
    expect("quoted boolean-like states are kept", {"select.answer": {"yes": "Sim", "no": "Não"}},
           [("select.answer", "no", "Não"), ("select.answer", "yes", "Sim")])
    expect("numeric states and texts", {"select.speed": {1: "One", 2.5: 3}},
           [("select.speed", "1", "One"), ("select.speed", "2.5", "3")])
    expect("UTF-8 states and texts", {"select.mode": {"制冷": "Cooling", "heat": "制热"}},
           [("select.mode", "heat", "制热"), ("select.mode", "制冷", "Cooling")])
    expect("sorted by entity ID, then state", {"z.b": {"b": "1", "a": "2"}, "a.b": {"x": "3"}},
           [("a.b", "x", "3"), ("z.b", "a", "2"), ("z.b", "b", "1")])
    expect("sorted by bytes, as strcmp", {"select.x": {"a": "1", "B": "2", "_": "3"}},
           [("select.x", "B", "2"), ("select.x", "_", "3"), ("select.x", "a", "1")])

    # Errors
    expect_error("not a mapping", ["select.x"], "must be a mapping")
    expect_error("entity ID without domain", {"room_mode": {"a": "b"}}, "not a valid entity ID")
    expect_error("entity ID with uppercase", {"Select.Room": {"a": "b"}}, "not a valid entity ID")
    expect_error("entity ID with trailing newline", {"select.x\n": {"a": "b"}}, "not a valid entity ID")
    expect_error("entity ID with two dots", {"select.x.y": {"a": "b"}}, "not a valid entity ID")
    expect_error("entity without states", {"select.x": {}}, "must map its states to texts")
    expect_error("states as a list", {"select.x": ["a"]}, "must map its states to texts")
    expect_error("empty state", {"select.x": {"": "b"}}, "Invalid state")
    expect_error("state defined twice", {"select.x": {True: "a", "on": "b"}}, "defined twice")
    expect_error("boolean text", {"select.x": {"a": True}}, "quote the text")
    expect_error("boolean text from a substitution", {"select.x": {"a": "False"}}, "quote the text")
    expect_error("empty text", {"select.x": {"a": ""}}, "non-empty text")
    expect_error("missing text", {"select.x": {"a": None}}, "non-empty text")
    expect_error("text as a mapping", {"select.x": {"a": {"b": "c"}}}, "non-empty text")

    return failures


# ---------------------------------------------------------------------------
# table
# ---------------------------------------------------------------------------

def c_string(text: str) -> str:
    """Return `text` as a C string literal (octal escapes for every byte that is not plain ASCII)."""
    out = []
    for byte in text.encode("utf-8"):
        char = chr(byte)
        if 0x20 <= byte < 0x7F and char not in '"\\?':
            out.append(char)
        else:
            out.append(f"\\{byte:03o}")
    return '"' + "".join(out) + '"'


def find_generated_table(search_dir: str) -> str:
    """Return the block that defines the table in the generated main.cpp.

    Args:
        search_dir: Directory of the test YAML, holding the `.esphome/build` output.

    Returns:
        The C++ text from the opening of the namespace block to its closing comment.

    Raises:
        SystemExit: When no main.cpp, or no table in it, is found.
    """
    build_dir = os.path.join(search_dir, ".esphome", "build")
    for root, _dirs, files in os.walk(build_dir):
        if "main.cpp" in files and os.path.basename(root) == "src":
            with open(os.path.join(root, "main.cpp"), encoding="utf-8") as file:
                source = file.read()
            match = re.search(
                r"namespace esphome::nspanel_easy \{\nconst DynamicTranslation DYNAMIC_TRANSLATIONS\[\] = \{.*?"
                r"\}  // namespace esphome::nspanel_easy",
                source, re.DOTALL)
            if match is None:
                sys.exit(f"No dynamic translations table in {os.path.join(root, 'main.cpp')}")
            return match.group(0)
    sys.exit(f"No generated main.cpp under {build_dir}")


def decode_c_string(literal: str) -> str:
    """Decode a C string literal as written by ESPHome's `cpp_string_escape`."""
    raw = bytearray()
    body = literal[1:-1]
    i = 0
    while i < len(body):
        if body[i] == "\\":
            octal = re.match(r"[0-7]{1,3}", body[i + 1:])
            if octal:
                raw.append(int(octal.group(0), 8))
                i += 1 + len(octal.group(0))
                continue
            raw.extend({"n": b"\n", "t": b"\t", "\\": b"\\", '"': b'"'}.get(body[i + 1], body[i + 1].encode()))
            i += 2
            continue
        raw.extend(body[i].encode("utf-8"))
        i += 1
    return raw.decode("utf-8")


def compile_and_run(work_dir: str, name: str, source: str, with_table: bool) -> bool:
    """Compile a test program with translations.cpp for the host and run it.

    Args:
        work_dir: Temporary directory for the sources and the binary.
        name: Name of the test, for the output.
        source: C++ source of the test program.
        with_table: Whether USE_NSPANEL_EASY_DYNAMIC_TRANSLATIONS is defined, as with the substitution set.

    Returns:
        True when it compiled and every check passed.
    """
    include_dir = os.path.join(work_dir, name, "include")
    os.makedirs(os.path.join(include_dir, "esphome", "core"), exist_ok=True)
    # Stand-in for ESPHome's generated defines.h
    with open(os.path.join(include_dir, "esphome", "core", "defines.h"), "w", encoding="utf-8") as file:
        file.write("#pragma once\n")
        if with_table:
            file.write("#define USE_NSPANEL_EASY_DYNAMIC_TRANSLATIONS\n")
    test_cpp = os.path.join(work_dir, name, "test.cpp")
    with open(test_cpp, "w", encoding="utf-8") as file:
        file.write(source)
    binary = os.path.join(work_dir, name, "test")
    # Argument lists, never a shell: the paths come from this repository and a temporary directory (opengrep's
    # subprocess audit rules are false positives here, reviewed in PR #947)
    build = subprocess.run(  # nosemgrep
        ["g++", "-std=c++17", "-Wall", "-Wextra", "-Werror", f"-I{include_dir}", f"-I{COMPONENT_DIR}",
         test_cpp, TRANSLATIONS_CPP, "-o", binary],
        capture_output=True, text=True, check=False)
    if build.returncode != 0:
        print(f"FAIL {name}: compilation failed\n{build.stdout}{build.stderr}")
        return False
    run = subprocess.run([binary], capture_output=True, text=True, check=False)  # nosemgrep
    print(run.stdout, end="")
    if run.returncode != 0:
        print(f"FAIL {name}: {run.returncode} check(s) failed\n{run.stderr}")
        return False
    return True


def lookup_program(table_block: str, table: list) -> str:
    """Return a test program checking the lookups against `table` (empty: no table compiled in)."""
    checks = []
    for entity_id, state, text in table:
        checks.append(f"  check_found({c_string(entity_id)}, {c_string(state)}, {c_string(text)});")
    for entity_id, state in MISSES:
        checks.append(f"  check_missing({c_string(entity_id)}, {c_string(state)});")
    checks.append(f"  check(dynamic_translations_count() == {len(table)}, \"dynamic_translations_count()\");")
    return f"""// Generated by .github/scripts/dynamic_translations_tests.py
#include "translations.h"

#include <cstdio>
#include <cstring>
#include <string>

{table_block}

using namespace esphome::nspanel_easy;

static int failures = 0;

static void check(bool ok, const char *what) {{
  if (!ok) {{
    std::printf("FAIL %s\\n", what);
    ++failures;
  }}
}}

[[maybe_unused]] static void check_found(const char *entity_id, const char *state, const char *text) {{
  const char *found = dynamic_translation(entity_id, state);
  check(found != nullptr && std::strcmp(found, text) == 0, entity_id);
  check(translate_state(std::string(entity_id), std::string(state), "fallback") == text, "translate_state (found)");
  const char *found_str = dynamic_translation(std::string(entity_id), std::string(state));
  check(found_str == found, "std::string overload");
}}

static void check_missing(const char *entity_id, const char *state) {{
  check(dynamic_translation(entity_id, state) == nullptr, entity_id);
  check(translate_state(entity_id, state, "fallback") == "fallback", "translate_state (missing)");
}}

int main() {{
{chr(10).join(checks)}
  check(dynamic_translation(nullptr, "on") == nullptr, "nullptr entity ID");
  check(dynamic_translation("binary_sensor.office_door", nullptr) == nullptr, "nullptr state");
  std::printf("%s: %d failure(s)\\n", failures == 0 ? "ok  " : "FAIL", failures);
  return failures;
}}
"""


def run_table_tests(search_dir: str) -> int:
    """Check the generated table and run the lookup tests with and without it.

    Args:
        search_dir: Directory of the Customizations test YAML, after its build.

    Returns:
        Number of failed tests.
    """
    failures = 0
    table_block = find_generated_table(search_dir)

    # The generated entries, in order
    entries = [tuple(decode_c_string(literal) for literal in row)
               for row in re.findall(r'\{("(?:[^"\\]|\\.)*"), ("(?:[^"\\]|\\.)*"), ("(?:[^"\\]|\\.)*")\}', table_block)]
    if entries == CUSTOMIZATIONS_TABLE:
        print(f"ok   generated table ({len(entries)} entries, sorted)")
    else:
        print(f"FAIL generated table:\n  got      {entries!r}\n  expected {CUSTOMIZATIONS_TABLE!r}")
        failures += 1
    count = re.search(r"DYNAMIC_TRANSLATIONS_COUNT = (\d+);", table_block)
    if count is None or int(count.group(1)) != len(entries):
        print(f"FAIL DYNAMIC_TRANSLATIONS_COUNT does not match the {len(entries)} entries")
        failures += 1

    with tempfile.TemporaryDirectory() as work_dir:
        print("Lookups with the generated table:")
        if not compile_and_run(work_dir, "with_table", lookup_program(table_block, CUSTOMIZATIONS_TABLE), True):
            failures += 1
        print("Lookups without a table (no substitution):")
        if not compile_and_run(work_dir, "without_table", lookup_program("", []), False):
            failures += 1
    return failures


def main() -> int:
    """Run the part of the tests given on the command line."""
    if len(sys.argv) == 2 and sys.argv[1] == "validator":
        failures = run_validator_tests()
    elif len(sys.argv) == 3 and sys.argv[1] == "table":
        failures = run_table_tests(sys.argv[2])
    else:
        print(__doc__)
        return 2
    print(f"\n{'All tests passed' if failures == 0 else f'{failures} test(s) failed'}")
    return 0 if failures == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
