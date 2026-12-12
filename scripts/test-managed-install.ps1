param([Parameter(Mandatory)][string]$Installer)
$ErrorActionPreference='Stop'
$repo=Split-Path $PSScriptRoot -Parent
$setup=(Resolve-Path -LiteralPath $Installer).Path
$metadata=Get-Content -LiteralPath "$setup.json" -Raw | ConvertFrom-Json
if($metadata.kind -notin @('nsis','inno-setup') -or !$metadata.test_product -or (Get-FileHash -LiteralPath $setup).Hash -ine $metadata.sha256){throw 'Only a verified isolated installer test product is authorized'}
$native=$metadata.kind -eq 'inno-setup'
if($native -and ($metadata.product -ne '{003E2BAE-68E9-63B6-6C00-4FED75228C96}' -or $metadata.uninstall_relative -ne 'config/uninstaller/unins000.exe')){throw 'Unexpected isolated native product identity'}
$reg='HKCU:\Software\Banapig-test'
$integrationReg='HKCU:\Software\BanapigInstallerIntegration-test'
if(Test-Path -LiteralPath $integrationReg){throw 'Isolated integration namespace already exists; do not overwrite another run'}
if(Test-Path -LiteralPath $reg){throw 'Test product already installed; do not overwrite another run'}
$testRoot=[IO.Path]::GetFullPath((Join-Path $repo ('build/installer-smoke/'+[guid]::NewGuid().ToString('N'))))
$install=Join-Path $testRoot '中文 安装目录';$data=Join-Path $testRoot 'data'
New-Item -ItemType Directory -Force $data | Out-Null
[IO.File]::WriteAllText("$data/preserved.txt",'preserved')
function RunExe([string]$exe,[string[]]$arguments,[int]$timeout=120000){
 Write-Output ("INSTALLER-PROBE " + [IO.Path]::GetFileName($exe)) | Write-Host
 $probe=Join-Path $testRoot ([guid]::NewGuid().ToString('N'))
 $script:lastProbeOutput=$probe+'.stdout'
 if($native -and ($exe -eq $setup -or [IO.Path]::GetFileName($exe) -eq 'unins000.exe')){
  $arguments=@($arguments | ForEach-Object {
   if($_ -eq '/S'){'/VERYSILENT';'/SUPPRESSMSGBOXES';'/NORESTART'}
   elseif($_.StartsWith('/D=')){'"/DIR='+$_.Substring(3)+'"'}
   elseif(!$_.StartsWith('_?=')){$_}
  })
  $arguments+=('"/LOG='+$probe+'.log"')
 }
 # Inno的等待启动器退出不代表卸载克隆已清理自身；下一独立场景须等维护所有权释放。
 if($native){
  for($attempt=0;$attempt -lt 100;$attempt++){
   $gate=$null
   try{$gate=[Threading.Mutex]::OpenExisting('Local\Banapig.Installer-test')}
   catch [Threading.WaitHandleCannotBeOpenedException]{break}
   finally{if($gate){$gate.Dispose()}}
   if($attempt -eq 99){throw 'Previous maintenance process has not released its mutex'}
   Start-Sleep -Milliseconds 100
  }
 }
 $p=Start-Process -FilePath $exe -ArgumentList $arguments -WindowStyle Hidden -PassThru -RedirectStandardOutput ($probe+'.stdout') -RedirectStandardError ($probe+'.stderr')
 if(!$p.WaitForExit($timeout)){throw "Installer test process timed out; PID $($p.Id)"}
 return $p.ExitCode
}
# Scenarios share choices; RunExe adapts only the installer's declared command-line protocol.
if(!$native){
 # Inno-owned directories are not adopted, even if they contain a familiar product name.
 $innoRoot=Join-Path $testRoot 'inno-owned'
 New-Item -ItemType Directory -Force "$innoRoot/config"|Out-Null
 [IO.File]::WriteAllText("$innoRoot/config/install-proof.ini","[Banapig]`nProduct={003E2BAE-68E9-63B6-6C00-4FED75228C96}`n")
 [IO.File]::WriteAllText("$innoRoot/keep.txt",'inno-owned-data')
 if((RunExe $setup @('/S',('/D='+$innoRoot))) -eq 0){throw 'NSIS adopted an Inno-owned root'}
 if((Get-Content "$innoRoot/keep.txt" -Raw) -ne 'inno-owned-data' -or (Test-Path "$innoRoot/Banapig.exe")){throw 'Rejected Inno root was changed'}
}
$code=RunExe $setup @('/S',('/D='+$install))
if($code -ne 0){throw "Installer failed: $code"}
if (!$native) {
 $updater=Join-Path $install 'BanapigUpdater.exe'
 $launcher=Join-Path $install 'Banapig.exe'
 if ((RunExe $updater @('--gate-name',('"'+$install+'"'))) -ne 0) { throw 'Cannot determine isolated maintenance lock' }
 $gateName=(Get-Content -LiteralPath $lastProbeOutput -Raw).Trim()
 if ($gateName -notmatch '^Local\\Banapig\.Maintenance\.\d+$') { throw 'Unexpected maintenance lock name' }
 $stateBefore=(Get-FileHash -LiteralPath "$install/config/install-state.ini").Hash
 $gate=[Threading.Mutex]::new($false,$gateName)
 $held=$false
 try {
  $held=$gate.WaitOne(0)
  if (!$held) { throw 'Isolated maintenance lock is already occupied' }
  if ((RunExe $launcher @('--version') 10000) -ne 125) { throw 'Launcher bypassed the installer gate' }
  if ((RunExe $setup @('/S',('/D='+$install)) 30000) -eq 0) { throw 'Second installer bypassed the gate' }
  if ((Get-FileHash -LiteralPath "$install/config/install-state.ini").Hash -ne $stateBefore) { throw 'A blocked operation modified version state' }
 } finally {
  if ($held) { $gate.ReleaseMutex() }
  $gate.Dispose()
 }
 if ((RunExe $launcher @('--version') 10000) -ne 0) { throw 'Launcher did not recover after releasing the gate' }
}
$expected=@('Banapig.exe','BanapigUpdater.exe','config','versions')
if(!$native){$expected+='Uninstall.exe'}
$expected=$expected|Sort-Object
$actual=@(Get-ChildItem -LiteralPath $install | Select-Object -ExpandProperty Name | Sort-Object)
if(Compare-Object $expected $actual){throw 'Root layout differs from installer contract'}
if((Get-ItemProperty -LiteralPath $reg).InstallLocation -ne $install){throw 'Current-user install registration mismatch'}
if((Get-Content "$install/config/install-proof.ini" -Raw) -notmatch [regex]::Escape($metadata.product)){throw 'Installer ownership proof missing'}
$uninstaller=if($native){Join-Path $install $metadata.uninstall_relative}else{"$install/Uninstall.exe"}
if($native){
 & python -c "import sys;sys.path.insert(0,sys.argv[1]);from pathlib import Path;from prepare_inno import amd64;assert amd64(Path(sys.argv[2])), 'Uninstaller must be AMD64'" $PSScriptRoot $uninstaller
 if($LASTEXITCODE){throw 'Native uninstaller architecture mismatch'}
}
$shortcutRoot=Join-Path $testRoot 'shortcuts'
if(!('BanapigShortcutReader' -as [type])){Add-Type -Path (Join-Path $PSScriptRoot '../tests/windows/ShortcutReader.cs')}
$shortcutEvidence=@()
# WScript normalizes target separators; compare canonical paths, never their incidental spelling.
function SameShortcutPath([string]$actual,[string]$expected){
 if([string]::IsNullOrWhiteSpace($actual)){return $false}
 try{return [string]::Equals([IO.Path]::GetFullPath($actual),[IO.Path]::GetFullPath($expected),[StringComparison]::OrdinalIgnoreCase)}catch{return $false}
}
foreach($folder in @('Desktop','Programs')){
 $link=Join-Path $shortcutRoot "$folder/Banapig.lnk"
 if(!(Test-Path -LiteralPath $link)){throw "Missing $folder shortcut"}
 $shortcut=[BanapigShortcutReader]::Read($link)
 $expectedTarget=Join-Path $install 'Banapig.exe'
 $pathsMatch=(SameShortcutPath $shortcut[0] $expectedTarget) -and (SameShortcutPath $shortcut[1] $install)
 $shortcutEvidence+=[ordered]@{folder=$folder;target=$shortcut[0];working_directory=$shortcut[1];expected_target=$expectedTarget;expected_working_directory=$install;paths_match=$pathsMatch}
 $shortcutEvidence|ConvertTo-Json -Depth 3|Set-Content -LiteralPath "$testRoot/shortcut-verification.json" -Encoding utf8
 if(!$pathsMatch){throw "Wrong $folder shortcut path; actual values: $testRoot/shortcut-verification.json"}
 [IO.File]::WriteAllText((Join-Path $shortcutRoot "$folder/keep.txt"),'unrelated shortcut file')
}

$version=$metadata.version
if((RunExe "$install/Banapig.exe" @('--version')) -ne 0){throw 'Stable launcher version probe failed'}
if((Get-Content -LiteralPath $script:lastProbeOutput -Raw).Trim() -ne "Banapig $version"){throw 'Installed launcher/GUI version mismatch'}
$noConsole=Start-Process -FilePath "$install/Banapig.exe" -ArgumentList '--version' -WindowStyle Hidden -PassThru
if(!$noConsole.WaitForExit(10000) -or $noConsole.ExitCode -ne 0){throw 'No-console version probe must exit without a dialog'}
$qualificationData="$testRoot/qualification-data";$report="$testRoot/runtime.json"
if((RunExe "$install/Banapig.exe" @('--smoke-test','--data-dir',('"'+$qualificationData+'"'),'--runtime-report',('"'+$report+'"'))) -ne 0 -or !(Test-Path $report)){throw 'Installed GUI runtime probe failed'}
if(!(Get-Content $report -Raw | ConvertFrom-Json).tray_icon_ready){throw 'Installed tray icon missing'}
if(!$native){
 # Deny replacement of the uninstaller after version validation to interrupt repair inside the write phase.
 $statePath=Join-Path $install 'config/install-state.ini'
 $oldState=(Get-FileHash -LiteralPath $statePath).Hash
 $oldUninstaller=(Get-FileHash -LiteralPath $uninstaller).Hash
 $lease=[IO.File]::Open($uninstaller,[IO.FileMode]::Open,[IO.FileAccess]::Read,[IO.FileShare]::Read)
 try{
  if((RunExe $setup @('/S',('/D='+$install))) -eq 0){throw 'Blocked repair unexpectedly succeeded'}
 } finally {$lease.Dispose()}
 if((Get-FileHash -LiteralPath $statePath).Hash -ne $oldState -or (Get-FileHash -LiteralPath $uninstaller).Hash -ne $oldUninstaller){throw 'Interrupted repair changed the current version or retry entry'}
 if((Get-Content -LiteralPath "$data/preserved.txt" -Raw) -ne 'preserved'){throw 'Interrupted repair changed isolated data'}
 if((RunExe "$install/Banapig.exe" @('--version')) -ne 0){throw 'Interrupted repair left the launcher unusable'}
}
if((RunExe $setup @('/S',('/D='+$install))) -ne 0){throw 'Same-version installer repair failed'}
# Explicit choices are persisted; a later repair without flags keeps them.
if((RunExe $setup @('/S','/DESKTOP=0','/STARTMENU=1',('/D='+$install))) -ne 0){throw 'Shortcut option install failed'}
if((Test-Path "$shortcutRoot/Desktop/Banapig.lnk") -or !(Test-Path "$shortcutRoot/Programs/Banapig.lnk")){throw 'Shortcut choices were ignored'}
if((RunExe $setup @('/S',('/D='+$install))) -ne 0){throw 'Shortcut preference repair failed'}
if(Test-Path "$shortcutRoot/Desktop/Banapig.lnk"){throw 'Repair reset the saved desktop preference'}
if((RunExe $setup @('/S','/DESKTOP=1','/STARTMENU=0',('/D='+$install))) -ne 0){throw 'Inverse shortcut choices failed'}
if(!(Test-Path "$shortcutRoot/Desktop/Banapig.lnk") -or (Test-Path "$shortcutRoot/Programs/Banapig.lnk")){throw 'Inverse shortcut choices were ignored'}
if((RunExe $setup @('/S','/DESKTOP=invalid',('/D='+$install))) -eq 0){throw 'Invalid option was accepted'}
if(!(Test-Path "$shortcutRoot/Desktop/Banapig.lnk") -or (Test-Path "$shortcutRoot/Programs/Banapig.lnk")){throw 'Rejected option changed existing shortcuts'}
# Integration options use only the isolated namespace and the headless application contract.
if((RunExe $setup @('/S','/AUTOSTART=1','/PROTOCOL=1',('/D='+$install))) -ne 0){throw 'Integration choices failed'}
$runKey=$integrationReg+'\Run';$protocolKey=$integrationReg+'\Protocol'
$entry=$install+'\Banapig.exe'
if((Get-ItemProperty -LiteralPath $runKey).Banapig -ne ('"'+$entry+'" --silent')){throw 'Autostart target mismatch'}
$protocolCommand=(Get-Item -LiteralPath ($protocolKey+'\shell\open\command')).GetValue('')
if($protocolCommand -ne ('"'+$entry+'" --import-url "%1"')){throw 'Protocol target mismatch'}
if((RunExe "$install/Banapig.exe" @('--installer-options','0','0')) -ne 0){throw 'Headless integration removal failed'}
if((RunExe $setup @('/S',('/D='+$install))) -ne 0){throw 'Repair preserving observed integration failed'}
if((Get-ItemProperty -LiteralPath $runKey -ErrorAction SilentlyContinue).Banapig -or (Test-Path -LiteralPath $protocolKey)){throw 'Repair re-enabled integration changed by the user'}
New-Item -Path $protocolKey -Force | Out-Null
Set-Item -LiteralPath $protocolKey -Value 'Banapig installer foreign-owner fixture'
if((RunExe $setup @('/S','/AUTOSTART=1','/PROTOCOL=1',('/D='+$install))) -eq 0){throw 'Foreign protocol was overwritten'}
if((Get-Item -LiteralPath $protocolKey).GetValue('') -ne 'Banapig installer foreign-owner fixture'){throw 'Foreign protocol changed on rejection'}
if((RunExe $setup @('/S','/AUTOSTART=1','/PROTOCOL=0',('/D='+$install))) -ne 0){throw 'Foreign protocol could not be left unchanged'}
# An unrelated directory is never adopted or cleared.
$foreign=Join-Path $testRoot 'foreign';New-Item -ItemType Directory $foreign | Out-Null
[IO.File]::WriteAllText("$foreign/keep.txt",'keep')
if((RunExe $setup @('/S',('/D='+$foreign))) -eq 0 -or (Get-Content "$foreign/keep.txt" -Raw) -ne 'keep'){throw 'Unowned directory was not rejected'}
# Retain a diagnostic GUI briefly: install and uninstall must reject a running payload.
$running=Start-Process -FilePath "$install/versions/$version/Banapig.exe" -ArgumentList @('--qualification-seconds','15','--data-dir',('"'+$testRoot+'/running-data"'),'--qualification-report',('"'+$testRoot+'/running.json"')) -WindowStyle Hidden -PassThru
try {
 $started=$false
 for($i=0;$i -lt 50;$i++){if(Test-Path "$testRoot/running-data/instance.lock"){$started=$true;break};Start-Sleep -Milliseconds 100}
 if(!$started){throw 'Running GUI did not initialize'}
 if(!$native){
  $gate=[Threading.Mutex]::new($false,$gateName)
  $held=$false
  try {
   $held=$gate.WaitOne(0)
   if(!$held -or (RunExe $launcher @('--version') 5000) -ne 125){throw 'Launcher forwarded into a running GUI during maintenance'}
  } finally {
   if($held){$gate.ReleaseMutex()}
   $gate.Dispose()
  }
 }
 if((RunExe $setup @('/S',('/D='+$install))) -eq 0){throw 'Installer modified a running payload'}
 if((RunExe $uninstaller @('/S',('_?='+$install))) -eq 0){throw 'Uninstaller accepted a running GUI'}
 if(!(Test-Path $uninstaller) -or !(Test-Path "$install/config/install-proof.ini")){throw 'Rejected uninstall removed its retry path'}
 if(!$running.WaitForExit(30000)){throw 'Qualification process did not finish'}
} finally {
 if(!$running.HasExited -and (Get-Process -Id $running.Id -ErrorAction SilentlyContinue).Path -eq "$install/versions/$version/Banapig.exe"){Stop-Process -Id $running.Id}
}
# A complete online payload is staged independently of the wizard's file ownership.
$source="$testRoot/online-source";New-Item -ItemType Directory -Force $source | Out-Null
Get-ChildItem -LiteralPath "$install/versions/$version" | Copy-Item -Destination $source -Recurse
$text=[IO.File]::ReadAllText("$source/payload.manifest").Replace("version`t$version`n","version`t99.0.0`n")
[IO.File]::WriteAllText("$source/payload.manifest",$text,[Text.UTF8Encoding]::new($false))
$hash=(Get-FileHash "$source/payload.manifest").Hash.ToLowerInvariant()
if((RunExe "$install/BanapigUpdater.exe" @('--stage',('"'+$source+'"'),'99.0.0',$hash)) -ne 0){throw 'Online payload installation failed'}
[IO.File]::WriteAllText("$install/personal.txt",'owned-by-user')
# Default uninstall preserves application state; opt-in deletion is tested on a second isolated install.
$privateData=Join-Path $testRoot 'installer-data';New-Item -ItemType Directory -Force $privateData | Out-Null
[IO.File]::WriteAllText("$privateData/state.dat",'private-data-fixture')
# An occupied verified payload must preserve the uninstaller, proof and stable entry for retry.
if($native){
 $held=[IO.File]::Open("$install/versions/$version/Qt6Core.dll",[IO.FileMode]::Open,[IO.FileAccess]::Read,[IO.FileShare]::Read)
 try{
  if((RunExe $uninstaller @('/S')) -eq 0){throw 'Occupied payload uninstall reported success'}
  if(!(Test-Path $uninstaller) -or !(Test-Path "$install/Banapig.exe") -or !(Test-Path "$install/config/install-proof.ini")){throw 'Occupied uninstall lost its retry path'}
 }finally{$held.Dispose()}
}
# Copy uninstaller outside the root and set _?= to wait for the actual uninstaller process.
if(!$native){Copy-Item $uninstaller "$testRoot/remove.exe";$uninstaller="$testRoot/remove.exe"}
if((RunExe $uninstaller @('/S',('_?='+$install))) -ne 0){throw 'Isolated uninstall failed'}
if((Test-Path "$install/Banapig.exe") -or (Test-Path "$install/versions") -or (Test-Path $reg)){throw 'Owned files or registration remain after uninstall'}
if((Get-ItemProperty -LiteralPath $runKey -ErrorAction SilentlyContinue).Banapig){throw 'Owned autostart survived uninstall'}
if((Get-Item -LiteralPath $protocolKey).GetValue('') -ne 'Banapig installer foreign-owner fixture'){throw 'Uninstall removed foreign protocol'}
# Remove only the exact marker tree created above; the test namespace was absent at entry.
Remove-Item -LiteralPath $protocolKey -Recurse
Remove-Item -LiteralPath $runKey
Remove-Item -LiteralPath $integrationReg
if((Get-Content "$install/personal.txt" -Raw) -ne 'owned-by-user' -or (Get-Content "$data/preserved.txt" -Raw) -ne 'preserved'){throw 'Uninstall changed user data'}
foreach($folder in @('Desktop','Programs')){
 if(Test-Path (Join-Path $shortcutRoot "$folder/Banapig.lnk")){throw 'Owned shortcut remains after uninstall'}
 if((Get-Content (Join-Path $shortcutRoot "$folder/keep.txt") -Raw) -ne 'unrelated shortcut file'){throw 'Uninstall changed unrelated shortcut files'}
}
if((Get-Content "$privateData/state.dat" -Raw) -ne 'private-data-fixture'){throw 'Default uninstall removed application state'}
# Use a fresh root: the previous uninstall intentionally retained an unknown user file.
$install=Join-Path $testRoot '数据清理 安装目录'
# Verify that pending recovery blocks all data removal before explicit retry.
if((RunExe $setup @('/S',('/D='+$install))) -ne 0){throw 'Data cleanup fixture reinstall failed'}
New-Item -ItemType Directory -Force "$privateData/recovery","$privateData/backups" | Out-Null
[IO.File]::WriteAllText("$privateData/recovery/proxy-journal.dat",'pending-recovery-fixture')
[IO.File]::WriteAllText("$privateData/personal.txt",'unknown-data')
[IO.File]::WriteAllText("$privateData/backups/keep.banapigbackup",'backup-fixture')
$uninstaller=if($native){Join-Path $install $metadata.uninstall_relative}else{"$testRoot/remove-data.exe"}
if(!$native){Copy-Item -LiteralPath "$install/Uninstall.exe" -Destination $uninstaller}
if((RunExe $uninstaller @('/S','/DELETE_DATA=1',('_?='+$install))) -eq 0){throw 'Pending recovery allowed data deletion'}
if(!(Test-Path "$privateData/state.dat") -or !(Test-Path "$install/Banapig.exe")){throw 'Rejected cleanup changed state or installation'}
Remove-Item -LiteralPath "$privateData/recovery/proxy-journal.dat"
if((RunExe $uninstaller @('/S','/DELETE_DATA=1',('_?='+$install))) -ne 0){throw 'Explicit application data cleanup failed'}
if((Test-Path "$privateData/state.dat") -or (Test-Path "$install/Banapig.exe")){throw 'Explicit cleanup retained known state or launcher'}
if((Get-Content "$privateData/personal.txt" -Raw) -ne 'unknown-data' -or (Get-Content "$privateData/backups/keep.banapigbackup" -Raw) -ne 'backup-fixture'){throw 'Explicit cleanup changed unknown data or backups'}
if((Test-Path "$install/config/data-removal.dat") -or (Test-Path "$install/config/data-removal.json")){throw 'Completed data cleanup retained intent'}
[ordered]@{opt_in_data_cleanup_verified=$true;recovery_blocks_data_cleanup=$true;default_data_preservation_verified=$true;integration_choices_verified=$true;integration_foreign_owner_preserved=$true;desktop_shortcut=$true;start_menu_shortcut=$true;shortcut_targets_verified=$true;shortcut_cleanup=$true;no_console_version_probe=$true;kind=$metadata.kind;installed=$true;stable_launcher=$true;isolated_gui=$true;repair=$true;unknown_directory_rejected=$true;running_install_rejected=$true;running_uninstall_rejected=$true;maintenance_gate_verified=(!$native);online_version_installed=$true;uninstalled=$true;unknown_file_preserved=$true;data_preserved=$true;test_root=$testRoot;system_proxy_writes=$false} | ConvertTo-Json | Set-Content "$testRoot/result.json"
Get-Content "$testRoot/result.json"
