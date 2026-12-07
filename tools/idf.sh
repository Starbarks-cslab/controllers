#!/usr/bin/env bash
# Runs idf.py with the given arguments on Linux, activating ESP-IDF first
# when the calling shell has not done so. The argument "ports" runs ports.py
# instead.
# Set IDF_ACTIVATE to use a different activation script.

if [ -z "$IDF_PATH" ]; then
    activate="${IDF_ACTIVATE:-$HOME/.espressif/tools/activate_idf_v6.1.sh}"
    if [ ! -f "$activate" ]; then
        echo "ESP-IDF activation script not found: $activate" >&2
        echo "Set IDF_ACTIVATE to its path." >&2
        exit 1
    fi
    . "$activate" > /dev/null
fi

python="${IDF_PYTHON_ENV_PATH:+$IDF_PYTHON_ENV_PATH/bin/}python"
if [ "$1" = "ports" ]; then
    exec "$python" "$(dirname "$0")/ports.py"
fi
exec "$python" "$IDF_PATH/tools/idf.py" "$@"
