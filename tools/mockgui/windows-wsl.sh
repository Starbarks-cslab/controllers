#!/usr/bin/env bash
set -euo pipefail

if ! command -v py.exe >/dev/null || ! command -v wslpath >/dev/null; then
    echo "This launcher requires WSL with Windows interop and the Windows Python launcher (py.exe)." >&2
    exit 1
fi

script_dir="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
exec py.exe -3 "$(wslpath -w "$script_dir/mockgui.py")" "$@"
