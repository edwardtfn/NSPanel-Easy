#!/usr/bin/env bash
# End-to-end tests of the dynamic translations engine: the table generated for the Customizations build and the lookup.
#
# dynamic_translations_tests.py checks the generated table and writes two test programs (with the table, and without
# one, as with no substitution); this script compiles each with components/nspanel_easy/translations.cpp for the host
# and runs it. Run after the Customizations builds of esphome_build.yml, or locally after generating that build.
#
# Requires python3 and g++ (C++17).
# Usage: dynamic_translations_tests.sh SEARCH_DIR   (the directory of the test YAML, e.g. .test)

set -euo pipefail

search_dir="$1"
repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
component_dir="${repo_root}/components/nspanel_easy"
work_dir="$(mktemp -d)"
trap 'rm -rf "$work_dir"' EXIT

failures=0
if ! python3 "${repo_root}/.github/scripts/dynamic_translations_tests.py" table "$search_dir" "$work_dir"; then
  failures=$((failures + 1))
fi  # if the generated table is not as expected

for program in with_table without_table; do
  dir="${work_dir}/${program}"
  if [ ! -f "${dir}/test.cpp" ]; then
    echo "FAIL ${program}: test program not written"
    failures=$((failures + 1))
    continue
  fi  # if the program was not written
  echo "Lookups ${program//_/ }:"
  if ! g++ -std=c++17 -Wall -Wextra -Werror -I"${dir}/include" -I"$component_dir" \
      "${dir}/test.cpp" "${component_dir}/translations.cpp" -o "${dir}/test"; then
    echo "FAIL ${program}: compilation failed"
    failures=$((failures + 1))
    continue
  fi  # if the compilation failed
  if ! "${dir}/test"; then
    failures=$((failures + 1))
  fi  # if a check failed
done  # for each test program

if [ "$failures" -eq 0 ]; then
  echo "All tests passed"
else
  echo "${failures} test(s) failed"
  exit 1
fi  # if any test failed
