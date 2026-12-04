param([Parameter(Mandatory)][string]$ManagedDirectory,[Parameter(Mandatory)][ValidatePattern('^\d+\.\d+\.\d+$')][string]$Version,[switch]$TestProduct,[ValidatePattern('^[A-Za-z0-9._-]+\.exe$')][string]$OutputName='')
$ErrorActionPreference='Stop'
$repo=Split-Path $PSScriptRoot -Parent
$root=(Resolve-Path -LiteralPath $ManagedDirectory).Path
$suffix=if($TestProduct){'-test'}else{''}
$output=Join-Path $repo ('dist/'+$(if($OutputName){$OutputName}else{"Banapig-$Version-windows-x64$suffix-installer.exe"}))
if(Test-Path -LiteralPath $output){throw 'Installer output exists; choose a new OutputName'}
$compiler=(& python "$PSScriptRoot/prepare_nsis.py" | Select-Object -Last 1)
if($LASTEXITCODE -ne 0 -or !(Test-Path -LiteralPath $compiler)){throw 'Pinned NSIS preparation failed'}
$actual=(& $compiler /VERSION | Out-String).Trim()
if($actual -ne 'v3.13'){throw 'Unexpected NSIS compiler version'}
$work=Join-Path $repo ('build/nsis/'+[guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Force $work | Out-Null
$hash=(Get-FileHash -LiteralPath "$root/versions/$Version/payload.manifest").Hash.ToLowerInvariant()
$md5=[Security.Cryptography.MD5]::Create();$product='{'+([guid]::new($md5.ComputeHash([Text.Encoding]::UTF8.GetBytes("Banapig/NSIS/current-user/$suffix")))).ToString().ToUpperInvariant()+'}'
function NsisText([string]$value){return $value.Replace('/','\').Replace('$','$$').Replace('"','$\"')}
$defines=@{MANAGED_DIR=$root;OUTPUT_FILE=$output;VERSION=$Version;PRODUCT_SUFFIX=$suffix;PRODUCT_ID=$product;PAYLOAD_HASH=$hash;BRAND_ICON="$repo/resources/brand/banapig-app-icon.ico";REPO_ROOT=$repo}
$lines=@($defines.GetEnumerator() | ForEach-Object {'!define '+$_.Key+' "'+(NsisText $_.Value)+'"'})
if($TestProduct){$lines+='!define TEST_PRODUCT'}
[IO.File]::WriteAllLines("$work/build-config.nsh",$lines,[Text.UTF8Encoding]::new($false))
& python "$PSScriptRoot/installer_ui_tokens.py" --source "$repo/src/ui/design/ShadowrocketStyle.h" --output "$work/ui-tokens.nsh"
if($LASTEXITCODE){throw 'NSIS design token generation failed'}
& $compiler /INPUTCHARSET UTF8 /V3 "/X!addincludedir $work" "$repo/resources/installer/banapig.nsi"
if($LASTEXITCODE -ne 0 -or !(Test-Path -LiteralPath $output)){throw 'NSIS compilation failed'}
$sha=(Get-FileHash -LiteralPath $output).Hash.ToLowerInvariant()
[IO.File]::WriteAllText("$output.sha256","$sha  $([IO.Path]::GetFileName($output))`n")
[ordered]@{schema=1;kind='nsis';architecture='x86';payload_architecture='x64';generation=1;uninstall_relative='Uninstall.exe';version=$Version;test_product=[bool]$TestProduct;product=$product;sha256=$sha;payload_sha256=$hash} | ConvertTo-Json | Set-Content -LiteralPath "$output.json" -Encoding utf8
Write-Output $output
