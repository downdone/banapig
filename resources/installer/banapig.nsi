Unicode true
ManifestDPIAware true
RequestExecutionLevel user
AutoCloseWindow true
SetCompressor /SOLID lzma
SetCompressorDictSize 32
!include "MUI2.nsh"
!include "LogicLib.nsh"
!include "x64.nsh"
!include "nsDialogs.nsh"
!include "FileFunc.nsh"
!include "build-config.nsh"
!include "ui-tokens.nsh"
SetFont "Microsoft YaHei UI" ${UiBodyPoints}
BrandingText " "
Name "Banapig${PRODUCT_SUFFIX}"
OutFile "${OUTPUT_FILE}"
InstallDir "$LOCALAPPDATA\Programs\Banapig${PRODUCT_SUFFIX}"
InstallDirRegKey HKCU "Software\Banapig${PRODUCT_SUFFIX}" "InstallLocation"
VIProductVersion "${VERSION}.0"
VIAddVersionKey /LANG=2052 "ProductName" "Banapig"
VIAddVersionKey /LANG=2052 "FileDescription" "Banapig 安装程序"
VIAddVersionKey /LANG=2052 "FileVersion" "${VERSION}"
VIAddVersionKey /LANG=2052 "ProductVersion" "${VERSION}"
VIAddVersionKey /LANG=2052 "LegalCopyright" "Banapig Contributors"
!define MUI_ICON "${BRAND_ICON}"
!define MUI_UNICON "${BRAND_ICON}"
!define MUI_ABORTWARNING
!define MUI_CUSTOMFUNCTION_GUIINIT UiInit
!define MUI_CUSTOMFUNCTION_UNGUIINIT un.UiInit
Caption "Banapig 安装"
UninstallCaption "Banapig 卸载"
Page custom WelcomeCreate
!insertmacro MUI_PAGE_LICENSE "${REPO_ROOT}\LICENSE"
!define MUI_PAGE_CUSTOMFUNCTION_LEAVE DirectoryLeave
!insertmacro MUI_PAGE_DIRECTORY
Page custom OptionsCreate OptionsLeave
Page custom ReadyCreate
!insertmacro MUI_PAGE_INSTFILES
Page custom CompleteCreate CompleteLeave
!insertmacro MUI_UNPAGE_CONFIRM
UninstPage custom un.DataOptionsCreate un.DataOptionsLeave
!insertmacro MUI_UNPAGE_INSTFILES
UninstPage custom un.CompleteCreate
!insertmacro MUI_LANGUAGE "SimpChinese"
Var MutexHandle
Var MaintenanceHandle
Var MaintenanceOwned
Var Result
Var Detail
Var ShortcutDesktop
Var ShortcutPrograms
Var OptionDesktop
Var OptionPrograms
Var DesktopCheckbox
Var ProgramsCheckbox
Var ExistingInstall
Var OptionAutoStart
Var OptionProtocol
Var AutoStartChoice
Var ProtocolChoice
Var DeleteData
Var DeleteDataCheckbox
; Silent tests redirect stdout; keep the helper failure reason as well as the interactive detail log.
!macro DefineMaintenanceTrace Prefix
Function ${Prefix}TraceMaintenanceResult
 Push $0
 Push $1
 Push $2
 Push $3
 DetailPrint "维护结果：$Result $Detail"
 System::Call 'kernel32::GetStdHandle(i -11) p.r0'
 StrCpy $1 "maintenance=$Result $Detail$\r$\n"
 StrLen $2 $1
 System::Call 'kernel32::WriteFile(p r0, m r1, i r2, *i .r3, p 0)'
 Pop $3
 Pop $2
 Pop $1
 Pop $0
FunctionEnd
!macroend
!insertmacro DefineMaintenanceTrace ""
!insertmacro DefineMaintenanceTrace "un."
!include "InstallerUi.nsh"
!include "UninstallDataOptions.nsh"
!include "InstallationOptions.nsh"
!macro ShortcutRoots
 !ifdef TEST_PRODUCT
  StrCpy $ShortcutDesktop "$INSTDIR\..\shortcuts\Desktop"
  StrCpy $ShortcutPrograms "$INSTDIR\..\shortcuts\Programs"
 !else
  StrCpy $ShortcutDesktop "$DESKTOP"
  StrCpy $ShortcutPrograms "$SMPROGRAMS"
 !endif
!macroend
!macro InstallerMutex
 System::Call 'kernel32::CreateMutexW(p 0, i 0, w "Local\Banapig.Installer${PRODUCT_SUFFIX}") p.r0 ?e'
 Pop $1
 StrCpy $MutexHandle $0
 ${If} $1 = 183
  SetErrorLevel 2
  Abort
 ${EndIf}
!macroend
Function ReleaseMaintenance
 ${If} $MaintenanceOwned = 1
  System::Call 'kernel32::ReleaseMutex(p $MaintenanceHandle)'
  StrCpy $MaintenanceOwned 0
 ${EndIf}
 ${If} $MaintenanceHandle != 0
  System::Call 'kernel32::CloseHandle(p $MaintenanceHandle)'
  StrCpy $MaintenanceHandle 0
 ${EndIf}
FunctionEnd
Function .onInit
 StrCpy $MaintenanceHandle 0
 StrCpy $MaintenanceOwned 0
 SetShellVarContext current
 SetRegView 64
 ${IfNot} ${RunningX64}
  MessageBox MB_OK|MB_ICONSTOP "需要 64 位 Windows。" /SD IDOK
  SetErrorLevel 1
  Abort
 ${EndIf}
 !insertmacro InstallerMutex
 InitPluginsDir
 SetOutPath "$PLUGINSDIR\bootstrap"
 File "${MANAGED_DIR}\Banapig.exe"
 File "${MANAGED_DIR}\BanapigUpdater.exe"
 File /oname=LICENSE.txt "${REPO_ROOT}\LICENSE"
 File /oname=brand.ico "${BRAND_ICON}"
 Call OptionsLoad
FunctionEnd
Function DirectoryLeave
 ReadRegStr $0 HKCU "Software\Banapig${PRODUCT_SUFFIX}" "InstallLocation"
 ${If} $0 != ""
 ${AndIf} $0 != $INSTDIR
  MessageBox MB_OK|MB_ICONSTOP "已有安装在其他目录，请沿用原位置或先卸载。"
  Abort
 ${EndIf}
 IfFileExists "$INSTDIR\*.*" 0 directory_check_idle
 ReadINIStr $0 "$INSTDIR\config\install-proof.ini" "Banapig" "Product"
 ${If} $0 != "${PRODUCT_ID}"
  MessageBox MB_OK|MB_ICONSTOP "此目录不是此安装器管理的安装。若使用过 Inno 版，请先卸载旧版并保留数据，再重新安装。"
  Abort
 ${EndIf}
 directory_check_idle:
 nsExec::ExecToStack '"$PLUGINSDIR\bootstrap\BanapigUpdater.exe" --check-app "$INSTDIR"'
 Pop $Result
 Pop $Detail
 Call TraceMaintenanceResult
 ${If} $Result != 0
  MessageBox MB_OK|MB_ICONSTOP "目录不可用或应用仍在运行。请完全退出应用，并选择普通本地目录后重试。"
  Abort
 ${EndIf}
FunctionEnd
Section "Banapig"
 ReadRegStr $0 HKCU "Software\Banapig${PRODUCT_SUFFIX}" "InstallLocation"
 ${If} $0 != ""
 ${AndIf} $0 != $INSTDIR
  MessageBox MB_OK|MB_ICONSTOP "Banapig 已安装在其他目录，请先卸载。" /SD IDOK
  SetErrorLevel 1
  Abort
 ${EndIf}
 IfFileExists "$INSTDIR\*.*" 0 root_ok
 ReadINIStr $0 "$INSTDIR\config\install-proof.ini" "Banapig" "Product"
 ${If} $0 != "${PRODUCT_ID}"
  MessageBox MB_OK|MB_ICONSTOP "所选目录不是此安装器管理的安装。请选择空目录；若使用过 Inno 版，请先卸载旧版并保留数据。" /SD IDOK
  SetErrorLevel 1
  Abort
 ${EndIf}
 root_ok:
 !insertmacro InstallerStage "正在检查安装条件…"
 nsExec::ExecToStack '"$PLUGINSDIR\bootstrap\BanapigUpdater.exe" --gate-name "$INSTDIR"'
 Pop $Result
 Pop $Detail
 ${If} $Result != 0
 ${OrIf} $Detail == ""
  Goto maintenance_busy
 ${EndIf}
 ; This thread keeps the root locked until all installer work has finished.
 System::Call 'kernel32::CreateMutexW(p 0, i 0, w "$Detail") p.r0'
 StrCpy $MaintenanceHandle $0
 ${If} $MaintenanceHandle = 0
  Goto maintenance_busy
 ${EndIf}
 System::Call 'kernel32::WaitForSingleObject(p $MaintenanceHandle, i 0) i.r1'
 ${If} $1 != 0
 ${AndIf} $1 != 128
  Goto maintenance_busy
 ${EndIf}
 StrCpy $MaintenanceOwned 1
 nsExec::ExecToStack '"$PLUGINSDIR\bootstrap\BanapigUpdater.exe" --check-app "$INSTDIR"'
 Pop $Result
 Pop $Detail
 Call TraceMaintenanceResult
 ${If} $Result != 0
  MessageBox MB_OK|MB_ICONSTOP "请先从托盘完全退出 Banapig，再重试安装。目录也不能是链接。" /SD IDOK
  Call ReleaseMaintenance
  SetErrorLevel 1
  Abort
 ${EndIf}
 ; A newly created root remains repairable if extraction or installation is interrupted.
 ClearErrors
 CreateDirectory "$INSTDIR\config"
 WriteINIStr "$INSTDIR\config\install-proof.ini" "Banapig" "Product" "${PRODUCT_ID}"
 IfErrors install_failed
 !insertmacro InstallerStage "正在提取程序文件…"
 SetOutPath "$PLUGINSDIR\payload"
 File /r "${MANAGED_DIR}\versions\${VERSION}\*.*"
 !insertmacro InstallerStage "正在校验并安装版本…"
 nsExec::ExecToStack '"$PLUGINSDIR\bootstrap\BanapigUpdater.exe" --install-root "$INSTDIR" "$PLUGINSDIR\payload" ${VERSION} ${PAYLOAD_HASH}'
 Pop $Result
 Pop $Detail
 Call TraceMaintenanceResult
 ${If} $Result != 0
  MessageBox MB_OK|MB_ICONSTOP "版本校验或安装失败，现有版本未被覆盖。请检查磁盘空间，或使用更新版本安装器。" /SD IDOK
  Call ReleaseMaintenance
  SetErrorLevel 1
  Abort
 ${EndIf}
 SetOutPath "$INSTDIR"
 ClearErrors
 WriteUninstaller "$INSTDIR\Uninstall.exe"
 IfErrors install_failed
 WriteRegStr HKCU "Software\Banapig${PRODUCT_SUFFIX}" "InstallLocation" "$INSTDIR"
 WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\Banapig${PRODUCT_SUFFIX}" "DisplayName" "Banapig${PRODUCT_SUFFIX}"
 WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\Banapig${PRODUCT_SUFFIX}" "DisplayVersion" "${VERSION}"
 WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\Banapig${PRODUCT_SUFFIX}" "Publisher" "Banapig"
 WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\Banapig${PRODUCT_SUFFIX}" "InstallLocation" "$INSTDIR"
 WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\Banapig${PRODUCT_SUFFIX}" "DisplayIcon" "$INSTDIR\Banapig.exe"
 WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\Banapig${PRODUCT_SUFFIX}" "UninstallString" '$\"$INSTDIR\Uninstall.exe$\"'
 WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\Banapig${PRODUCT_SUFFIX}" "QuietUninstallString" '$\"$INSTDIR\Uninstall.exe$\" /S'
 WriteRegDWORD HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\Banapig${PRODUCT_SUFFIX}" "NoModify" 1
 WriteRegDWORD HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\Banapig${PRODUCT_SUFFIX}" "NoRepair" 1
 !insertmacro InstallerStage "正在保存启动入口…"
 !insertmacro ShortcutRoots
 ${If} $ShortcutDesktop == ""
 ${OrIf} $ShortcutPrograms == ""
  Goto install_failed
 ${EndIf}
 ClearErrors
 CreateDirectory "$ShortcutDesktop"
 CreateDirectory "$ShortcutPrograms"
 ${If} $OptionDesktop = 1
  CreateShortcut "$ShortcutDesktop\Banapig.lnk" "$INSTDIR\Banapig.exe" "" "$INSTDIR\Banapig.exe" 0
 ${Else}
  Delete "$ShortcutDesktop\Banapig.lnk"
 ${EndIf}
 ${If} $OptionPrograms = 1
  CreateShortcut "$ShortcutPrograms\Banapig.lnk" "$INSTDIR\Banapig.exe" "" "$INSTDIR\Banapig.exe" 0
 ${Else}
  Delete "$ShortcutPrograms\Banapig.lnk"
 ${EndIf}
 IfErrors install_failed
 nsExec::ExecToStack '"$PLUGINSDIR\bootstrap\BanapigUpdater.exe" --apply-install-options "$INSTDIR" $OptionAutoStart $OptionProtocol'
 Pop $Result
 Pop $Detail
 Call TraceMaintenanceResult
 ${If} $Result != 0
  MessageBox MB_OK|MB_ICONSTOP "启动入口设置未完成。请完全退出 Banapig 后重试；若入口属于其他程序，请取消对应选项。已有配置会保留。" /SD IDOK
  Call ReleaseMaintenance
  SetErrorLevel 1
  Abort
 ${EndIf}
 WriteINIStr "$INSTDIR\config\install-proof.ini" "Options" "AutoStart" "$OptionAutoStart"
 WriteINIStr "$INSTDIR\config\install-proof.ini" "Options" "Protocol" "$OptionProtocol"
 WriteINIStr "$INSTDIR\config\install-proof.ini" "Options" "Desktop" "$OptionDesktop"
 WriteINIStr "$INSTDIR\config\install-proof.ini" "Options" "StartMenu" "$OptionPrograms"
 IfErrors install_failed
 Goto install_done
 maintenance_busy:
 MessageBox MB_OK|MB_ICONSTOP "此目录正在安装或更新。请等待现有操作完成后重试。" /SD IDOK
 Call ReleaseMaintenance
 SetErrorLevel 1
 Abort
 install_failed:
 MessageBox MB_OK|MB_ICONSTOP "无法写入启动器或卸载程序，请关闭占用文件的程序后重试。" /SD IDOK
 Call ReleaseMaintenance
 SetErrorLevel 1
 Abort
 install_done:
 Call ReleaseMaintenance
 !insertmacro InstallerStageDone
SectionEnd
Function un.onInit
 StrCpy $DeleteData 0
 SetShellVarContext current
 SetRegView 64
 !insertmacro InstallerMutex
 Call un.LoadDataOption
 ReadINIStr $0 "$INSTDIR\config\install-proof.ini" "Banapig" "Product"
 ${If} $0 != "${PRODUCT_ID}"
  SetErrorLevel 1
  Abort
 ${EndIf}
FunctionEnd
Section "Uninstall"
 !insertmacro InstallerStage "正在检查卸载条件…"
 InitPluginsDir
 CopyFiles /SILENT "$INSTDIR\BanapigUpdater.exe" "$PLUGINSDIR\BanapigUpdater.exe"
 nsExec::ExecToStack '"$PLUGINSDIR\BanapigUpdater.exe" --check-uninstall "$INSTDIR"'
 Pop $Result
 Pop $Detail
 Call un.TraceMaintenanceResult
 ${If} $Result != 0
  MessageBox MB_OK|MB_ICONSTOP "请先从托盘完全退出 Banapig，再重试卸载。" /SD IDOK
  SetErrorLevel 1
  Abort
 ${EndIf}
 ${If} $DeleteData = 1
  !insertmacro InstallerStage "正在清理已确认的应用数据…"
  nsExec::ExecToStack '"$INSTDIR\Banapig.exe" --installer-clear-data'
  Pop $Result
  Pop $Detail
  ${If} $Result != 0
   MessageBox MB_OK|MB_ICONSTOP "数据清理未完成。请先退出应用并确认代理恢复、移除网络权限服务后重试；未知文件和备份始终保留。" /SD IDOK
   SetErrorLevel 1
   Abort
  ${EndIf}
 ${EndIf}
 !insertmacro InstallerStage "正在清理本程序的启动入口…"
 nsExec::ExecToStack '"$INSTDIR\Banapig.exe" --installer-options 0 0'
 Pop $Result
 Pop $Detail
 Call un.TraceMaintenanceResult
 ${If} $Result != 0
  MessageBox MB_OK|MB_ICONSTOP "无法确认启动入口已清理。请先完全退出 Banapig，并在应用设置中处理启动和链接关联后重试。" /SD IDOK
  SetErrorLevel 1
  Abort
 ${EndIf}
 ClearErrors
 Rename "$INSTDIR\Banapig.exe" "$INSTDIR\Banapig.exe.uninstall"
 IfErrors uninstall_failed
 !insertmacro InstallerStage "正在移除已验证的程序文件…"
 nsExec::ExecToStack '"$PLUGINSDIR\BanapigUpdater.exe" --cleanup-root "$INSTDIR" ${PRODUCT_ID}'
 Pop $Result
 Pop $Detail
 Call un.TraceMaintenanceResult
 ${If} $Result != 0
  Rename "$INSTDIR\Banapig.exe.uninstall" "$INSTDIR\Banapig.exe"
  Goto uninstall_failed
 ${EndIf}
 Delete "$INSTDIR\Banapig.exe.uninstall"
 Delete "$INSTDIR\BanapigUpdater.exe"
 Delete "$INSTDIR\Uninstall.exe"
 !insertmacro ShortcutRoots
 Delete "$ShortcutDesktop\Banapig.lnk"
 Delete "$ShortcutPrograms\Banapig.lnk"
 DeleteRegKey HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\Banapig${PRODUCT_SUFFIX}"
 DeleteRegKey HKCU "Software\Banapig${PRODUCT_SUFFIX}"
 RMDir "$INSTDIR"
 Goto uninstall_done
 uninstall_failed:
 MessageBox MB_OK|MB_ICONSTOP "卸载未完成，已保留无法验证或被占用的文件。" /SD IDOK
 SetErrorLevel 1
 Abort
 uninstall_done:
 !insertmacro InstallerStageDone
SectionEnd
