param([string]$Msi='dist/Banapig-0.1.0-windows-x64-test-installer.msi')
$ErrorActionPreference='Stop'
$repo=Split-Path $PSScriptRoot -Parent
$msi=(Resolve-Path -LiteralPath $Msi).Path
$engine=New-Object -ComObject WindowsInstaller.Installer
$db=$engine.OpenDatabase($msi,0)
function ReadMsiProperty([string]$propertyName){$view=$db.OpenView("SELECT ``Value`` FROM ``Property`` WHERE ``Property``='$propertyName'");$view.Execute() | Out-Null;$r=$view.Fetch();$result=[string]$r.StringData(1);$view.Close() | Out-Null;return $result}
$product=ReadMsiProperty 'ProductCode';$name=ReadMsiProperty 'ProductName';$version=ReadMsiProperty 'ProductVersion'
if(!$name.EndsWith('-test') -or $engine.ProductState($product) -ne -1){throw 'Only a fresh isolated test product is authorized'}
[Runtime.InteropServices.Marshal]::FinalReleaseComObject($db)|Out-Null
$testRoot=Join-Path $repo ('build/installer-smoke/'+[guid]::NewGuid().ToString('N'))
$install=Join-Path $testRoot 'app';$data=Join-Path $testRoot 'data'
New-Item -ItemType Directory -Force $data | Out-Null
[IO.File]::WriteAllText("$data/preserved.txt",'preserved')
function RunMsi([string[]]$arguments){$p=Start-Process msiexec.exe -ArgumentList $arguments -WindowStyle Hidden -PassThru -Wait;return $p.ExitCode}
$code=RunMsi @('/i',('"'+$msi+'"'),'/qn','/norestart',('INSTALLDIR="'+$install+'"'),'BANAPIG_NOSHORTCUTS=1','/l*v',('"'+$testRoot+'/install.log"'))
if($code -ne 0){throw "Isolated MSI install failed: $code; log $testRoot/install.log"}
$expected=@('Banapig.exe','BanapigUpdater.exe','config','versions')
$actual=@(Get-ChildItem -LiteralPath $install | Select-Object -ExpandProperty Name | Sort-Object)
if(Compare-Object $expected $actual){throw 'Root layout differs from the managed contract'}
if(!(Test-Path "$install/config/install-proof.ini")){throw 'MSI install proof missing'}
$versionProcess=Start-Process -FilePath "$install/Banapig.exe" -ArgumentList '--version' -RedirectStandardOutput "$testRoot/version.txt" -WindowStyle Hidden -PassThru -Wait
if($versionProcess.ExitCode -ne 0 -or (Get-Content "$testRoot/version.txt" -Raw) -notmatch [regex]::Escape($version)){throw 'Stable launcher version probe failed'}
$qualificationData="$testRoot/qualification-data";$report="$testRoot/runtime.json"
$run=Start-Process -FilePath "$install/Banapig.exe" -ArgumentList @('--smoke-test','--data-dir',('"'+$qualificationData+'"'),'--runtime-report',('"'+$report+'"')) -WindowStyle Hidden -PassThru -Wait
if($run.ExitCode -ne 0 -or !(Test-Path $report)){throw 'Installed GUI isolated runtime probe failed'}
$state=Get-Content "$install/config/install-state.ini" -Raw
if($state -notmatch "pending=$([regex]::Escape($version))"){throw 'Diagnostic smoke must not consume the pending version'}
# Emulate a complete newer online payload. Its immutable files are not MSI-owned.
$source="$testRoot/online-source";New-Item -ItemType Directory -Force $source | Out-Null
Get-ChildItem -LiteralPath "$install/versions/$version" | Copy-Item -Destination $source -Recurse
$text=[IO.File]::ReadAllText("$source/payload.manifest").Replace("version`t$version`n","version`t99.0.0`n")
[IO.File]::WriteAllText("$source/payload.manifest",$text,[Text.UTF8Encoding]::new($false))
$hash=(Get-FileHash "$source/payload.manifest").Hash.ToLowerInvariant()
$stage=Start-Process -FilePath "$install/BanapigUpdater.exe" -ArgumentList @('--stage',('"'+$source+'"'),'99.0.0',$hash) -WindowStyle Hidden -PassThru -Wait
if($stage.ExitCode -ne 0 -or !(Test-Path "$install/versions/99.0.0/Banapig.exe")){throw 'Online payload installation probe failed'}
$code=RunMsi @('/x',$product,'/qn','/norestart','/l*v',('"'+$testRoot+'/uninstall.log"'))
if($code -ne 0){throw "Isolated MSI uninstall failed: $code; log $testRoot/uninstall.log"}
if((Test-Path $install) -or (Get-Content "$data/preserved.txt" -Raw) -ne 'preserved'){throw 'Uninstall cleanup/data preservation failed'}
[ordered]@{installed=$true;stable_launcher=$true;isolated_gui=$true;online_version_installed=$true;uninstalled=$true;data_preserved=$true;product=$product;test_root=$testRoot;system_proxy_writes=$false} | ConvertTo-Json | Set-Content "$testRoot/result.json"
Get-Content "$testRoot/result.json"
