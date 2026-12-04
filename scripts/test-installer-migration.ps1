param([Parameter(Mandatory)][string]$LegacyInstaller,[Parameter(Mandatory)][string]$Installer)
$ErrorActionPreference='Stop'
$repo=Split-Path $PSScriptRoot -Parent
$old=(Resolve-Path -LiteralPath $LegacyInstaller).Path
$native=(Resolve-Path -LiteralPath $Installer).Path
$oldMeta=Get-Content -LiteralPath "$old.json" -Raw | ConvertFrom-Json
$newMeta=Get-Content -LiteralPath "$native.json" -Raw | ConvertFrom-Json
if($oldMeta.kind -ne 'nsis' -or !$oldMeta.test_product -or $oldMeta.product -ne '{41D7961B-A34F-6CE6-81DB-403CD89547FA}' -or (Get-FileHash $old).Hash -ine $oldMeta.sha256){throw 'Invalid isolated legacy fixture'}
if($newMeta.kind -ne 'inno-setup' -or !$newMeta.test_product -or $newMeta.product -ne '{003E2BAE-68E9-63B6-6C00-4FED75228C96}' -or (Get-FileHash $native).Hash -ine $newMeta.sha256){throw 'Invalid isolated native fixture'}
$reg='HKCU:/Software/Banapig-test'
$integration='HKCU:/Software/BanapigInstallerIntegration-test'
if((Test-Path $reg) -or (Test-Path $integration)){throw 'Another isolated installer test owns the namespace'}
# Inno's cloned uninstaller can outlive its waiting launcher briefly while removing its image.
for($attempt=0;$attempt -lt 100;$attempt++){
 $gate=$null
 try{$gate=[Threading.Mutex]::OpenExisting('Local\Banapig.Installer-test')}
 catch [Threading.WaitHandleCannotBeOpenedException]{break}
 finally{if($gate){$gate.Dispose()}}
 if($attempt -eq 99){throw 'Previous maintenance process has not released its mutex'}
 Start-Sleep -Milliseconds 100
}
$probeRoot=Join-Path $repo ('build/installer-migration/'+[guid]::NewGuid().ToString('N'))
$installRoot=Join-Path $probeRoot '迁移 安装目录'
New-Item -ItemType Directory -Force $probeRoot | Out-Null
function RunProbe([string]$exe,[string[]]$arguments){
 $log=Join-Path $probeRoot ([guid]::NewGuid().ToString('N'))
 $process=Start-Process -FilePath $exe -ArgumentList $arguments -WindowStyle Hidden -PassThru -RedirectStandardOutput "$log.stdout" -RedirectStandardError "$log.stderr"
 if(!$process.WaitForExit(120000)){throw "Migration probe timed out: $($process.Id)"}
 Write-Host ("MIGRATION-PROBE "+[IO.Path]::GetFileName($exe)+" exit="+$process.ExitCode)
 return $process.ExitCode
}
if((RunProbe $old @('/S','/DESKTOP=0','/STARTMENU=1','/AUTOSTART=1',('/D='+$installRoot))) -ne 0){throw 'Legacy fixture installation failed'}
[IO.File]::WriteAllText((Join-Path $installRoot 'personal.txt'),'migration-user-file')
$legacyHash=(Get-FileHash -LiteralPath "$installRoot/Uninstall.exe").Hash
$nativeArgs=@('/VERYSILENT','/SUPPRESSMSGBOXES','/NORESTART',('"/DIR='+$installRoot+'"'),('"/LOG='+$probeRoot+'/upgrade.log"'))
if((RunProbe $native $nativeArgs) -ne 0){throw 'Legacy-to-native upgrade failed'}
$proof=Get-Content -LiteralPath "$installRoot/config/install-proof.ini" -Raw
if($proof -notmatch [regex]::Escape($newMeta.product)){throw 'Migration did not rotate ownership proof'}
if((Test-Path "$installRoot/Uninstall.exe") -or (Get-FileHash "$installRoot/config/legacy-nsis/Uninstall.exe").Hash -ne $legacyHash){throw 'Legacy uninstaller was not retained at its inert location'}
if((RunProbe "$installRoot/config/legacy-nsis/Uninstall.exe" @('/S',('_?='+$installRoot))) -eq 0){throw 'Retired uninstaller accepted the new ownership proof'}
if(!(Test-Path "$installRoot/Banapig.exe")){throw 'Retired uninstaller changed the new installation'}
$shortcuts=Join-Path $probeRoot 'shortcuts'
if((Test-Path "$shortcuts/Desktop/Banapig.lnk") -or !(Test-Path "$shortcuts/Programs/Banapig.lnk")){throw 'Migration reset shortcut choices'}
$entry=(Get-ItemProperty -LiteralPath ($integration+'/Run')).Banapig
if($entry -ne ('"'+$installRoot+'\Banapig.exe" --silent')){throw 'Migration reset observed autostart'}
$uninstaller=Join-Path $installRoot 'config/uninstaller/unins000.exe'
$arp=(Get-ItemProperty -LiteralPath 'HKCU:/Software/Microsoft/Windows/CurrentVersion/Uninstall/Banapig-test').UninstallString
if($arp -ne ('"'+$uninstaller+'"')){throw 'Migration left the old uninstall entry'}
if(Test-Path 'HKCU:/Software/Microsoft/Windows/CurrentVersion/Uninstall/{003E2BAE-68E9-63B6-6C00-4FED75228C96}_is1'){throw 'Migration created a duplicate ARP entry'}
$maintenanceGate=[Threading.Mutex]::new($false,'Local\Banapig.Installer-test')
try{
 if((RunProbe $native $nativeArgs) -eq 0){throw 'Concurrent native install accepted the maintenance mutex'}
 if((RunProbe $uninstaller @('/VERYSILENT','/SUPPRESSMSGBOXES','/NORESTART')) -eq 0){throw 'Concurrent native uninstall accepted the maintenance mutex'}
 if(!(Test-Path $uninstaller) -or !(Test-Path "$installRoot/Banapig.exe")){throw 'Rejected concurrent maintenance changed the installation'}
}finally{$maintenanceGate.Dispose()}
if((RunProbe $uninstaller @('/VERYSILENT','/SUPPRESSMSGBOXES','/NORESTART',('"/LOG='+$probeRoot+'/uninstall.log"'))) -ne 0){throw 'Migrated installation uninstall failed'}
if((Test-Path $reg) -or (Test-Path "$installRoot/Banapig.exe") -or (Test-Path "$installRoot/versions")){throw 'Migrated owned installation remains'}
if((Get-Content "$installRoot/personal.txt" -Raw) -ne 'migration-user-file'){throw 'Migration or uninstall removed unknown content'}
if((Get-ItemProperty -LiteralPath ($integration+'/Run') -ErrorAction SilentlyContinue).Banapig){throw 'Migrated uninstall left its autostart'}
if(Test-Path ($integration+'/Run')){Remove-Item -LiteralPath ($integration+'/Run')}
if(Test-Path $integration){Remove-Item -LiteralPath $integration}
[ordered]@{legacy_to_native=$true;proof_rotated=$true;legacy_entry_rejected=$true;single_uninstall_entry=$true;choices_preserved=$true;concurrent_maintenance_rejected=$true;unknown_file_preserved=$true;native_uninstall=$true;test_root=$probeRoot;system_proxy_writes=$false} | ConvertTo-Json | Set-Content "$probeRoot/result.json"
Get-Content "$probeRoot/result.json"
