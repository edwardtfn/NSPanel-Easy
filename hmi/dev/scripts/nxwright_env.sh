# shellcheck shell=bash
#
# nxwright_env.sh
#
# Shared settings for the HMI scripts; sourced, never run directly.
#
# Defines the paths of the HMI tree, installs the pinned nxwright revision in
# its own venv on first use, and exports NXWRIGHT, the path of its executable.
#
# Changing the pin may change the built HMI and TFT files, so bump it
# deliberately and review the rebuilt output.
#
# Requirements:
#   - python3 (3.11 or later) with the venv module
#   - network access on the first run, to install the pinned nxwright

# Pinned upstream revision of nixiewright/nxwright.
NXWRIGHT_REF="a37bc32c8d49144fbcef96c4e753aad59547fa85"
NXWRIGHT_URL="https://codeload.github.com/nixiewright/nxwright/tar.gz/${NXWRIGHT_REF}"

NX_SCRIPT_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" &>/dev/null && pwd)"
HMI_DIR="$(cd -- "${NX_SCRIPT_DIR}/../.." &>/dev/null && pwd)"
SRC_ROOT="${HMI_DIR}/src"
FONTS_DIR="${HMI_DIR}/dev/fonts"
CACHE_DIR="${HMI_DIR}/dev/.cache"

# Official Nextion Editor 1.68.2 firmware for the NX4832F035, inside a minimal
# TFT. Every compile takes the display firmware from it, and every built TFT
# must carry it unchanged (tft_firmware_check.py).
FIRMWARE_TFT="${HMI_DIR}/dev/firmware/nextion-1.68.2-NX4832F035.tft"
FIRMWARE_SHA256="61d724b6be9c9ac7aaba647ec4c8a928190762599ed53a1a12bb861211b017e7"

NX_VENV="${CACHE_DIR}/nxwright-${NXWRIGHT_REF:0:7}"
NX_PYTHON="${NX_VENV}/bin/python"
NXWRIGHT="${NX_VENV}/bin/nxwright"
export NXWRIGHT

# Installs the pinned nxwright once; the cache directory is not tracked.
# The stamp is written last, so an interrupted install is redone on the next run.
nxwright_install() {
    local python="${PYTHON:-python3}"
    local stamp="${NX_VENV}/.installed"
    local lock="${NX_VENV}.lock"
    local waited=0
    local status=0
    local prev_int prev_term lock_quoted

    if [[ -f "${stamp}" ]]; then
        return 0
    fi  # already installed

    if ! command -v "${python}" &>/dev/null; then
        echo "ERROR: '${python}' not found." >&2
        return 1
    fi  # python missing

    if ! "${python}" -c 'import sys; sys.exit(0 if sys.version_info >= (3, 11) else 1)'; then
        echo "ERROR: nxwright needs Python 3.11 or later." >&2
        return 1
    fi  # python too old

    # Only one caller installs: another one (a build and a comparison started
    # together on a fresh cache) waits, then finds the stamp. mkdir is atomic
    # and works in Git Bash, where flock is missing. A complete environment
    # (with its stamp) is never removed, so no running command loses it.
    mkdir -p "${CACHE_DIR}"
    until mkdir "${lock}" 2>/dev/null; do
        if (( waited >= 600 )); then
            echo "ERROR: ${lock} still held after 10 minutes; delete it if no install is running." >&2
            return 1
        fi  # lock held too long
        sleep 1
        waited=$((waited + 1))
    done  # wait for the lock

    # An interrupted install (Ctrl+C, a cancelled job) releases the lock, so the
    # next call installs again instead of waiting 10 minutes for it. Only INT
    # and TERM, while the lock is held, and the callers' own traps for them are
    # put back after: their EXIT traps are not touched.
    prev_int="$(trap -p INT)"
    prev_term="$(trap -p TERM)"
    printf -v lock_quoted '%q' "${lock}"  # Any path, e.g. with an apostrophe
    # shellcheck disable=SC2064  # The lock path is fixed now, on purpose
    trap "rmdir ${lock_quoted} 2>/dev/null; exit 130" INT
    # shellcheck disable=SC2064
    trap "rmdir ${lock_quoted} 2>/dev/null; exit 143" TERM

    # Steps chained with && (set -e does not apply on the left of ||), so a
    # failed step skips the stamp and still reaches the lock release below.
    if [[ ! -f "${stamp}" ]]; then
        echo "Installing nxwright @ ${NXWRIGHT_REF:0:7}"
        rm -rf "${NX_VENV}" \
            && "${python}" -m venv "${NX_VENV}" \
            && "${NX_PYTHON}" -m pip install --quiet --disable-pip-version-check "${NXWRIGHT_URL}" \
            && touch "${stamp}" \
            || status=$?
    fi  # not installed while waiting
    rmdir "${lock}"
    eval "${prev_int:-trap - INT}"
    eval "${prev_term:-trap - TERM}"
    return "${status}"
}

# Checks the firmware reference against its pinned checksum.
nxwright_check_firmware_reference() {
    local actual

    actual="$(sha256sum "${FIRMWARE_TFT}" | cut -d' ' -f1)"
    if [[ "${actual}" != "${FIRMWARE_SHA256}" ]]; then
        echo "ERROR: ${FIRMWARE_TFT} does not match its pinned SHA-256." >&2
        return 1
    fi  # checksum mismatch
}

# Prints the project names to process: the arguments, or every name found
# with the given glob ("hmi" for hmi/*.hmi, "src" for hmi/src/*/).
nxwright_projects() {
    local kind="$1"
    shift

    if [[ $# -gt 0 ]]; then
        printf '%s\n' "$@"
        return 0
    fi  # names given

    shopt -s nullglob
    local path
    if [[ "${kind}" == "hmi" ]]; then
        for path in "${HMI_DIR}"/*.hmi; do
            basename "${path}" .hmi
        done  # for path
    else
        for path in "${SRC_ROOT}"/*/; do
            basename "${path}"
        done  # for path
    fi  # kind
    shopt -u nullglob
}

# Fills FONT_BY_HASH, mapping each font's SHA-256 to its file in hmi/dev/fonts.
# shellcheck disable=SC2034  # read by the scripts that source this file
declare -gA FONT_BY_HASH=()
nxwright_index_fonts() {
    local hash path

    FONT_BY_HASH=()
    while read -r hash path; do
        # shellcheck disable=SC2034  # read by the scripts that source this file
        FONT_BY_HASH["${hash}"]="${path}"
    done < <(sha256sum "${FONTS_DIR}"/*.zi)
}

# Sets the source id of a project (#965): the txt of the "source_id" variable
# of its boot page, in the given source folder. The build sets it to the id of
# the source, and the import clears it again, so an HMI file opened from a
# build does not bring the id back into the source. A project without that
# variable (the blank TFT) is left as it is.
#
# Usage: nxwright_set_source_id <source folder> <id, or empty to clear it>
nxwright_set_source_id() {
    local folder="$1"
    local id="$2"
    local page="${folder}/pages/boot.page.toml"

    if [[ ! -f "${page}" ]] || ! grep -q '^name = "source_id"$' "${page}"; then
        return 0
    fi  # no source id variable

    # Only the txt of the "source_id" table: a table header ends the table
    awk -v id="${id}" '
        /^\[\[?[^]]*\]\]?[ \t]*$/ { in_table = 0 }
        /^name = "source_id"$/ { in_table = 1 }
        in_table && /^txt = "[^"]*"$/ { $0 = "txt = \"" id "\""; in_table = 0 }
        { print }
    ' "${page}" > "${page}.tmp"
    mv "${page}.tmp" "${page}"

    if ! awk -v id="${id}" '
            /^\[\[?[^]]*\]\]?[ \t]*$/ { in_table = 0 }
            /^name = "source_id"$/ { in_table = 1 }
            in_table && $0 == "txt = \"" id "\"" { found = 1 }
            END { exit !found }
        ' "${page}"; then
        echo "ERROR: ${folder}: could not set the source id on the boot page." >&2
        return 1
    fi  # id not set
}
