# Runs idf.py with the given arguments on Windows, activating ESP-IDF first
# when the calling shell has not done so.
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

& (Join-Path $env:IDF_PYTHON_ENV_PATH 'Scripts\python.exe') (Join-Path $env:IDF_PATH 'tools\idf.py') @args
exit $LASTEXITCODE
