param([string]$PackageDirectory, [string]$EvidenceDirectory)
$ErrorActionPreference='Stop'
$package=(Resolve-Path -LiteralPath $PackageDirectory).Path
if ((Test-Path -LiteralPath $EvidenceDirectory) -and @(Get-ChildItem -LiteralPath $EvidenceDirectory -Force).Count -gt 0) {
    throw 'Smoke evidence directory must be empty to prevent stale screenshots from passing'
}
New-Item -ItemType Directory -Force $EvidenceDirectory | Out-Null
$evidence=(Resolve-Path -LiteralPath $EvidenceDirectory).Path
$savedPath=$env:PATH; $savedPlugin=$env:QT_PLUGIN_PATH; $savedPlatform=$env:QT_QPA_PLATFORM
try {
    $env:PATH="$env:SystemRoot/System32;$env:SystemRoot"
    $env:QT_PLUGIN_PATH=$null; $env:QT_QPA_PLATFORM=$null
    & "$package/Mlash.exe" --version | Set-Content "$evidence/version.txt" -Encoding utf8
    if ($LASTEXITCODE -ne 0) { throw 'Packaged version command failed' }
    $process=Start-Process -FilePath "$package/Mlash.exe" -ArgumentList @('--smoke-test','--data-dir',('"'+$evidence+'/data"'),'--runtime-report',('"'+$evidence+'/runtime.json"'),'--screenshots-dir',('"'+$evidence+'/screenshots"')) -PassThru -WindowStyle Hidden
    if (!$process.WaitForExit(30000)) {
        if ((Get-Process -Id $process.Id).Path -eq "$package\Mlash.exe") { Stop-Process -Id $process.Id }
        throw 'Isolated package smoke timed out'
    }
    if ($process.ExitCode -ne 0) { throw 'Isolated package smoke failed' }
    $runtime=Get-Content "$evidence/runtime.json" -Raw | ConvertFrom-Json
    if (!$runtime.tls_available -or $runtime.tls_backend -ne 'schannel') { throw 'Packaged TLS unavailable' }
    # 主屏清单由应用报告；这里只钉住条数与键序，避免两边各自硬编码后失配。
    $expectedUnits=@('view:home','view:profiles','view:home@nodes','view:rules','data:connections',
                     'data:logs','view:settings','data:tests','view:overview','data:traffic','view:tunnel')
    if (@(Get-ChildItem "$evidence/screenshots/page-*.png").Count -lt $expectedUnits.Count) { throw "Expected at least $($expectedUnits.Count) page screenshots" }
    $routes=@(Get-Content "$evidence/screenshots/page-routes.json" -Raw | ConvertFrom-Json)
    if ($routes.Count -ne $expectedUnits.Count) { throw 'Screenshot route count does not match the main-screen inventory' }
    for ($i=0; $i -lt $expectedUnits.Count; $i++) {
    if ($routes[$i].page -ne $i -or $routes[$i].unit -ne $expectedUnits[$i]) { throw "Screenshot route $i does not match the expected unit" }
            throw "Screenshot page-$i route mismatch"
        }
    }
    foreach ($name in @('settings-search.png','settings-return.png')) {
        if (!(Test-Path -LiteralPath "$evidence/screenshots/$name")) { throw "Missing packaged settings interaction screenshot: $name" }
    }
} finally { $env:PATH=$savedPath; $env:QT_PLUGIN_PATH=$savedPlugin; $env:QT_QPA_PLATFORM=$savedPlatform }