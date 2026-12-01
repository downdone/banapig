param([string]$Preset='windows-mingw', [string]$TestRegex='', [ValidateSet('unit','integration','scenario','ui','system-gated')][string]$Layer='', [switch]$WireGuardSdk, [switch]$WithMihomo, [switch]$StrictFlaky)
$ErrorActionPreference = 'Stop'
$projectRoot = Split-Path $PSScriptRoot -Parent
$savedFontDirectory=$env:QT_QPA_FONTDIR
$savedTemp=$env:TEMP
$savedTmp=$env:TMP
$savedSdkCore=$env:BANAPIG_WG_SDK_MIHOMO
$savedPath=$env:PATH
$savedQt=$env:BANAPIG_QT
$savedMingw=$env:BANAPIG_MINGW
Push-Location $projectRoot
try {
    $testTemp=Join-Path $projectRoot 'build/test-temp'
    New-Item -ItemType Directory -Force -Path $testTemp | Out-Null
    $env:TEMP=$testTemp
    $env:TMP=$testTemp
    if ($WithMihomo -and !$WireGuardSdk) { throw 'WithMihomo requires WireGuardSdk' }
    if ($WireGuardSdk) {
        $env:BANAPIG_WG_SDK_MIHOMO=$null
        if ($WithMihomo) {
            $core=Join-Path $projectRoot 'cores/mihomo.exe'
            $lock=Get-Content -Raw -LiteralPath (Join-Path $projectRoot 'cores/manifest.json') | ConvertFrom-Json
            if ((Get-FileHash -LiteralPath $core -Algorithm SHA256).Hash -ine $lock.executable_sha256) {
                throw 'The selected Mihomo executable does not match cores/manifest.json'
            }
            $env:BANAPIG_WG_SDK_MIHOMO=$core
        }
        & go -C (Join-Path $projectRoot 'src/core/wireguard') test -mod=readonly -count=1 -timeout 45s -v ./...
        if ($LASTEXITCODE -ne 0) { throw 'WireGuard SDK tests failed' }
        return
    }
    if (!$env:QT_QPA_FONTDIR -and [Environment]::OSVersion.Platform -eq [PlatformID]::Win32NT) { $env:QT_QPA_FONTDIR=Join-Path $env:SystemRoot 'Fonts' }
    $buildRoot=Join-Path $projectRoot "build/$Preset"
    $cache=Join-Path $buildRoot 'CMakeCache.txt'
    if ([Environment]::OSVersion.Platform -eq [PlatformID]::Win32NT -and (Test-Path $cache)) {
        $cacheText=Get-Content -LiteralPath $cache
        $qtDir=($cacheText | Where-Object { $_ -match '^Qt6_DIR:[^=]+=' } | Select-Object -First 1) -replace '^[^=]+=',''
        $compiler=($cacheText | Where-Object { $_ -match '^CMAKE_CXX_COMPILER:[^=]+=' } | Select-Object -First 1) -replace '^[^=]+=',''
        if ($qtDir -and $compiler) {
            $qtBin=[IO.Path]::GetFullPath((Join-Path $qtDir '../../../bin'))
            $compilerBin=Split-Path $compiler -Parent
            $env:BANAPIG_QT=Split-Path $qtBin -Parent
            $env:BANAPIG_MINGW=Split-Path $compilerBin -Parent
            $env:PATH="$qtBin;$compilerBin;$env:PATH"
        }
    }
    $ctestArgs = @('--preset', $Preset, '--no-tests=error')
    if ($TestRegex) { $ctestArgs += @('--tests-regex', $TestRegex) }
    if ($Layer) { $ctestArgs += @('--label-regex', "^$([regex]::Escape($Layer))$") }
    $selectionFile=Join-Path $testTemp ("selection-" + [guid]::NewGuid().ToString('N') + '.json')
    & ctest @ctestArgs --show-only=json-v1 | Set-Content -LiteralPath $selectionFile -Encoding utf8
    if ($LASTEXITCODE -ne 0) { throw 'Cannot enumerate selected tests' }
    $selection=Get-Content -LiteralPath $selectionFile -Raw | ConvertFrom-Json
    if (@($selection.tests).Count -eq 0) { throw 'No tests selected; refusing stale failure retry' }
    $selectedNames=@($selection.tests | ForEach-Object { $_.name })
    $runLog=Join-Path $testTemp ("ctest-" + [guid]::NewGuid().ToString('N') + '.log')
    $ctestArgs += @('--output-log', $runLog)
    $runStarted=[DateTimeOffset]::UtcNow.ToUnixTimeMilliseconds()/1000.0
    & ctest @ctestArgs
    $firstExit=$LASTEXITCODE
    if ($firstExit -ne 0) {
        # 间歇性失败必须先"复测一次"再判定：两次都失败才是真回归。
        # 复测通过时不静默放过——显式打印 FLAKY 并写入 build/test-temp/flaky.log，供验证报告引用。
        $failed = @()
        $report = Join-Path $projectRoot ("build/$Preset/Testing/Temporary/LastTestsFailed.log")
        if ((Test-Path $report) -and (Get-Item $report).LastWriteTimeUtc -ge [DateTimeOffset]::FromUnixTimeMilliseconds([long]($runStarted*1000)).UtcDateTime) {
            $failed = @(Get-Content $report | Where-Object { $_ -match '^\d+:' } | ForEach-Object { ($_ -split ':',2)[1] })
        }
        $failed=@($failed | Where-Object { $_ -in $selectedNames })
        if (!$failed) { throw "Tests failed with CTest exit $firstExit (no failed-test list to retry)" }
        # 测试把结果写进 XML 且控制台无输出，失败时必须自己把断言捞出来，否则无从定位。
        $failureDir = Join-Path $testTemp ("failures-" + (Get-Date).ToString('yyyyMMdd-HHmmss'))
        New-Item -ItemType Directory -Force -Path $failureDir | Out-Null
        python "$PSScriptRoot/collect_test_failures.py" $selectionFile (Join-Path $projectRoot "build/$Preset") $runStarted $failureDir
        Write-Host "First CTest exit code: $firstExit; diagnostic log: $runLog"
        Write-Host "失败证据已复制到：$failureDir" -ForegroundColor Red
        Write-Host "首轮失败 $($failed.Count) 项，复测一次：$($failed -join ', ')" -ForegroundColor Yellow
        $retryRegex='^(' + (($failed | ForEach-Object { [regex]::Escape($_) }) -join '|') + ')$'
        & ctest --preset $Preset --no-tests=error --tests-regex $retryRegex --output-log ($runLog + '.retry')

        if ($LASTEXITCODE -ne 0) { throw "Tests failed twice (first CTest exit $firstExit, retry exit $LASTEXITCODE): $($failed -join ', ')" }
        $flakeLog = Join-Path $testTemp 'flaky.log'
        $stamp = (Get-Date).ToString('s')
        $failed | ForEach-Object { "$stamp`t$_`t复测通过" } | Add-Content -LiteralPath $flakeLog -Encoding utf8
        Write-Host "FLAKY（首轮失败、复测通过，已记录）：$($failed -join ', ')" -ForegroundColor Magenta
        if ($StrictFlaky) { throw "Flaky tests detected: $($failed -join ', ')" }
    }
} finally { $env:BANAPIG_QT=$savedQt; $env:BANAPIG_MINGW=$savedMingw; $env:PATH=$savedPath; $env:QT_QPA_FONTDIR=$savedFontDirectory; $env:TEMP=$savedTemp; $env:TMP=$savedTmp; $env:BANAPIG_WG_SDK_MIHOMO=$savedSdkCore; Pop-Location }