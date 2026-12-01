param([string]$PackageDirectory, [string]$EvidenceDirectory)
$ErrorActionPreference='Stop'
$package=(Resolve-Path -LiteralPath $PackageDirectory).Path
if ((Test-Path -LiteralPath $EvidenceDirectory) -and @(Get-ChildItem -LiteralPath $EvidenceDirectory -Force).Count -gt 0) {
    throw 'Smoke evidence directory must be empty to prevent stale screenshots from passing'
}
New-Item -ItemType Directory -Force $EvidenceDirectory | Out-Null
$evidence=(Resolve-Path -LiteralPath $EvidenceDirectory).Path
$pythonExecutable=(Get-Command python -CommandType Application | Select-Object -First 1).Source
$savedPath=$env:PATH; $savedPlugin=$env:QT_PLUGIN_PATH; $savedPlatform=$env:QT_QPA_PLATFORM
try {
    $env:PATH="$env:SystemRoot/System32;$env:SystemRoot"
    $env:QT_PLUGIN_PATH=$null; $env:QT_QPA_PLATFORM=$null
    & "$package/Banapig.exe" --version | Set-Content "$evidence/version.txt" -Encoding utf8
    if ($LASTEXITCODE -ne 0) { throw 'Packaged version command failed' }
    $process=Start-Process -FilePath "$package/Banapig.exe" -ArgumentList @('--smoke-test','--data-dir',('"'+$evidence+'/data"'),'--runtime-report',('"'+$evidence+'/runtime.json"'),'--screenshots-dir',('"'+$evidence+'/screenshots"')) -PassThru -WindowStyle Hidden
    if (!$process.WaitForExit(30000)) {
        if ((Get-Process -Id $process.Id).Path -eq "$package\Banapig.exe") { Stop-Process -Id $process.Id }
        throw 'Isolated package smoke timed out'
    }
    if ($process.ExitCode -ne 0) { throw 'Isolated package smoke failed' }
    $runtime=Get-Content "$evidence/runtime.json" -Raw | ConvertFrom-Json
    if (!$runtime.tray_icon_ready) { throw 'Packaged tray base icon failed to decode' }
    if (!$runtime.tls_available -or $runtime.tls_backend -ne 'schannel') { throw 'Packaged TLS unavailable' }
    & $pythonExecutable "$PSScriptRoot/smoke_coverage.py" --screenshots "$evidence/screenshots"
    if ($LASTEXITCODE -ne 0) { throw "Actual page coverage or screenshot integrity failed" }
    foreach ($name in @('settings-search.png','settings-return.png')) {
        if (!(Test-Path -LiteralPath "$evidence/screenshots/$name")) { throw "Missing packaged settings interaction screenshot: $name" }
    }
} finally { $env:PATH=$savedPath; $env:QT_PLUGIN_PATH=$savedPlugin; $env:QT_QPA_PLATFORM=$savedPlatform }