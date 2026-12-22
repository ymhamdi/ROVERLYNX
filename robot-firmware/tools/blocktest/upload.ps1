# Builds the power test for the block and uploads it to the Uno.
# It uses the robot's own Motors, Scanner, Settings, Power and config.h, so
# those files are copied next to blocktest.ino in a temporary folder first.
#
#   powershell -ExecutionPolicy Bypass -File robot-firmware\tools\blocktest\upload.ps1 -Port COM5
#
# Battery OFF while uploading. Afterwards, upload the robot program again.
param([string]$Port = "COM5")

$ErrorActionPreference = "Stop"
$firmware = Resolve-Path (Join-Path $PSScriptRoot "..\..")
$sketch = Join-Path $env:TEMP "blocktest"
New-Item -ItemType Directory -Force $sketch | Out-Null

Copy-Item (Join-Path $PSScriptRoot "blocktest.ino") $sketch -Force
foreach ($file in "Motors.h", "Motors.cpp", "Scanner.h", "Scanner.cpp", "Settings.h",
                  "Settings.cpp", "Power.h", "Power.cpp", "config.h") {
  Copy-Item (Join-Path $firmware $file) $sketch -Force
}

arduino-cli compile --fqbn arduino:avr:uno --warnings all $sketch
if ($LASTEXITCODE -ne 0) { Write-Host "Build failed"; exit 1 }
arduino-cli upload -p $Port --fqbn arduino:avr:uno $sketch
if ($LASTEXITCODE -ne 0) { Write-Host "Upload failed: is the port busy?"; exit 1 }
Write-Host "Power test uploaded. Send a over serial to arm it."
