#!/usr/bin/env bash
# Save the ESPHome build sizes of a dev run (see "Save build sizes" in esphome_build.yml).
#
# Run from a checkout of dev with its history, by metrics_branch_update.sh, which passes the path of dev.json in a
# work tree of the metrics branch. The sizes are not saved when the file holds sizes of a newer commit (one that
# contains BUILT_SHA), as when an older run is run again after a newer one saved its sizes.
#
# Environment: JOBS_FILE, SIZES_DIR and BUILT_SHA (see esphome_size_baseline.py).
# Usage: metrics_save_dev_sizes.sh DEV_JSON

set -euo pipefail

dev_json="$1"

if [ -f "$dev_json" ]; then
  # A file that cannot be read is replaced, as if no sizes were saved; the parser error stays in the log
  if ! saved_raw="$(python3 -c 'import json, sys; print(json.load(open(sys.argv[1])).get("commit", ""))' "$dev_json")"; then
    echo "::warning title=Build sizes::${dev_json} cannot be read: replaced by the sizes of ${BUILT_SHA:0:7}"
    saved_raw=""
  fi  # if dev.json cannot be read
  saved="$(printf '%s' "$saved_raw" | tr -cd '0-9a-f' | head -c 40)"
  if [ "${#saved}" -eq 40 ] && [ "$saved" != "$BUILT_SHA" ] && git merge-base --is-ancestor "$BUILT_SHA" "$saved" 2>/dev/null; then
    echo "::notice title=Build sizes::The saved sizes are from a newer commit (${saved:0:7}): not replaced by those of ${BUILT_SHA:0:7}"
    exit 0
  fi  # if the saved sizes are newer
fi  # if sizes were saved

python3 .github/scripts/esphome_size_baseline.py "$JOBS_FILE" "$SIZES_DIR" "$dev_json" "$BUILT_SHA"
