param(
    [Parameter(Mandatory)][string]$InputDirectory,
    [Parameter(Mandatory)][string]$AssetDirectory,
    [Parameter(Mandatory)][string]$PackageDirectory,
    [Parameter(Mandatory)][ValidatePattern('^\d+\.\d+\.\d+$')][string]$Version,
    [Parameter(Mandatory)][ValidatePattern('^[a-f0-9]{40}$')][string]$Commit,
    [string]$ProtectedKeyFile = ''
)
$ErrorActionPreference = 'Stop'
$tool = Join-Path $PSScriptRoot 'release_verification.py'
$trust = Join-Path $PSScriptRoot '../resources/update-trust.json'
$inputRoot = (Resolve-Path -LiteralPath $InputDirectory).Path
$base = Join-Path $inputRoot "Banapig-$Version-package-verification.json"
$record = Get-Content -LiteralPath $base -Raw | ConvertFrom-Json
if ($record.version -ne $Version -or $record.commit -ne $Commit) { throw 'Package record does not match the frozen build' }
if (Test-Path -LiteralPath $AssetDirectory) { throw 'Release staging already exists; use a fresh directory' }
$names = @(& python $tool asset-names $Version)
if ($LASTEXITCODE) { throw 'Cannot determine public asset set' }
$generated = @("Banapig-$Version-update.json", "Banapig-$Version-update.json.sig", 'package-verification.json', 'package-verification.json.sig')
$assetRoot = (New-Item -ItemType Directory -Path $AssetDirectory).FullName
foreach ($name in $names) {
    if ($name -notin $generated) {
        Copy-Item -LiteralPath (Join-Path $inputRoot $name) -Destination $assetRoot
    }
}

# Update metadata must exist before the package proof can bind its exact bytes.
$channel = if ($record.channel -eq 'qualified') { 'stable' } else { 'preview' }
& "$PSScriptRoot/sign-update.ps1" -AssetDirectory $assetRoot -Version $Version -Channel $channel -ProtectedKeyFile $ProtectedKeyFile
$proof = Join-Path $assetRoot 'package-verification.json'
& python $tool finalize --base $base --assets-dir $assetRoot --output $proof
if ($LASTEXITCODE) { throw 'Release verification finalization failed' }
& "$PSScriptRoot/sign-verification.ps1" -File $proof -ProtectedKeyFile $ProtectedKeyFile
& python $tool verify-release --file $proof --sig "$proof.sig" --trust-root $trust --version $Version --commit $Commit --assets-dir $assetRoot
if ($LASTEXITCODE) { throw 'Signed release asset verification failed' }
& python $tool verify-content --file $proof --package-dir $PackageDirectory --assets-dir $assetRoot
if ($LASTEXITCODE) { throw 'Package and release asset identity check failed' }
