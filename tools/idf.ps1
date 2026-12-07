# Runs idf.py with the given arguments on Windows, activating ESP-IDF first
# when the calling shell has not done so. The argument "ports" runs ports.py
# instead.
# Set IDF_ACTIVATE to use a different activation script.

if (-not $env:IDF_PATH) {
    $activate = $env:IDF_ACTIVATE
    if (-not $activate) {
        $activate = 'C:\Espressif\tools\Microsoft.v6.1.PowerShell_profile.ps1'
    }
    if (-not (Test-Path $activate)) {
        Write-Host "ESP-IDF activation script not found: $activate"
        Write-Host "Set IDF_ACTIVATE to its path."
        exit 1
    }
    . $activate | Out-Null
}

$python = Join-Path $env:IDF_PYTHON_ENV_PATH 'Scripts\python.exe'
if ($args[0] -eq 'ports') {
    & $python (Join-Path $PSScriptRoot 'ports.py')
    exit $LASTEXITCODE
}
& $python (Join-Path $env:IDF_PATH 'tools\idf.py') @args
exit $LASTEXITCODE
