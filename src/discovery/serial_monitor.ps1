<#
.SYNOPSIS
    Resilient serial monitor for watching Arduino Nano + USB Host Shield output
    (e.g. USB_Device_Enumeration_Sketch) during device discovery.

.DESCRIPTION
    A plain arduino-cli/Arduino IDE serial monitor exits or hangs whenever the
    board resets or its USB-serial adapter drops out (which happens often while
    rewiring a breadboarded Host Shield). This script reopens the port
    automatically on any error/disconnect instead of dying, and only logs a
    given error message once instead of spamming it every retry.

    Opening the port asserts DTR/RTS, which resets the Nano - so each run
    starts by reprinting the sketch's boot banner.

.PARAMETER Port
    COM port the Nano/CH340 adapter enumerates as (check with
    `arduino-cli board list` or Device Manager). Default: COM7

.PARAMETER BaudRate
    Must match the sketch's Serial.begin() rate. Default: 115200

.EXAMPLE
    powershell -File serial_monitor.ps1
    powershell -File serial_monitor.ps1 -Port COM5 -BaudRate 9600
#>
param(
    [string]$Port = "COM7",
    [int]$BaudRate = 115200
)

$lastErr = $null

while ($true) {
    try {
        $p = New-Object System.IO.Ports.SerialPort($Port, $BaudRate)
        $p.DtrEnable = $true
        $p.RtsEnable = $true
        $p.ReadTimeout = 2000
        $p.Open()
        while ($true) {
            try {
                $l = $p.ReadLine()
                Write-Output $l
            } catch [System.TimeoutException] {
                continue
            }
        }
    } catch {
        if ($_.Exception.Message -ne $lastErr) {
            Write-Output "[monitor: port error, will keep retrying silently: $($_.Exception.Message)]"
            $lastErr = $_.Exception.Message
        }
        try { $p.Close() } catch {}
        Start-Sleep -Seconds 3
    }
}
