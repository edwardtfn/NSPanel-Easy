#!/usr/bin/env bash
# Copy the ESPHome build sizes of dev to those of main, at a release (see sizes-main in versioning.yml).
#
# Run from a checkout of the released main with its history, by metrics_branch_update.sh, which passes the path of
# main.json in a work tree of the metrics branch; dev.json is next to it. The sizes are copied only when they were
# measured on a commit of the release with the same firmware: no firmware file (the same list as esphome_build.yml)
# changed since, apart from the version file that the release bumps. Otherwise main.json is left as it is.
#
# Usage: metrics_copy_release_sizes.sh MAIN_JSON

set -euo pipefail

main_json="$1"
dev_json="$(dirname "$main_json")/dev.json"

if [ ! -f "$dev_json" ]; then
  echo "No sizes of dev yet: main.json left as it is"
  exit 0
fi  # if no sizes of dev

commit="$(python3 -c 'import json, sys; print(json.load(open(sys.argv[1])).get("commit", ""))' "$dev_json" \
  | tr -cd '0-9a-f' | head -c 40)"
if [ "${#commit}" -ne 40 ] || ! git merge-base --is-ancestor "$commit" HEAD 2>/dev/null; then
  echo "::notice title=Build sizes::The sizes of dev (${commit:-no commit}) are not from a commit of this release: main.json left as it is"
  exit 0
fi  # if not measured on a commit of the release

if ! git diff --quiet "$commit" HEAD -- \
    'nspanel_esphome*.yaml' 'esphome/nspanel_esphome*.yaml' 'prebuilt/nspanel_esphome*.yaml' 'prebuilt/wall_display*.yaml' \
    '.test/*.yaml' ':(glob)**/*.h' ':(glob)**/*.c' ':(glob)**/*.cpp' ':(glob)**/*.py' \
    ':(exclude)esphome/nspanel_esphome_version.yaml'; then
  echo "::notice title=Build sizes::The firmware changed after the sizes of dev were measured (${commit:0:7}): main.json left as it is"
  exit 0
fi  # if the firmware changed since

cp "$dev_json" "$main_json"
echo "Sizes measured on ${commit:0:7} copied to main.json"
