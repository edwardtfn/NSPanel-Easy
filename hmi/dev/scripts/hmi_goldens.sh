#!/usr/bin/env bash
#
# hmi_goldens.sh
#
# Compares each display page, as nxwright's simulator draws it from the source
# in hmi/src, with its golden picture in hmi/dev/tests/goldens.
#
# Usage:
#   bash hmi/dev/scripts/hmi_goldens.sh             # compare
#   bash hmi/dev/scripts/hmi_goldens.sh --update    # write the golden pictures again
#
# With --update, only pictures whose pixels changed are rewritten: look at them
# before committing. A failed comparison writes the screen and its changes into
# hmi/dev/tests/differences (not tracked).
#
# The page states come from hmi/dev/manuals_screenshots.md
# (see hmi/dev/tests/test_golden_pictures.py).

set -euo pipefail

# shellcheck source=nxwright_env.sh
source "$(dirname -- "${BASH_SOURCE[0]}")/nxwright_env.sh"
nxwright_install

TESTS_DIR="${HMI_DIR}/dev/tests"
ARGS=()

case "${1:-}" in
    "")
        ;;
    --update)
        ARGS+=(--update-goldens)
        ;;
    *)
        echo "Usage: $0 [--update]" >&2
        exit 2
        ;;
esac  # option

rm -rf "${TESTS_DIR}/differences"
"${NXWRIGHT}" test "${TESTS_DIR}" "${ARGS[@]}" </dev/null
