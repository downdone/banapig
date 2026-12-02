param([string]$Preset = 'windows-mingw', [ValidatePattern('^[A-Za-z0-9_][A-Za-z0-9_.+-]*$')][string[]]$Targets = @())
$ErrorActionPreference = 'Stop'
$projectRoot = Split-Path $PSScriptRoot -Parent
Push-Location $projectRoot
try {
    if ($Preset -like 'windows-mingw*' -and !(Test-Path "$env:BANAPIG_MINGW/bin/g++.exe")) { throw 'Set BANAPIG_MINGW to the matching MinGW toolchain directory' }
    if ($Preset -eq 'windows-mingw' -and !(Test-Path "$env:BANAPIG_QT/bin/qmake.exe")) { throw 'Set BANAPIG_QT to the matching Qt kit directory' }
    if ($Preset -eq 'windows-mingw') { $env:PATH = "$env:BANAPIG_MINGW\bin;$env:BANAPIG_QT\bin;$env:PATH" }
    if ($Preset -eq 'windows-mingw-open') { $env:PATH="$env:BANAPIG_MINGW\bin;$projectRoot/build/_deps/qt-open/bin;$env:PATH"; $env:QT_PLUGIN_PATH="$projectRoot/build/_deps/qt-open/plugins" }
    if ($Preset -eq 'windows-ci') { if (!(Test-Path "$env:BANAPIG_MINGW/bin/g++.exe")) { throw 'Run CI toolchain preparation first' }; $env:PATH="$env:BANAPIG_MINGW/bin;$projectRoot/build/_deps/qt-open/bin;$env:PATH"; $env:QT_PLUGIN_PATH="$projectRoot/build/_deps/qt-open/plugins" }
    & cmake --preset $Preset
    if ($LASTEXITCODE -ne 0) { throw 'Configure failed' }
    $buildArguments = @('--build', '--preset', $Preset, '--parallel', '4')
    if ($Targets.Count -gt 0) { $buildArguments += '--target'; $buildArguments += $Targets }
    & cmake @buildArguments
    if ($LASTEXITCODE -ne 0) { throw 'Build failed' }
} finally { Pop-Location }
