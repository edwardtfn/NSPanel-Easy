#!/usr/bin/env bash
# Flash breakdown of an ESPHome build, in the job summary (see "Flash breakdown" in esphome_build.yml).
#
# Finds the build's newest linker map, runs esp-idf-size on it (CSV output, by archive, by file and by symbol of
# libsrc.a) and c++filt on the symbol names, writing their output to files; esphome_size_breakdown.py then only
# reads those files and writes the Markdown, so it starts no process.
#
# Informational only: a step that fails is reported in the log and its table shown as not available; always exits 0.
#
# PYTHON is the Python of the virtual environment holding esp-idf-size (.github/requirements-esp-idf-size.txt).
# Usage: esphome_size_breakdown.sh PYTHON NAME SEARCH_DIR SUMMARY

set -uo pipefail

python_bin="$1"
name="$2"
search_dir="$3"
summary="$4"
script="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)/esphome_size_breakdown.py"
work_dir="$(mktemp -d)"
trap 'rm -rf "$work_dir"' EXIT

# The newest non-empty linker map under the build output (empty when there is none); a symlink to a map counts,
# with the size and time of the file it points to
map_path="$(find "$search_dir" -name '*.map' -xtype f -print0 2>/dev/null \
  | while IFS= read -r -d '' candidate; do
      if [ -s "$candidate" ]; then
        printf '%s %s\n' "$(stat -L -c %Y "$candidate")" "$candidate"
      fi  # if the map is not empty
    done | sort -n | tail -n 1 | cut -d ' ' -f 2-)"

# Writes an esp-idf-size table as CSV to the work directory; a failed run leaves no file (table not available)
size_table() {
  local output="${work_dir}/$1"
  shift
  if ! COLUMNS=160 NO_COLOR=1 TERM=dumb timeout 300 "$python_bin" -m esp_idf_size --format csv "$@" "$map_path" > "$output"; then
    echo "esp_idf_size $* failed"
    rm -f "$output"
  fi  # if esp-idf-size failed
}

if [ -n "$map_path" ]; then
  echo "Linker map: ${map_path}"
  size_table archives.csv --archives
  size_table files.csv --files
  size_table symbols.csv --archive-details libsrc.a
  # Symbol names demangled by c++filt, when available; without them the names are shown as they are
  if [ -s "${work_dir}/symbols.csv" ] && command -v c++filt > /dev/null; then
    if ! { "$python_bin" "$script" names "${work_dir}/symbols.csv" > "${work_dir}/symbol_names.txt" \
        && timeout 300 c++filt < "${work_dir}/symbol_names.txt" > "${work_dir}/symbol_names_demangled.txt"; }; then
      echo "c++filt failed: symbol names shown as they are"
      rm -f "${work_dir}/symbol_names_demangled.txt"
    fi  # if the names could not be demangled
  fi  # if there are symbols and c++filt
else
  echo "No linker map found under ${search_dir}"
fi  # if a linker map was found

if ! "$python_bin" "$script" render --name "$name" --tables-dir "$work_dir" --summary "$summary" --map "$map_path"; then
  echo "::warning title=Flash breakdown::The breakdown of ${name} could not be written"
fi  # if the summary could not be written
exit 0
