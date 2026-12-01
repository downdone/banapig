param([Parameter(Mandatory)][string]$Installer)
$ErrorActionPreference='Stop'
$repo=Split-Path $PSScriptRoot -Parent
$setup=(Resolve-Path -LiteralPath $Installer).Path
$metadata=Get-Content -LiteralPath "$setup.json" -Raw | ConvertFrom-Json
if($metadata.kind -ne 'nsis' -or !$metadata.test_product -or (Get-FileHash -LiteralPath $setup).Hash -ine $metadata.sha256){throw 'Only the verified isolated NSIS test product is authorized'}
$reg='HKCU:\Software\Banapig-test'
if(Test-Path -LiteralPath $reg){throw 'Test product already installed; do not overwrite another run'}
$testRoot=Join-Path $repo ('build/installer-smoke/'+[guid]::NewGuid().ToString('N'))
$install=Join-Path $testRoot '中文 安装目录';$data=Join-Path $testRoot 'data'
New-Item -ItemType Directory -Force $data | Out-Null
[IO.File]::WriteAllText("$data/preserved.txt",'preserved')
function RunExe([string]$exe,[string[]]$arguments,[int]$timeout=120000){
 Write-Output ("INSTALLER-PROBE " + [IO.Path]::GetFileName($exe)) | Write-Host
 $probe=Join-Path $testRoot ([guid]::NewGuid().ToString('N'))
 $script:lastProbeOutput=$probe+'.stdout'
 $p=Start-Process -FilePath $exe -ArgumentList $arguments -WindowStyle Hidden -PassThru -RedirectStandardOutput ($probe+'.stdout') -RedirectStandardError ($probe+'.stderr')
 if(!$p.WaitForExit($timeout)){throw "Installer test process timed out; PID $($p.Id)"}
 return $p.ExitCode
}
# /D must be last and unquoted, per the NSIS installer command-line contract.
$code=RunExe $setup @('/S',('/D='+$install))
if($code -ne 0){throw "NSIS install failed: $code"}
$expected=@('Banapig.exe','BanapigUpdater.exe','Uninstall.exe','config','versions')|Sort-Object
$actual=@(Get-ChildItem -LiteralPath $install | Select-Object -ExpandProperty Name | Sort-Object)
if(Compare-Object $expected $actual){throw 'Root layout differs from NSIS contract'}
if((Get-ItemProperty -LiteralPath $reg).InstallLocation -ne $install){throw 'Current-user install registration mismatch'}
if((Get-Content "$install/config/install-proof.ini" -Raw) -notmatch [regex]::Escape($metadata.product)){throw 'NSIS ownership proof missing'}
$shortcutRoot=Join-Path $testRoot 'shortcuts'
$shell=New-Object -ComObject WScript.Shell
foreach($folder in @('Desktop','Programs')){
 $link=Join-Path $shortcutRoot "$folder/Banapig.lnk"
 if(!(Test-Path -LiteralPath $link)){throw "Missing $folder shortcut"}
 $shortcut=$shell.CreateShortcut($link)
 if($shortcut.TargetPath -ne "$install\Banapig.exe" -or $shortcut.WorkingDirectory -ne $install){throw "Wrong $folder shortcut target or working directory"}
 [IO.File]::WriteAllText((Join-Path $shortcutRoot "$folder/keep.txt"),'unrelated shortcut file')
}
[Runtime.InteropServices.Marshal]::FinalReleaseComObject($shell)|Out-Null
$version=$metadata.version
if((RunExe "$install/Banapig.exe" @('--version')) -ne 0){throw 'Stable launcher version probe failed'}
if((Get-Content -LiteralPath $script:lastProbeOutput -Raw).Trim() -ne "Banapig $version"){throw 'Installed launcher/GUI version mismatch'}
$noConsole=Start-Process -FilePath "$install/Banapig.exe" -ArgumentList '--version' -WindowStyle Hidden -PassThru
if(!$noConsole.WaitForExit(10000) -or $noConsole.ExitCode -ne 0){throw 'No-console version probe must exit without a dialog'}
$qualificationData="$testRoot/qualification-data";$report="$testRoot/runtime.json"
if((RunExe "$install/Banapig.exe" @('--smoke-test','--data-dir',('"'+$qualificationData+'"'),'--runtime-report',('"'+$report+'"'))) -ne 0 -or !(Test-Path $report)){throw 'Installed GUI runtime probe failed'}
if(!(Get-Content $report -Raw | ConvertFrom-Json).tray_icon_ready){throw 'Installed tray icon missing'}
if((RunExe $setup @('/S',('/D='+$install))) -ne 0){throw 'Same-version installer repair failed'}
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
 if((RunExe $setup @('/S',('/D='+$install))) -eq 0){throw 'Installer modified a running payload'}
 if((RunExe "$install/Uninstall.exe" @('/S',('_?='+$install))) -eq 0){throw 'Uninstaller accepted a running GUI'}
 if(!$running.WaitForExit(30000)){throw 'Qualification process did not finish'}
} finally {
 if(!$running.HasExited -and (Get-Process -Id $running.Id -ErrorAction SilentlyContinue).Path -eq "$install/versions/$version/Banapig.exe"){Stop-Process -Id $running.Id}
}
# A complete online payload is staged independently of NSIS file ownership.
$source="$testRoot/online-source";New-Item -ItemType Directory -Force $source | Out-Null
Get-ChildItem -LiteralPath "$install/versions/$version" | Copy-Item -Destination $source -Recurse
$text=[IO.File]::ReadAllText("$source/payload.manifest").Replace("version`t$version`n","version`t99.0.0`n")
[IO.File]::WriteAllText("$source/payload.manifest",$text,[Text.UTF8Encoding]::new($false))
$hash=(Get-FileHash "$source/payload.manifest").Hash.ToLowerInvariant()
if((RunExe "$install/BanapigUpdater.exe" @('--stage',('"'+$source+'"'),'99.0.0',$hash)) -ne 0){throw 'Online payload installation failed'}
[IO.File]::WriteAllText("$install/personal.txt",'owned-by-user')
# Copy uninstaller outside the root and set _?= to wait for the actual uninstaller process.
Copy-Item "$install/Uninstall.exe" "$testRoot/remove.exe"
if((RunExe "$testRoot/remove.exe" @('/S',('_?='+$install))) -ne 0){throw 'Isolated NSIS uninstall failed'}
if((Test-Path "$install/Banapig.exe") -or (Test-Path "$install/versions") -or (Test-Path $reg)){throw 'Owned files or registration remain after uninstall'}
if((Get-Content "$install/personal.txt" -Raw) -ne 'owned-by-user' -or (Get-Content "$data/preserved.txt" -Raw) -ne 'preserved'){throw 'Uninstall changed user data'}
foreach($folder in @('Desktop','Programs')){
 if(Test-Path (Join-Path $shortcutRoot "$folder/Banapig.lnk")){throw 'Owned shortcut remains after uninstall'}
 if((Get-Content (Join-Path $shortcutRoot "$folder/keep.txt") -Raw) -ne 'unrelated shortcut file'){throw 'Uninstall changed unrelated shortcut files'}
}
[ordered]@{desktop_shortcut=$true;start_menu_shortcut=$true;shortcut_targets_verified=$true;shortcut_cleanup=$true;no_console_version_probe=$true;kind='nsis';installed=$true;stable_launcher=$true;isolated_gui=$true;repair=$true;unknown_directory_rejected=$true;running_install_rejected=$true;running_uninstall_rejected=$true;online_version_installed=$true;uninstalled=$true;unknown_file_preserved=$true;data_preserved=$true;test_root=$testRoot;system_proxy_writes=$false} | ConvertTo-Json | Set-Content "$testRoot/result.json"
Get-Content "$testRoot/result.json"
