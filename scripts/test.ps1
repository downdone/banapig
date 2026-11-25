param([string]$Preset='windows-mingw', [string]$TestRegex='', [ValidateSet('unit','integration','scenario','ui','system-gated')][string]$Layer='', [switch]$WireGuardSdk, [switch]$WithMihomo, [switch]$StrictFlaky)
$ErrorActionPreference = 'Stop'
$projectRoot = Split-Path $PSScriptRoot -Parent
$savedFontDirectory=$env:QT_QPA_FONTDIR
$savedTemp=$env:TEMP
$savedTmp=$env:TMP
$savedSdkCore=$env:MLASH_WG_SDK_MIHOMO
Push-Location $projectRoot
try {
    $testTemp=Join-Path $projectRoot 'build/test-temp'
    New-Item -ItemType Directory -Force -Path $testTemp | Out-Null
    $env:TEMP=$testTemp
    $env:TMP=$testTemp
    if ($WithMihomo -and !$WireGuardSdk) { throw 'WithMihomo requires WireGuardSdk' }
    if ($WireGuardSdk) {
        $env:MLASH_WG_SDK_MIHOMO=$null
        if ($WithMihomo) {
            $core=Join-Path $projectRoot 'cores/mihomo.exe'
            $lock=Get-Content -Raw -LiteralPath (Join-Path $projectRoot 'cores/manifest.json') | ConvertFrom-Json
            if ((Get-FileHash -LiteralPath $core -Algorithm SHA256).Hash -ine $lock.executable_sha256) {
                throw 'The selected Mihomo executable does not match cores/manifest.json'
            }
            $env:MLASH_WG_SDK_MIHOMO=$core
        }
        & go -C (Join-Path $projectRoot 'src/core/wireguard') test -mod=readonly -count=1 -timeout 45s -v ./...
        if ($LASTEXITCODE -ne 0) { throw 'WireGuard SDK tests failed' }
        return
    }
    if (!$env:QT_QPA_FONTDIR -and $env:OS -eq 'Windows_NT') { $env:QT_QPA_FONTDIR=Join-Path $env:SystemRoot 'Fonts' }
    $ctestArgs = @('--preset', $Preset, '--no-tests=error')
    if ($TestRegex) { $ctestArgs += @('--tests-regex', $TestRegex) }
    if ($Layer) { $ctestArgs += @('--label-regex', "^$([regex]::Escape($Layer))$") }
    & ctest @ctestArgs
    if ($LASTEXITCODE -ne 0) {
        # 间歇性失败必须先"复测一次"再判定：两次都失败才是真回归。
        # 复测通过时不静默放过——显式打印 FLAKY 并写入 build/test-temp/flaky.log，供验证报告引用。
        $failed = @()
        $report = Join-Path (Join-Path $projectRoot 'build') 'Testing/Temporary/LastTestsFailed.log'
        if (Test-Path $report) {
            $failed = @(Get-Content $report | Where-Object { $_ -match '^\d+:' } | ForEach-Object { ($_ -split ':',2)[1] })
        }
        if (!$failed) { throw 'Tests failed (no failed-test list to retry)' }
        # 测试把结果写进 XML 且控制台无输出，失败时必须自己把断言捞出来，否则无从定位。
        $failureDir = Join-Path $testTemp ("failures-" + (Get-Date).ToString('yyyyMMdd-HHmmss'))
        New-Item -ItemType Directory -Force -Path $failureDir | Out-Null
        foreach ($xmlFile in Get-ChildItem -Path (Join-Path $projectRoot 'build') -Filter '*.xml' -Recurse -File) {
            $text = Get-Content -LiteralPath $xmlFile.FullName -Raw -ErrorAction SilentlyContinue
            if (!$text -or $text -notmatch 'type="fail"') { continue }
            Copy-Item -LiteralPath $xmlFile.FullName -Destination $failureDir -Force
            [xml]$doc = $text
            foreach ($case in $doc.SelectNodes('//TestFunction')) {
                foreach ($incident in $case.SelectNodes('Incident[@type="fail"]')) {
                    $description = ($case.SelectNodes('Message/Description') | ForEach-Object { $_.InnerText }) -join ' | '
                    Write-Host ("  FAIL {0} :: {1} :: {2}" -f $xmlFile.BaseName, $case.GetAttribute('name'), $description) -ForegroundColor Red
                }
            }
        }
        Write-Host "失败证据已复制到：$failureDir" -ForegroundColor Red
        Write-Host "首轮失败 $($failed.Count) 项，复测一次：$($failed -join ', ')" -ForegroundColor Yellow
        & ctest @ctestArgs --rerun-failed
        if ($LASTEXITCODE -ne 0) { throw "Tests failed twice: $($failed -join ', ')" }
        $flakeLog = Join-Path $testTemp 'flaky.log'
        $stamp = (Get-Date).ToString('s')
        $failed | ForEach-Object { "$stamp`t$_`t复测通过" } | Add-Content -LiteralPath $flakeLog -Encoding utf8
        Write-Host "FLAKY（首轮失败、复测通过，已记录）：$($failed -join ', ')" -ForegroundColor Magenta
        if ($StrictFlaky) { throw "Flaky tests detected: $($failed -join ', ')" }
    }
} finally { $env:QT_QPA_FONTDIR=$savedFontDirectory; $env:TEMP=$savedTemp; $env:TMP=$savedTmp; $env:MLASH_WG_SDK_MIHOMO=$savedSdkCore; Pop-Location }