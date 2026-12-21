#!/usr/bin/env bash
set -euo pipefail

port="${1:-COM5}"
project_dir="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/../main-controller" && pwd)"
cd "$project_dir"

if ! command -v powershell.exe >/dev/null || ! command -v wslpath >/dev/null; then
    echo "This script requires WSL with Windows PowerShell interop." >&2
    exit 1
fi

defaults="sdkconfig.defaults"
if [ -f sdkconfig ]; then
    defaults="$defaults;sdkconfig"
fi
defaults="$defaults;sdkconfig.display.defaults"

bash ../tools/idf.sh -B build-display -D SDKCONFIG=build-display/sdkconfig \
    -D "SDKCONFIG_DEFAULTS=$defaults" build

if ! grep -qx 'CONFIG_MACHINE_ILI9488_DISPLAY=y' build-display/sdkconfig; then
    echo "Display is disabled in build-display/sdkconfig; enable it before flashing." >&2
    exit 1
fi

powershell.exe -NoProfile -ExecutionPolicy Bypass \
    -File "$(wslpath -w "$project_dir/analysis/flash-serial.ps1")" \
    -Port "$port" -BuildDirectory "$(wslpath -w "$project_dir/build-display")"
