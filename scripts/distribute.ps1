param(
 [ValidateSet('Portable','Installer','ReleaseCandidate')][string]$Tier='Portable',
 [string]$Preset='windows-mingw-open',
 [ValidatePattern('^Banapig-[A-Za-z0-9][A-Za-z0-9._-]*$')][string]$OutputName='',
 [string]$TestRegex='', [string[]]$TestTargets=@(), [string]$CoreRepository='', [string]$ProtectedSigningKeyFile='',
 [string]$EvidenceManifest='', [switch]$SkipVerification
)
$ErrorActionPreference='Stop'
$repo=Split-Path $PSScriptRoot -Parent
Push-Location $repo
try {
 $version=[regex]::Match((Get-Content CMakeLists.txt -Raw),'project\(Banapig VERSION ([0-9.]+)').Groups[1].Value
 if(!$OutputName){$OutputName=if($Tier -eq 'ReleaseCandidate'){"Banapig-$version-windows-x64-portable"}else{"Banapig-$version-$($Tier.ToLowerInvariant())-"+(Get-Date -Format 'yyyyMMdd-HHmmss')}}
 $stage=Join-Path $repo "dist/$OutputName"
 if((Test-Path -LiteralPath $stage) -or (Test-Path -LiteralPath "$stage.zip")){throw 'Output already exists; use a fresh name'}
 if($Tier -eq 'ReleaseCandidate'){
  if(!$CoreRepository){throw 'Release candidate requires the pinned Core source repository'}
  if($OutputName -ne "Banapig-$version-windows-x64-portable"){throw 'Release candidate OutputName must use the canonical version name'}
  if($SkipVerification){throw 'Release candidate requires the finalized and signed verification; -SkipVerification is for local builds'}
  $sourceRef=& python "$PSScriptRoot/ci_release_check.py" --source-ref HEAD --source-output "Banapig-$version-source"
  if($LASTEXITCODE){throw 'Release source inputs are not frozen'}
 }
 if($TestRegex -and !$TestTargets.Count){throw 'TestRegex requires explicit TestTargets to avoid testing stale binaries'}
 $targets=@('Banapig','BanapigTunService')
 if($Tier -ne 'Portable'){$targets+=@('BanapigLauncher','BanapigUpdater')}
 if($Tier -eq 'ReleaseCandidate'){& "$PSScriptRoot/build.ps1" -Preset $Preset}
 else {& "$PSScriptRoot/build.ps1" -Preset $Preset -Targets ($targets+$TestTargets)}
 if(!$?){throw 'Build failed'}
 $selection=if($Tier -eq 'ReleaseCandidate'){'default'}elseif($TestRegex){$TestRegex}else{'package-smoke-only'}
 if($selection -ne 'package-smoke-only'){
  $cached=& python "$PSScriptRoot/distribution_evidence.py" query --preset $Preset --selection $selection
  if($LASTEXITCODE){throw 'Cannot validate cached evidence'}
  if($cached -ne 'verified'){
   $inputIdentity=& python "$PSScriptRoot/distribution_evidence.py" identity --preset $Preset --selection $selection
   if($LASTEXITCODE){throw 'Cannot freeze verification input identity'}
   if($selection -eq 'default'){& "$PSScriptRoot/test.ps1" -Preset $Preset -StrictFlaky}
   else {& "$PSScriptRoot/test.ps1" -Preset $Preset -TestRegex $TestRegex -StrictFlaky}
   if(!$?){throw 'Tests failed; no passing receipt recorded'}
   & python "$PSScriptRoot/distribution_evidence.py" record --preset $Preset --selection $selection --expected-identity $inputIdentity
   if($LASTEXITCODE){throw 'Cannot record test evidence'}
  }else{Write-Output 'Reused matching verification receipt'}
 }
 & "$PSScriptRoot/package.ps1" -Preset $Preset -OutputName $OutputName -SkipVerification:($Tier -ne 'ReleaseCandidate')
 if(!$?){throw 'Packaging failed'}
 $evidence=Join-Path $repo "build/distribution-runs/$OutputName"
 & "$PSScriptRoot/ci_smoke.ps1" -PackageDirectory $stage -EvidenceDirectory "$evidence/smoke"
 if(!$?){throw 'Package smoke failed'}
 & python "$PSScriptRoot/ci_release_check.py" --package $stage --build "build/$Preset" --output "$evidence/payload.json"
 if($LASTEXITCODE){throw 'Payload verification failed'}
 if($Tier -ne 'Portable'){
  if($Tier -eq 'ReleaseCandidate'){
   $managed="dist/Banapig-$version-windows-x64-managed"
   $testInstaller="dist/Banapig-$version-windows-x64-test-installer.exe"
   $installerName="Banapig-$version-windows-x64-installer.exe"
   & "$PSScriptRoot/package-managed.ps1" -PayloadDirectory $stage -Preset $Preset -TestProduct
  }else{
   $managed="dist/$OutputName-managed"
   $testInstaller="dist/$OutputName-managed-test-installer.exe"
   $installerName="$OutputName-installer.exe"
   & "$PSScriptRoot/package-managed.ps1" -PayloadDirectory $stage -Preset $Preset -TestProduct -OutputName "$OutputName-managed"
  }
  if(!$?){throw 'Managed packaging failed'}
  & "$PSScriptRoot/test-managed-install.ps1" -Installer $testInstaller
  if(!$?){throw 'Installer verification failed'}
  & "$PSScriptRoot/build-installer.ps1" -ManagedDirectory $managed -Version $version -OutputName $installerName
  if(!$?){throw 'Installer build failed'}
 }
 if($Tier -eq 'ReleaseCandidate'){
  # IN26: NSIS is the user-selected installer; Inno upgrade compatibility is explicitly excluded.
  & "$PSScriptRoot/package-source.ps1" -CoreRepository $CoreRepository -OutputName "Banapig-$version-source"
  if(!$?){throw 'Source archive failed'}
  & "$PSScriptRoot/sign-update.ps1" -AssetDirectory dist -Version $version -ProtectedKeyFile $ProtectedSigningKeyFile
  if(!$?){throw 'Release metadata signing failed'}
  # 两阶段验证记录之二：全部负载、侧车、source.json 与已签 update 元数据齐备后合并为对外 verification。
  # 对外资产名沿用 CI/客户端已有的 package-verification.json（schema 2 内含 version）；版本化副本可选。
  if(Test-Path -LiteralPath 'dist/package-verification.json' -or Test-Path -LiteralPath 'dist/package-verification.json.sig'){throw 'dist already contains a release verification; move it out before rebuilding'}
  & python "$PSScriptRoot/release_verification.py" finalize --base "dist/Banapig-$version-package-verification.json" --assets-dir dist --output 'dist/package-verification.json'
  if($LASTEXITCODE){throw 'Release verification finalize failed'}
  & "$PSScriptRoot/sign-verification.ps1" -File 'dist/package-verification.json' -ProtectedKeyFile $ProtectedSigningKeyFile
  if($LASTEXITCODE){throw 'Release verification signing failed'}
  & python "$PSScriptRoot/release_verification.py" verify --file 'dist/package-verification.json' --sig 'dist/package-verification.json.sig' --trust-root "$PSScriptRoot/../resources/update-trust.json"
  if($LASTEXITCODE){throw 'Release verification signature check failed'}
  & python "$PSScriptRoot/release_verification.py" verify-content --file 'dist/package-verification.json' --package-dir $stage --assets-dir dist
  if($LASTEXITCODE){throw 'Release verification content check failed'}
  $portableHash=(Get-FileHash -LiteralPath "$stage.zip" -Algorithm SHA256).Hash.ToLowerInvariant()
  $exeHash=(Get-FileHash -LiteralPath "$stage/Banapig.exe" -Algorithm SHA256).Hash.ToLowerInvariant()
  & python "$PSScriptRoot/check_visual_manifest.py" --version $version --tag "v$version" --commit (& git -C $repo rev-parse HEAD) --portable-sha256 $portableHash --exe-sha256 $exeHash
  if($LASTEXITCODE){throw 'Visual sign-off manifest is missing or invalid'}
 }
 # 资格是证据的事实，不是脚本常量：给出清单才读取，缺省保持 false；不得在已有合格证据时改写为 false。
 $qualified=$false
 if($EvidenceManifest){
  if(!(Test-Path -LiteralPath $EvidenceManifest -PathType Leaf)){throw 'Evidence manifest not found'}
  $evidence=Get-Content -LiteralPath $EvidenceManifest -Raw | ConvertFrom-Json
  if($evidence.PSObject.Properties.Name -notcontains 'release_qualified' -or $evidence.release_qualified -isnot [bool]){throw 'Evidence manifest lacks a boolean release_qualified'}
  $qualified=[bool]$evidence.release_qualified
  if($qualified){
   $exeHash=(Get-FileHash -LiteralPath "$stage/Banapig.exe" -Algorithm SHA256).Hash.ToLowerInvariant()
   $coreHash=(Get-FileHash -LiteralPath "$stage/cores/mihomo.exe" -Algorithm SHA256).Hash.ToLowerInvariant()
   if($evidence.executable_sha256 -ne $exeHash -or $evidence.core_sha256 -ne $coreHash){throw 'Evidence manifest qualifies a different executable or core'}
  }
 }
 [ordered]@{schema=1;tier=$Tier;version=$version;test_selection=$selection;package="$OutputName.zip";sha256=(Get-FileHash "$stage.zip").Hash.ToLowerInvariant();remote_published=$false;release_qualified=$qualified}|
  ConvertTo-Json | Set-Content -LiteralPath "$stage.verification.json" -Encoding utf8
 Write-Output "$stage.zip"
}finally{Pop-Location}
