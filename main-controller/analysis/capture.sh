#!/usr/bin/env bash
set -euo pipefail

if [[ $# -ne 2 ]]; then
    echo "Usage: bash analysis/capture.sh OUTPUT.SVDat SECONDS" >&2
    exit 2
fi
if [[ ! $2 =~ ^[1-9][0-9]*$ ]] || (( ${#2} > 4 )) || (( 10#$2 > 3600 )); then
    echo "Capture duration must be an integer from 1 to 3600 seconds." >&2
    exit 2
fi
output=$(realpath -m -- "$1")
if [[ ! $output =~ ^[a-zA-Z0-9_./-]+$ ]]; then
    echo "Output path may contain only letters, digits, underscores, dots, slashes and hyphens." >&2
    exit 2
fi
if [[ -e $output ]]; then
    echo "Refusing to overwrite existing capture: $output" >&2
    exit 2
fi

if [[ -z ${IDF_PATH:-} ]]; then
    shopt -s nullglob
    scripts=("$HOME"/.espressif/tools/activate_idf_*.sh)
    shopt -u nullglob
    activate=${IDF_ACTIVATE:-}
    if [[ -z $activate ]]; then
        if [[ ${#scripts[@]} -ne 1 ]]; then
            echo "Set IDF_ACTIVATE to the ESP-IDF activation script." >&2
            exit 1
        fi
        activate=${scripts[0]}
    fi
    if [[ ! -f $activate ]]; then
        echo "ESP-IDF activation script not found: $activate" >&2
        exit 1
    fi
    # ESP-IDF's activation script reads optional unset shell variables.
    set +u
    . "$activate" > /dev/null
    set -u
    if [[ -z ${IDF_PATH:-} ]]; then
        echo "ESP-IDF activation did not set IDF_PATH." >&2
        exit 1
    fi
fi
command -v openocd > /dev/null || {
    echo "OpenOCD is missing; activate the ESP-IDF environment." >&2
    exit 1
}

mkdir -p -- "$(dirname -- "$output")"
milliseconds=$((10#$2 * 1000))
openocd -f board/esp32s3-builtin.cfg \
    -c "bindto 127.0.0.1" \
    -c "gdb port disabled; tcl port disabled; telnet port disabled" \
    -c "init" \
    -c "esp sysview_mcore start file://$output" \
    -c "sleep $milliseconds" \
    -c "esp sysview_mcore stop" \
    -c "shutdown"

if [[ ! -s $output ]]; then
    echo "Capture failed: no trace data saved to $output." >&2
    exit 1
fi
echo "Saved $output. Open in SystemView 3.60 or later; check for overflow events."
