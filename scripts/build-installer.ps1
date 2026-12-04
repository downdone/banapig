param([Parameter(Mandatory)][string]$ManagedDirectory,[Parameter(Mandatory)][ValidatePattern('^\d+\.\d+\.\d+$')][string]$Version,[switch]$TestProduct,[ValidatePattern('^[A-Za-z0-9._-]+\.exe$')][string]$OutputName='')
$ErrorActionPreference='Stop'
$repo=Split-Path $PSScriptRoot -Parent
$root=(Resolve-Path -LiteralPath $ManagedDirectory).Path
$suffix=if($TestProduct){'-test'}else{''}
$output=Join-Path $repo ('dist/'+$(if($OutputName){$OutputName}else{"Banapig-$Version-windows-x64$suffix-installer.exe"}))
if(Test-Path -LiteralPath $output){throw 'Installer output exists; choose a new OutputName'}
$compiler=(& python "$PSScriptRoot/prepare_inno.py" | Select-Object -Last 1)
if($LASTEXITCODE -ne 0 -or !(Test-Path -LiteralPath $compiler)){throw 'Pinned Inno Setup preparation failed'}
$actual=(& $compiler --version | Out-String).Trim()
if($actual -ne '7.1.1'){throw 'Unexpected Inno compiler version'}
$work=Join-Path $repo ('build/inno/'+[guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Force $work | Out-Null
$hash=(Get-FileHash -LiteralPath "$root/versions/$Version/payload.manifest").Hash.ToLowerInvariant()
$product=if($TestProduct){'{003E2BAE-68E9-63B6-6C00-4FED75228C96}'}else{'{35136DB4-633A-D0D9-116E-2A375A3691D0}'}
$legacy=if($TestProduct){'{41D7961B-A34F-6CE6-81DB-403CD89547FA}'}else{'{FF173DA5-8247-D0EF-18DA-C8421A93C6D1}'}
function InnoText([string]$value){return $value.Replace('"','""')}
$defines=@{ManagedDir=$root;OutputDir=(Split-Path $output -Parent);OutputBase=[IO.Path]::GetFileNameWithoutExtension($output);AppVersion=$Version;ProductSuffix=$suffix;ProductId=$product;LegacyId=$legacy;PayloadHash=$hash;BrandIcon="$repo/resources/brand/banapig-app-icon.ico";RepoRoot=$repo}
$lines=@($defines.GetEnumerator() | ForEach-Object {'#define '+$_.Key+' "'+(InnoText $_.Value)+'"'})
if($TestProduct){$lines+='#define TestProduct'}
[IO.File]::WriteAllLines("$work/build-config.iss",$lines,[Text.UTF8Encoding]::new($false))
& $compiler --no-ide-signtools "--include-dirs=$work" "$repo/resources/installer/banapig.iss"
if($LASTEXITCODE -ne 0 -or !(Test-Path -LiteralPath $output)){throw 'Inno compilation failed'}
& python -c "import sys;sys.path.insert(0,sys.argv[1]);from pathlib import Path;from prepare_inno import amd64;assert amd64(Path(sys.argv[2])), 'Installer must be AMD64'" $PSScriptRoot $output
if($LASTEXITCODE -ne 0){throw 'Installer architecture mismatch'}
$sha=(Get-FileHash -LiteralPath $output).Hash.ToLowerInvariant()
[IO.File]::WriteAllText("$output.sha256","$sha  $([IO.Path]::GetFileName($output))`n")
[ordered]@{schema=1;kind='inno-setup';architecture='x64';version=$Version;test_product=[bool]$TestProduct;product=$product;sha256=$sha;payload_sha256=$hash;uninstall_relative='config/uninstaller/unins000.exe'} | ConvertTo-Json | Set-Content -LiteralPath "$output.json" -Encoding utf8
Write-Output $output
