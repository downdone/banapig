param([string]$DataDirectory = '', [switch]$SmokeTest)
$ErrorActionPreference = 'Stop'
$projectRoot = Split-Path $PSScriptRoot -Parent
if (!(Test-Path "$env:BANAPIG_MINGW/bin/g++.exe") -or !(Test-Path "$env:BANAPIG_QT/bin/Qt6Core.dll")) { throw 'Set BANAPIG_MINGW and BANAPIG_QT to the matching development kit directories' }
$env:PATH = "$env:BANAPIG_MINGW\bin;$env:BANAPIG_QT\bin;$env:PATH"
$programPath = Join-Path $projectRoot 'build/windows-mingw/bin/Banapig.exe'
if (!(Test-Path $programPath)) { throw 'Build Banapig first' }
$arguments = @()
if ($DataDirectory) { $arguments += @('--data-dir', ('"' + $DataDirectory + '"')) }
if ($SmokeTest) { $arguments += '--smoke-test' }
if ($arguments.Count -gt 0) { Start-Process -FilePath $programPath -ArgumentList $arguments -WindowStyle Hidden }
else { Start-Process -FilePath $programPath -WindowStyle Hidden }
