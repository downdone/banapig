param(
    [string]$Preset = 'windows-mingw',
    [ValidatePattern('^Banapig-[A-Za-z0-9][A-Za-z0-9._-]*$')][string]$OutputName = '',
    [switch]$Release,
    [string]$EvidenceManifest = '',
    [switch]$SkipVerification
)
$ErrorActionPreference = 'Stop'
$projectRoot = Split-Path $PSScriptRoot -Parent
$versionMatch = [regex]::Match((Get-Content (Join-Path $projectRoot 'CMakeLists.txt') -Raw), 'project\(Banapig VERSION ([0-9]+\.[0-9]+\.[0-9]+)')
if (!$versionMatch.Success) { throw 'CMake version missing' }
$cmakeVersion = $versionMatch.Groups[1].Value
if (!$OutputName) { $OutputName = "Banapig-$cmakeVersion-windows-x64-portable" }
if ($Release) {
    if (!$EvidenceManifest) { throw 'Formal release requires verified evidence manifest' }
    if ($SkipVerification) { throw 'Formal release requires the versioned verification record; -SkipVerification is for local debugging only' }
    python "$PSScriptRoot/release_gate.py" $EvidenceManifest --app "$projectRoot/build/$Preset/bin/Banapig.exe" --core "$projectRoot/cores/mihomo.exe"
    if ($LASTEXITCODE -ne 0) { throw 'Release qualification gate rejected incomplete/failed evidence' }
}
# 中间件只服务规范发布包：非规范 -OutputName（如时间戳本地包）没有可绑定的 portable 资产名，默认拒绝。
$packageRecordPath = $null
if (!$SkipVerification) {
    $canonicalOutputName = "Banapig-$cmakeVersion-windows-x64-portable"
    if ($OutputName -ne $canonicalOutputName) { throw "Package verification record requires the canonical release name '$canonicalOutputName'; use -SkipVerification for local builds" }
    $packageRecordPath = Join-Path $projectRoot "dist/Banapig-$cmakeVersion-package-verification.json"
    # 在替换 stage/ZIP 之前检查，避免旧记录与新字节脱节。
    if (Test-Path -LiteralPath $packageRecordPath) { throw "Package verification record already exists; never overwrite it: $packageRecordPath" }
}
$stageDirectory = Join-Path $projectRoot "dist/$OutputName"
$buildDirectory = Join-Path $projectRoot "build/$Preset"
$payloadPlan = Join-Path $PSScriptRoot 'package-files.json'
$qtKit = if ($Preset -eq 'windows-mingw') { $env:BANAPIG_QT } elseif ($Preset -in @('windows-mingw-open','windows-ci')) { "$projectRoot/build/_deps/qt-open" } else { $env:BANAPIG_QT_MSVC }
if (!$qtKit -or !(Test-Path "$qtKit/bin/windeployqt.exe")) { throw 'Matching Qt kit required' }
if (!(Test-Path "$buildDirectory/bin/Banapig.exe")) { throw 'Build Banapig first' }
if (!(Test-Path "$projectRoot/cores/mihomo.exe") -or !(Test-Path "$projectRoot/cores/manifest.json")) { throw 'Verified/supplied core and manifest required; run bootstrap' }
$manifest = Get-Content "$projectRoot/cores/manifest.json" -Raw | ConvertFrom-Json
$actualHash = (Get-FileHash "$projectRoot/cores/mihomo.exe" -Algorithm SHA256).Hash.ToLowerInvariant()
if ($actualHash -ne $manifest.executable_sha256) { throw 'Core changed since manifest was written' }
$releaseCore = (Get-Content "$projectRoot/dependencies.lock.json" -Raw | ConvertFrom-Json).'mihomo-release'
if ($null -ne $releaseCore -and ($actualHash -ne $releaseCore.executable_sha256 -or $manifest.version -ne $releaseCore.version -or $manifest.origin -ne $releaseCore.origin -or $manifest.source_commit -ne $releaseCore.source_commit)) { throw 'Package core differs from pinned Banapig release core; run bootstrap' }
if (Test-Path $stageDirectory) {
    $resolvedStage = (Resolve-Path -LiteralPath $stageDirectory).Path
    $resolvedDist = [IO.Path]::GetFullPath((Join-Path $projectRoot 'dist')) + [IO.Path]::DirectorySeparatorChar
    if (!$resolvedStage.StartsWith($resolvedDist, [StringComparison]::OrdinalIgnoreCase)) { throw 'Unsafe staging path' }
    if ((Get-Item -LiteralPath $resolvedStage).Attributes -band [IO.FileAttributes]::ReparsePoint) { throw 'Staging directory cannot be a reparse point' }
    $running = @(Get-Process | Where-Object { $_.Path -and $_.Path.StartsWith($resolvedStage + [IO.Path]::DirectorySeparatorChar, [StringComparison]::OrdinalIgnoreCase) })
    if ($running.Count) { throw 'Target package is running; exit it or use a new OutputName' }
    Remove-Item -LiteralPath $resolvedStage -Recurse -Force
}
New-Item -ItemType Directory -Force $stageDirectory | Out-Null
Copy-Item -LiteralPath "$buildDirectory/bin/Banapig.exe" -Destination $stageDirectory
Copy-Item -LiteralPath "$buildDirectory/bin/BanapigTunService.exe" -Destination $stageDirectory
$wireGuardHelper = "$buildDirectory/bin/BanapigWireGuard.exe"
$wireGuardHashHeader = Get-Content -Raw -LiteralPath "$buildDirectory/generated/wireguard_hash.h"
$wireGuardExpected = [regex]::Match($wireGuardHashHeader, 'BANAPIG_WIREGUARD_SHA256 "([0-9a-f]{64})"').Groups[1].Value
if (!$wireGuardExpected -or (Get-FileHash -LiteralPath $wireGuardHelper).Hash -ine $wireGuardExpected) {
    throw 'WireGuard helper does not match the fixed service hash'
}
Copy-Item -LiteralPath $wireGuardHelper -Destination $stageDirectory
& "$PSScriptRoot/prepare-wintun.ps1" -Destination $stageDirectory
if ($Preset -like 'windows-mingw*' -or $Preset -eq 'windows-ci') { $compilerBin=if ($Preset -eq 'windows-ci') { "$env:BANAPIG_MINGW/bin" } else { "$env:BANAPIG_MINGW/bin" }; $env:PATH = "$compilerBin;$qtKit/bin;$env:PATH" }
& "$qtKit/bin/windeployqt.exe" --release --no-translations --no-system-d3d-compiler --no-system-dxc-compiler --no-opengl-sw --skip-plugin-types iconengines,imageformats,generic "$stageDirectory/Banapig.exe"
if ($LASTEXITCODE -ne 0) { throw 'Qt deployment failed' }
& python "$PSScriptRoot/package_payload.py" stage --root $stageDirectory --repo $projectRoot --plan $payloadPlan
if ($LASTEXITCODE -ne 0) { throw 'Portable payload allowlist rejected deployment' }
$cliVersion=(& "$stageDirectory/Banapig.exe" --version | Out-String).Trim()
if ($LASTEXITCODE -ne 0 -or $cliVersion -notmatch '^Banapig ([0-9]+\.[0-9]+\.[0-9]+)$') { throw 'Packaged CLI version could not be verified' }
$expectedVersion=$Matches[1]
foreach ($name in @('Banapig.exe','BanapigTunService.exe')) {
    $peVersion=(Get-Item -LiteralPath "$stageDirectory/$name").VersionInfo
    if ($peVersion.FileVersion -ne $expectedVersion -or $peVersion.ProductVersion -ne $expectedVersion) { throw "CLI/PE version mismatch: $name" }
}
$files=@(Get-ChildItem -LiteralPath $stageDirectory -File -Recurse | Sort-Object FullName | ForEach-Object {
    [ordered]@{path=[IO.Path]::GetRelativePath($stageDirectory,$_.FullName).Replace('\','/');sha256=(Get-FileHash -LiteralPath $_.FullName).Hash.ToLowerInvariant();bytes=$_.Length}
})
$runtimeFiles=@($files | Where-Object { $_.path -match '\.(exe|dll)$|^qt.conf$' })
$fingerprintText=($runtimeFiles | ForEach-Object { "$($_.path)=$($_.sha256)" }) -join "`n"
$fingerprint=[Convert]::ToHexString([Security.Cryptography.SHA256]::HashData([Text.Encoding]::UTF8.GetBytes($fingerprintText))).ToLowerInvariant()
if ($Release) { $evidence=Get-Content -LiteralPath $EvidenceManifest -Raw | ConvertFrom-Json; if ($evidence.runtime_fingerprint -ne $fingerprint) { throw 'Staged runtime differs from qualified candidate' } }
[ordered]@{schema=1;version=(Get-Item -LiteralPath "$stageDirectory/Banapig.exe").VersionInfo.ProductVersion;release_qualified=[bool]$Release;
    executable_sha256=(Get-FileHash -LiteralPath "$stageDirectory/Banapig.exe").Hash.ToLowerInvariant();core_sha256=$actualHash;runtime_fingerprint=$fingerprint;files=$files} |
    ConvertTo-Json -Depth 5 | Set-Content -LiteralPath "$stageDirectory/package-manifest.json" -Encoding utf8
& python "$PSScriptRoot/package_payload.py" verify --root $stageDirectory --plan $payloadPlan
if ($LASTEXITCODE -ne 0) { throw 'Portable payload integrity verification failed' }
$zipPath = Join-Path $projectRoot "dist/$OutputName.zip"
Compress-Archive -Path "$stageDirectory/*" -DestinationPath $zipPath -Force -CompressionLevel Optimal
$packageHash = (Get-FileHash -LiteralPath $zipPath -Algorithm SHA256).Hash.ToLowerInvariant()
Set-Content -LiteralPath ($zipPath + '.sha256') -Value ($packageHash + '  ' + [IO.Path]::GetFileName($zipPath)) -Encoding utf8
# 两阶段验证记录之一：包记录只绑定本次 package 本身（文件、ZIP、commit），不要求其余发布资产。
# 它仅写 dist/Banapig-<版本>-package-verification.json；对外资产 dist/package-verification.json 只由 finalize 产出。
if (!$SkipVerification) {
    if (!(Get-Command python -ErrorAction SilentlyContinue)) { throw 'Python is required to generate the package verification record; use -SkipVerification only for local debugging' }
    $commit = (& git -C $projectRoot rev-parse --verify 'HEAD^{commit}' | Out-String).Trim()
    if ($LASTEXITCODE -ne 0 -or $commit -notmatch '^[0-9a-f]{40}$') { throw 'Package verification requires the packaged git commit' }
    if ((& git -C $projectRoot status --porcelain --untracked-files=no | Out-String).Trim()) { throw 'Package verification requires a clean tracked working tree; use -SkipVerification for local debugging' }
    # 资格通道随 -Release：preview 记录不得声明 package-manifest.release_qualified=true。
    $verificationChannel = if ($Release) { 'qualified' } else { 'preview' }
    & python "$PSScriptRoot/release_verification.py" generate --version $expectedVersion --tag "v$expectedVersion" --commit $commit --channel $verificationChannel --package-dir $stageDirectory --output $packageRecordPath
    if ($LASTEXITCODE -ne 0) { throw 'Package verification record generation failed' }
    if (!(Test-Path -LiteralPath $packageRecordPath -PathType Leaf)) { throw 'Package verification record was not written' }
    Write-Output "Package verification: $packageRecordPath"
}
& "$projectRoot/src/platform/windows/RefreshAppIcon.ps1" -Path "$stageDirectory/Banapig.exe"
Get-FileHash -LiteralPath $zipPath -Algorithm SHA256 | Format-List
Write-Output "Portable release candidate: $stageDirectory"
