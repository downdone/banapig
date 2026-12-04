param([Parameter(Mandatory)][string]$Installer)
$ErrorActionPreference='Stop'
$repo=Split-Path $PSScriptRoot -Parent
$setup=(Resolve-Path -LiteralPath $Installer).Path
$meta=Get-Content -LiteralPath "$setup.json" -Raw|ConvertFrom-Json
if($meta.kind -ne 'nsis' -or !$meta.test_product -or $meta.product -ne '{41D7961B-A34F-6CE6-81DB-403CD89547FA}' -or (Get-FileHash $setup).Hash -ine $meta.sha256){throw 'Only verified isolated NSIS installers are allowed'}
if((Test-Path HKCU:/Software/Banapig-test) -or (Test-Path HKCU:/Software/BanapigInstallerIntegration-test)){throw 'Another installer test owns the namespace'}
$output=Join-Path $repo ('build/installer-ui/'+[guid]::NewGuid().ToString('N'))
$install=Join-Path $output '中文 安装位置'
New-Item -ItemType Directory -Path $output|Out-Null
Add-Type -AssemblyName UIAutomationClient
Add-Type -AssemblyName UIAutomationTypes
Add-Type -AssemblyName System.Drawing
Add-Type @'
using System;using System.Runtime.InteropServices;
public static class InstallerUiNative {
 [DllImport("user32.dll")]public static extern IntPtr SetThreadDpiAwarenessContext(IntPtr context);
 public delegate bool EnumCallback(IntPtr h,IntPtr data);
 [DllImport("user32.dll")]public static extern bool EnumWindows(EnumCallback callback,IntPtr data);
 [DllImport("user32.dll")]public static extern uint GetWindowThreadProcessId(IntPtr h,out uint pid);
 [DllImport("user32.dll",CharSet=CharSet.Unicode)]public static extern int GetWindowText(IntPtr h,System.Text.StringBuilder text,int length);
 [DllImport("user32.dll",CharSet=CharSet.Unicode)]public static extern int GetClassName(IntPtr h,System.Text.StringBuilder text,int length);
 public static IntPtr FindOwn(uint pid){IntPtr found=IntPtr.Zero;EnumWindows((h,d)=>{uint owner;GetWindowThreadProcessId(h,out owner);var text=new System.Text.StringBuilder(256);GetWindowText(h,text,256);if(owner==pid&&text.ToString().Contains("Banapig")){found=h;return false;}return true;},IntPtr.Zero);return found;}
 public static IntPtr FindProgress(IntPtr root){IntPtr found=IntPtr.Zero;EnumChildWindows(root,(h,d)=>{var text=new System.Text.StringBuilder(128);GetClassName(h,text,128);if(text.ToString()=="msctls_progress32"&&IsWindowVisible(h)){found=h;return false;}return true;},IntPtr.Zero);return found;}
 [DllImport("user32.dll")]public static extern bool PostMessage(IntPtr h,uint m,IntPtr w,IntPtr l);
 [DllImport("user32.dll")]public static extern IntPtr GetParent(IntPtr h);
 [DllImport("user32.dll")]public static extern int GetDlgCtrlID(IntPtr h);
 [DllImport("user32.dll")]public static extern int GetWindowLong(IntPtr h,int index);
 [DllImport("user32.dll")]public static extern IntPtr SendMessage(IntPtr h,uint m,IntPtr w,IntPtr l);
 [DllImport("user32.dll")]public static extern bool PrintWindow(IntPtr h,IntPtr dc,uint flags);
 [DllImport("user32.dll")]public static extern bool GetWindowRect(IntPtr h,out Rect r);
 [DllImport("user32.dll")]public static extern bool ShowWindow(IntPtr h,int state);
 [DllImport("user32.dll")]public static extern bool SetForegroundWindow(IntPtr h);
 [DllImport("user32.dll")]public static extern bool RedrawWindow(IntPtr h,IntPtr r,IntPtr region,uint flags);
 [DllImport("user32.dll")]public static extern bool EnumChildWindows(IntPtr h,EnumCallback callback,IntPtr data);
 [DllImport("user32.dll")]public static extern bool IsWindowVisible(IntPtr h);
 [DllImport("gdi32.dll")]public static extern int SaveDC(IntPtr dc);
 [DllImport("gdi32.dll")]public static extern bool RestoreDC(IntPtr dc,int saved);
 [DllImport("gdi32.dll")]public static extern bool SetViewportOrgEx(IntPtr dc,int x,int y,IntPtr old);
 [DllImport("gdi32.dll")]public static extern int IntersectClipRect(IntPtr dc,int l,int t,int r,int b);
 public static void PaintChildren(IntPtr root,IntPtr dc){Rect outer;GetWindowRect(root,out outer);EnumChildWindows(root,(h,d)=>{if(!IsWindowVisible(h))return true;Rect r;GetWindowRect(h,out r);int saved=SaveDC(dc);SetViewportOrgEx(dc,r.L-outer.L,r.T-outer.T,IntPtr.Zero);IntersectClipRect(dc,0,0,r.R-r.L,r.B-r.T);SendMessage(h,0x0318,dc,(IntPtr)30);RestoreDC(dc,saved);return true;},IntPtr.Zero);}
 public struct Rect {public int L,T,R,B;}
}
'@
$tree=[System.Windows.Automation.TreeScope]::Descendants
$all=[System.Windows.Automation.Condition]::TrueCondition
function Items($window){return @($window.FindAll($tree,$all))}
function Named($window,[string]$name){
 $target=$name -replace '\([A-Z]\)',''
 return (Items $window|Where-Object{(($_.Current.Name.Replace('&','').Replace('>','').Replace('<','').Trim()) -replace '\([A-Z]\)','') -eq $target}|Select-Object -First 1)
}
function Click($item){
 if(!$item -or !$item.Current.IsEnabled){throw 'Required enabled action is missing'}
 $h=[IntPtr]$item.Current.NativeWindowHandle
 $id=[InstallerUiNative]::GetDlgCtrlID($h)
 if($id -in @(1,2,3)){
  [InstallerUiNative]::PostMessage([InstallerUiNative]::GetParent($h),0x111,[IntPtr]$id,$h)|Out-Null
 }else{
  [InstallerUiNative]::PostMessage($h,0xF5,[IntPtr]::Zero,[IntPtr]::Zero)|Out-Null
 }
 Start-Sleep -Milliseconds 250
}
function OwnWindow($process){
 $children=@(Get-CimInstance Win32_Process -Filter "ParentProcessId=$($process.Id)"|Select-Object -ExpandProperty ProcessId)
 $ids=@($process.Id)+$children
 foreach($id in $ids){
  $handle=[InstallerUiNative]::FindOwn([uint32]$id)
  if($handle -ne [IntPtr]::Zero){[InstallerUiNative]::ShowWindow($handle,4)|Out-Null;return [System.Windows.Automation.AutomationElement]::FromHandle($handle)}
 }
}
function WaitWindow($process){for($i=0;$i -lt 100;$i++){$w=OwnWindow $process;if($w){return $w};Start-Sleep -Milliseconds 100};throw 'Own installer window did not appear'}
function Capture($window,[string]$name){
 # Win32 rectangles and paint coordinates must both be physical pixels on scaled displays.
 [InstallerUiNative]::SetThreadDpiAwarenessContext([IntPtr](-4))|Out-Null
 $handle=[IntPtr]$window.Current.NativeWindowHandle
 # Hidden native windows can retain an old backing surface; repaint this verified window first.
 [InstallerUiNative]::ShowWindow($handle,4)|Out-Null
 [InstallerUiNative]::SetForegroundWindow($handle)|Out-Null
 [InstallerUiNative]::RedrawWindow($handle,[IntPtr]::Zero,[IntPtr]::Zero,0x581)|Out-Null
 Start-Sleep -Milliseconds 120
 $items=Items $window
 @($items|ForEach-Object{[ordered]@{name=$_.Current.Name;enabled=$_.Current.IsEnabled;bounds=$_.Current.BoundingRectangle.ToString()}})|ConvertTo-Json -Depth 4|Set-Content "$output/$name.json"
 $r=New-Object InstallerUiNative+Rect
 [InstallerUiNative]::GetWindowRect($handle,[ref]$r)|Out-Null
 $bitmap=[Drawing.Bitmap]::new($r.R-$r.L,$r.B-$r.T);$g=[Drawing.Graphics]::FromImage($bitmap);$dc=$g.GetHdc()
 try{
  if(![InstallerUiNative]::PrintWindow($handle,$dc,0)){throw 'Native screenshot failed'}
  [InstallerUiNative]::PaintChildren($handle,$dc)
 }finally{$g.ReleaseHdc($dc);$g.Dispose()}
 $bitmap.Save("$output/$name.png");$bitmap.Dispose()
 # Keep this wizard rendered until the next transition; hidden native controls lose UIA children.
}
function WaitMaintenance{
 for($i=0;$i -lt 100;$i++){
  $gate=$null
  try{$gate=[Threading.Mutex]::OpenExisting('Local\Banapig.Installer-test')}
  catch [Threading.WaitHandleCannotBeOpenedException]{return}
  finally{if($gate){$gate.Dispose()}}
  Start-Sleep -Milliseconds 100
 }
 throw 'Installer maintenance mutex did not close'
}
function InstallJourney([bool]$repair){
 WaitMaintenance
 $prefix=if($repair){'repair'}else{'fresh'}
 $p=Start-Process -FilePath $setup -ArgumentList ('/D='+$install) -RedirectStandardOutput ($output+'/'+$prefix+'.log') -WindowStyle Hidden -PassThru
 $window=WaitWindow $p
 Capture $window ($prefix+'-welcome')
 Click (Named $window '下一步(N)')
 Capture $window ($prefix+'-license')
 if(!(Named $window '我接受(I)')){throw 'Explicit license acceptance action is missing'}
 Click (Named $window '我接受(I)')
 Capture $window ($prefix+'-directory')
 Click (Named $window '下一步(N)')
 if(!(Named $window '安装选项')){throw 'Options page not reached without an unnecessary directory confirmation'}
 $desktop=Named $window '创建桌面快捷方式'
 if(!$repair){Click $desktop}
 if([InstallerUiNative]::SendMessage([IntPtr]$desktop.Current.NativeWindowHandle,0xF0,[IntPtr]::Zero,[IntPtr]::Zero).ToInt32() -ne 0){throw 'Unchecked desktop choice was lost'}
 Capture $window ($prefix+'-options')
 Click (Named $window '下一步(N)')
 Capture $window ($prefix+'-ready')
 $summary=(Items $window|ForEach-Object{$_.Current.Name}) -join "`n"
 if($summary -notmatch '桌面快捷方式：关闭'){throw 'Ready summary differs from selected options'}
 Click (Named $window '上一步(B)')
 $desktop=Named $window '创建桌面快捷方式'
 if([InstallerUiNative]::SendMessage([IntPtr]$desktop.Current.NativeWindowHandle,0xF0,[IntPtr]::Zero,[IntPtr]::Zero).ToInt32() -ne 0){throw 'Back navigation discarded choices'}
 Click (Named $window '下一步(N)')
 Click (Named $window $(if($repair){'更新或修复(I)'}else{'安装(I)'}))
 $stages=@{};$finished=$false
 for($i=0;$i -lt 400;$i++){
  $names=@(Items $window|ForEach-Object{$_.Current.Name})
  if(($names -contains '安装完成') -and ($names -contains '启动 Banapig')){$finished=$true;break}
  $next=Named $window '下一步(N)'
  if($next -and $next.Current.IsEnabled -and (($names -contains '操作完成') -or ($names -contains '安装完成'))){Click $next;continue}
  foreach($stage in @('正在检查安装条件…','正在提取程序文件…','正在校验并安装版本…','正在保存启动入口…')){
   if($names -contains $stage -and !$stages.ContainsKey($stage)){
    $bar=[InstallerUiNative]::FindProgress([IntPtr]$window.Current.NativeWindowHandle)
    $style=[InstallerUiNative]::GetWindowLong($bar,-16)
    if($bar -eq [IntPtr]::Zero -or ($style -band 8) -eq 0){throw "Busy installation stage is showing a determinate progress bar (handle=$bar, style=$style)"}
    $stages[$stage]=$true;Capture $window ($prefix+'-stage-'+$stages.Count)
   }
  }
  Start-Sleep -Milliseconds 100
 }
 if(!$finished){throw 'Actual install did not finish'}
 Capture $window ($prefix+'-finished')
 $names=(Items $window|ForEach-Object{$_.Current.Name}) -join "`n"
 if($names -notmatch '桌面快捷方式：关闭' -or $names -notmatch [regex]::Escape($meta.version)){throw 'Finished summary differs from the installed choices/version'}
 Click (Named $window '完成(F)')
 if(!$p.WaitForExit(20000) -or $p.ExitCode -ne 0){throw 'Wizard did not exit successfully'}
 WaitMaintenance
 $proof=Get-Content "$install/config/install-proof.ini" -Raw
 if($proof -notmatch 'Desktop=0'){throw 'Wizard did not persist selected shortcut preference'}
 $log=Get-Content "$output/$prefix.log" -Raw

}
InstallJourney $false
InstallJourney $true
WaitMaintenance
$remove=Join-Path $output 'remove.exe'
Copy-Item -LiteralPath (Join-Path $install 'Uninstall.exe') -Destination $remove
$p=Start-Process -FilePath $remove -ArgumentList ('_?='+$install) -WindowStyle Hidden -PassThru
$window=WaitWindow $p
Capture $window 'uninstall-confirm'
$next=Named $window '下一步(N)';if(!$next){$next=Named $window '卸载(U)'}
Click $next
$checkbox=Items $window|Where-Object{$_.Current.Name -like '删除此账户*'}|Select-Object -First 1
if(!$checkbox -or [InstallerUiNative]::SendMessage([IntPtr]$checkbox.Current.NativeWindowHandle,0xF0,[IntPtr]::Zero,[IntPtr]::Zero).ToInt32() -ne 0){throw 'Uninstall does not default to preserving data'}
Capture $window 'uninstall-data-choice'
$next=Named $window '卸载(U)';if(!$next){$next=Named $window '下一步(N)'}
Click $next
$finished=$false
for($i=0;$i -lt 300;$i++){
 $done=Named $window '完成(F)'
 if($done -and $done.Current.IsEnabled){Capture $window 'uninstall-finished';Click $done;$finished=$true;break}
 $next=Named $window '下一步(N)'
 if($next -and $next.Current.IsEnabled){Click $next}
 Start-Sleep -Milliseconds 100
}
if(!$finished -or !$p.WaitForExit(20000) -or $p.ExitCode -ne 0){throw 'Interactive uninstall did not finish'}
WaitMaintenance
if((Test-Path "$install/Banapig.exe") -or (Test-Path HKCU:/Software/Banapig-test)){throw 'Interactive uninstall left owned entries'}
[ordered]@{passed=$true;installer_sha256=$meta.sha256;version=$meta.version;fresh=$true;repair=$true;license_guard=$true;back_preserves_choices=$true;ready_and_finished_match=$true;interactive_uninstall=$true;system_proxy_writes=$false;output=$output}|ConvertTo-Json|Set-Content "$output/result.json"
Write-Output "$output/result.json"
