$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
$project = Get-Content -LiteralPath (Join-Path $root 'CMakeLists.txt') -Raw
if ($project -notmatch '(?m)^project\(Banapig\s+VERSION\s+(\d+\.\d+\.\d+)\s') {
    throw 'Cannot determine the Banapig project version'
}
Join-Path $root "dist/Banapig-$($Matches[1])-windows-x64-portable/Banapig.exe"
