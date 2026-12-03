# Talk to the robot over serial for a limited time, then close the port.
# It always ends by itself: after -Seconds, or a few seconds later at most.
#
#   powershell -ExecutionPolicy Bypass -File tools\serial.ps1 -Port COM5 -Send "x; d" -Seconds 5
#
# -Send     commands separated by ";". "wait 2000" pauses for 2000 ms.
# -Seconds  how long to keep reading after the last command.
#
# Opening the port resets the Uno, so every session starts with a boot banner.
param(
    [string]$Port = 'COM5',
    [int]$Baud = 115200,
    [string]$Send = '',
    [ValidateRange(0, 120)][int]$Seconds = 3
)

$script:received = New-Object System.Text.StringBuilder

# Copy everything the robot sends to the screen for $Milliseconds, or until
# $Until shows up in the text.
function Read-Robot([int]$Milliseconds, [string]$Until = '') {
    $clock = [System.Diagnostics.Stopwatch]::StartNew()
    while ($clock.ElapsedMilliseconds -lt $Milliseconds) {
        $text = $serial.ReadExisting()
        if ($text) {
            [void]$script:received.Append($text)
            [Console]::Write($text)
            if ($Until -and $script:received.ToString().Contains($Until)) { return }
        }
        Start-Sleep -Milliseconds 20
    }
}

$serial = New-Object System.IO.Ports.SerialPort $Port, $Baud, 'None', 8, 'One'
$serial.WriteTimeout = 1000
$serial.DtrEnable = $true   # resets the Uno
$serial.RtsEnable = $true
try {
    $serial.Open()
} catch {
    Write-Output "Cannot open ${Port}: $($_.Exception.Message)"
    Write-Output 'If the port is busy, close the Arduino IDE serial monitor.'
    exit 1
}

try {
    Read-Robot 4000 'h = help'
    foreach ($command in $Send.Split(';')) {
        $command = $command.Trim()
        if (-not $command) { continue }
        if ($command -match '^wait\s+(\d+)$') {
            Read-Robot ([Math]::Min([int]$Matches[1], 60000))
            continue
        }
        [Console]::WriteLine("`r`n>>> $command")
        $serial.Write("$command`n")
        Read-Robot 200
    }
    Read-Robot ($Seconds * 1000)
} finally {
    $serial.Close()
}

$boots = [regex]::Matches($script:received.ToString(), '=== ROBOT BOOT ===').Count
[Console]::WriteLine("`r`n--- port closed, boot banners seen: $boots (1 is normal) ---")
if ($boots -gt 1) {
    [Console]::WriteLine('WARNING: the Uno reset during this session. With the motors running, that is a brownout (power problem).')
}
