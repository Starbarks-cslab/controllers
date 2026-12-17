param(
    [string]$Port = "COM5",
    [string]$BuildDirectory = (Join-Path $PSScriptRoot "..\build-analysis-serial")
)
$ErrorActionPreference = "Stop"
$build = (Resolve-Path $BuildDirectory).ProviderPath
foreach ($file in @("bootloader\bootloader.bin", "partition_table\partition-table.bin", "main-controller.bin")) {
    if (-not (Test-Path (Join-Path $build $file))) {
        throw "Missing firmware: $file. Run make analysis-serial-build first."
    }
}
& py -m esptool --chip esp32s3 --port $Port --baud 460800 `
    --before default-reset --after hard-reset write-flash `
    --flash-mode dio --flash-size 8MB --flash-freq 80m `
    0x0 (Join-Path $build "bootloader\bootloader.bin") `
    0x8000 (Join-Path $build "partition_table\partition-table.bin") `
    0x10000 (Join-Path $build "main-controller.bin")
if ($LASTEXITCODE -ne 0) {
    throw "Firmware flashing failed with exit code $LASTEXITCODE."
}
