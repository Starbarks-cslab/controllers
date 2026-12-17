param(
    [string]$Port = "COM5",
    [ValidateRange(1, 3600)][int]$Seconds = 60,
    [string]$Output = (Join-Path $env:LOCALAPPDATA ("cslab-analysis\trace-{0}.svraw" -f (Get-Date -Format "yyyyMMdd-HHmmss-fff")))
)
$ErrorActionPreference = "Stop"
if (Test-Path $Output) {
    throw "Refusing to overwrite existing capture: $Output"
}
New-Item -ItemType Directory -Force (Split-Path -Parent $Output) | Out-Null
Add-Type -TypeDefinition @'
using System;
using System.Diagnostics;
using System.IO;
using System.IO.Ports;

public static class SerialTraceCapture {
    public static long Run(string port, int seconds, string output) {
        using (var serial = new SerialPort(port, 1000000))
        using (var file = new FileStream(output, FileMode.CreateNew, FileAccess.Write, FileShare.ReadWrite)) {
            serial.DtrEnable = false;
            serial.RtsEnable = false;
            serial.ReadTimeout = 200;
            serial.WriteTimeout = 1000;
            serial.Open();
            serial.DiscardInBuffer();
            // Start includes the system description and current task names.
            serial.Write(new byte[] { 1 }, 0, 1);
            var clock = Stopwatch.StartNew();
            var buffer = new byte[65536];
            long bytes = 0;
            try {
                while (clock.Elapsed.TotalSeconds < seconds) {
                    int count;
                    try {
                        count = serial.Read(buffer, 0, buffer.Length);
                    } catch (TimeoutException) {
                        // A read timeout is normal while no trace events arrive.
                        continue;
                    }
                    file.Write(buffer, 0, count);
                    file.Flush();
                    bytes += count;
                }
            } finally {
                serial.Write(new byte[] { 2 }, 0, 1);
            }
            return bytes;
        }
    }
}
'@
Write-Host "Recording $Port to $Output for $Seconds seconds."
$bytes = [SerialTraceCapture]::Run($Port, $Seconds, $Output)
if ($bytes -eq 0) {
    throw "No trace data received on $Port. Check that serial analysis firmware is flashed."
}
Write-Host "Saved $bytes bytes to $Output."
