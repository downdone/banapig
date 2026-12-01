Unicode true
ManifestDPIAware true
RequestExecutionLevel user
SetCompressor /SOLID lzma
SetCompressorDictSize 32
!include "MUI2.nsh"
!include "LogicLib.nsh"
!include "x64.nsh"
!include "build-config.nsh"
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
!define MUI_WELCOMEPAGE_TITLE "安装 Banapig"
!define MUI_WELCOMEPAGE_TEXT "代理与隧道，一处管理。$\r$\n$\r$\n将为当前用户安装 Banapig，无需管理员权限。"
!define MUI_FINISHPAGE_TEXT "Banapig 已安装。已创建桌面和开始菜单快捷方式。$\r$\n用户配置独立保存，卸载时会保留。"
!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "SimpChinese"
Var MutexHandle
Var Result
Var Detail
Var ShortcutDesktop
Var ShortcutPrograms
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
Function .onInit
 SetShellVarContext current
 SetRegView 64
 ${IfNot} ${RunningX64}
  MessageBox MB_OK|MB_ICONSTOP "需要 64 位 Windows。" /SD IDOK
  SetErrorLevel 1
  Abort
 ${EndIf}
 !insertmacro InstallerMutex
FunctionEnd
Section "Banapig"
 InitPluginsDir
 SetOutPath "$PLUGINSDIR\bootstrap"
 File "${MANAGED_DIR}\Banapig.exe"
 File "${MANAGED_DIR}\BanapigUpdater.exe"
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
  MessageBox MB_OK|MB_ICONSTOP "所选目录包含其他文件，请选择空目录。" /SD IDOK
  SetErrorLevel 1
  Abort
 ${EndIf}
 root_ok:
 nsExec::ExecToStack '"$PLUGINSDIR\bootstrap\BanapigUpdater.exe" --check-root "$INSTDIR"'
 Pop $Result
 Pop $Detail
 ${If} $Result != 0
  MessageBox MB_OK|MB_ICONSTOP "请先从托盘完全退出 Banapig，再重试安装。目录也不能是链接。" /SD IDOK
  SetErrorLevel 1
  Abort
 ${EndIf}
 SetOutPath "$PLUGINSDIR\payload"
 File /r "${MANAGED_DIR}\versions\${VERSION}\*.*"
 nsExec::ExecToStack '"$PLUGINSDIR\bootstrap\BanapigUpdater.exe" --stage-root "$INSTDIR" "$PLUGINSDIR\payload" ${VERSION} ${PAYLOAD_HASH}'
 Pop $Result
 Pop $Detail
 ${If} $Result != 0
  MessageBox MB_OK|MB_ICONSTOP "版本校验或安装失败，现有版本未被覆盖。请检查磁盘空间，或使用更新版本安装器。" /SD IDOK
  SetErrorLevel 1
  Abort
 ${EndIf}
 SetOutPath "$INSTDIR"
 ClearErrors
 CopyFiles /SILENT "$PLUGINSDIR\bootstrap\Banapig.exe" "$INSTDIR\Banapig.exe"
 CopyFiles /SILENT "$PLUGINSDIR\bootstrap\BanapigUpdater.exe" "$INSTDIR\BanapigUpdater.exe"
 WriteINIStr "$INSTDIR\config\install-proof.ini" "Banapig" "Product" "${PRODUCT_ID}"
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
 !insertmacro ShortcutRoots
 ${If} $ShortcutDesktop == ""
 ${OrIf} $ShortcutPrograms == ""
  Goto install_failed
 ${EndIf}
 ClearErrors
 CreateDirectory "$ShortcutDesktop"
 CreateDirectory "$ShortcutPrograms"
 CreateShortcut "$ShortcutDesktop\Banapig.lnk" "$INSTDIR\Banapig.exe" "" "$INSTDIR\Banapig.exe" 0
 CreateShortcut "$ShortcutPrograms\Banapig.lnk" "$INSTDIR\Banapig.exe" "" "$INSTDIR\Banapig.exe" 0
 IfErrors install_failed
 Goto install_done
 install_failed:
 MessageBox MB_OK|MB_ICONSTOP "无法写入启动器或卸载程序，请关闭占用文件的程序后重试。" /SD IDOK
 SetErrorLevel 1
 Abort
 install_done:
SectionEnd
Function un.onInit
 SetShellVarContext current
 SetRegView 64
 !insertmacro InstallerMutex
 ReadINIStr $0 "$INSTDIR\config\install-proof.ini" "Banapig" "Product"
 ${If} $0 != "${PRODUCT_ID}"
  SetErrorLevel 1
  Abort
 ${EndIf}
FunctionEnd
Section "Uninstall"
 InitPluginsDir
 CopyFiles /SILENT "$INSTDIR\BanapigUpdater.exe" "$PLUGINSDIR\BanapigUpdater.exe"
 nsExec::ExecToStack '"$PLUGINSDIR\BanapigUpdater.exe" --check-root "$INSTDIR"'
 Pop $Result
 Pop $Detail
 ${If} $Result != 0
  MessageBox MB_OK|MB_ICONSTOP "请先从托盘完全退出 Banapig，再重试卸载。" /SD IDOK
  SetErrorLevel 1
  Abort
 ${EndIf}
 ClearErrors
 Rename "$INSTDIR\Banapig.exe" "$INSTDIR\Banapig.exe.uninstall"
 IfErrors uninstall_failed
 nsExec::ExecToStack '"$PLUGINSDIR\BanapigUpdater.exe" --cleanup-root "$INSTDIR" ${PRODUCT_ID}'
 Pop $Result
 Pop $Detail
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
SectionEnd
