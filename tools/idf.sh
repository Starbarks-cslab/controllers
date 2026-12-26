#!/usr/bin/env bash
# Runs idf.py with the given arguments on Linux, activating ESP-IDF first
# when the calling shell has not done so. The argument "ports" runs ports.py
# instead.
# Set IDF_ACTIVATE to select an activation script when multiple are installed.

if [ -z "$IDF_PATH" ]; then
    if [ -n "$IDF_ACTIVATE" ]; then
        activate="$IDF_ACTIVATE"
    else
        shopt -s nullglob
        scripts=("$HOME"/.espressif/tools/activate_idf_*.sh)
        shopt -u nullglob
        if [ "${#scripts[@]}" -ne 1 ]; then
            echo "Expected one ESP-IDF activation script, found ${#scripts[@]}." >&2
            echo "Set IDF_ACTIVATE to the desired script." >&2
            exit 1
        fi
        activate="${scripts[0]}"
    fi
    if [ ! -f "$activate" ]; then
        echo "ESP-IDF activation script not found: $activate" >&2
        echo "Set IDF_ACTIVATE to its path." >&2
        exit 1
    fi
    if ! . "$activate" > /dev/null; then
        echo "ESP-IDF activation failed: $activate" >&2
        exit 1
    fi
    if [ -z "$IDF_PATH" ]; then
        echo "ESP-IDF activation did not set IDF_PATH: $activate" >&2
        exit 1
    fi
fi

python="${IDF_PYTHON_ENV_PATH:+$IDF_PYTHON_ENV_PATH/bin/}python"
if [ "$1" = "python" ]; then
    shift
    exec "$python" "$@"
fi
if [ "$1" = "ports" ]; then
    exec "$python" "$(dirname "$0")/ports.py"
fi
exec "$python" "$IDF_PATH/tools/idf.py" "$@"
