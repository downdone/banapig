$ErrorActionPreference='Stop'
$repo=Split-Path $PSScriptRoot -Parent
$root=[IO.Path]::GetFullPath((Join-Path $repo ('build/shortcut-unicode/'+[guid]::NewGuid().ToString('N'))))
New-Item -ItemType Directory -Force $root|Out-Null
$compiler=(& python "$PSScriptRoot/prepare_nsis.py"|Select-Object -Last 1)
if($LASTEXITCODE){throw 'Cannot prepare pinned NSIS'}
$nsis=@'
Unicode true
RequestExecutionLevel user
SilentInstall silent
OutFile "probe.exe"
InstallDir "$EXEDIR\中文 安装目录"
Section
 SetOutPath "$INSTDIR"
 FileOpen $0 "$INSTDIR\target.txt" w
 FileWrite $0 "isolated shortcut fixture"
 FileClose $0
 CreateShortCut "$EXEDIR\probe.lnk" "$INSTDIR\target.txt"
SectionEnd
'@
[IO.File]::WriteAllText("$root/probe.nsi",$nsis,[Text.UTF8Encoding]::new($false))
& $compiler /INPUTCHARSET UTF8 /V2 "$root/probe.nsi"
if($LASTEXITCODE){throw 'Shortcut producer failed to compile'}
$p=Start-Process -FilePath "$root/probe.exe" -PassThru -WindowStyle Hidden
if(!$p.WaitForExit(10000) -or $p.ExitCode -ne 0){throw 'Shortcut producer failed'}
if(!('BanapigShortcutReader' -as [type])){Add-Type -Path "$repo/tests/windows/ShortcutReader.cs"}
$observed=[BanapigShortcutReader]::Read("$root/probe.lnk")
$expected=Join-Path $root '中文 安装目录'
$shell=New-Object -ComObject WScript.Shell
$automation=$shell.CreateShortcut("$root/probe.lnk")
$result=[ordered]@{unicode_target=$observed[0];unicode_working_directory=$observed[1];automation_target=$automation.TargetPath;automation_working_directory=$automation.WorkingDirectory;expected_directory=$expected;unicode_target_valid=($observed[0] -eq (Join-Path $expected 'target.txt'));unicode_working_directory_valid=($observed[1] -eq $expected)}
$result|ConvertTo-Json|Set-Content "$root/result.json" -Encoding utf8
[Runtime.InteropServices.Marshal]::FinalReleaseComObject($shell)|Out-Null
if(!$result.unicode_target_valid -or !$result.unicode_working_directory_valid){throw "Unicode shortcut identity failed: $root/result.json"}
Get-Content "$root/result.json"
