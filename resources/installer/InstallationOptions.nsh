; One options page for both interactive and silent installs.
; Priority: explicit command line > recorded preference > first-install defaults.
!macro LoadOption Variable Key Flag
 ReadINIStr $1 "$0\config\install-proof.ini" "Options" "${Key}"
 ${If} $1 == "0"
 ${OrIf} $1 == "1"
  StrCpy ${Variable} $1
 ${EndIf}
 ClearErrors
 ${GetOptions} $2 "/${Flag}=" $1
 ${IfNot} ${Errors}
  ${If} $1 != "0"
  ${AndIf} $1 != "1"
   MessageBox MB_OK|MB_ICONSTOP "安装选项 ${Flag} 只能为 0 或 1。" /SD IDOK
   SetErrorLevel 1
   Abort
  ${EndIf}
  StrCpy ${Variable} $1
 ${EndIf}
!macroend

!macro LoadMode Variable Flag
 ClearErrors
 ${GetOptions} $2 "/${Flag}=" $1
 ${IfNot} ${Errors}
  ${If} $1 != "0"
  ${AndIf} $1 != "1"
   MessageBox MB_OK|MB_ICONSTOP "安装选项 ${Flag} 只能为 0 或 1。" /SD IDOK
   SetErrorLevel 1
   Abort
  ${EndIf}
  StrCpy ${Variable} $1
 ${EndIf}
!macroend
!macro ModeChoice Handle Variable Label Top
 ${NSD_CreateLabel} 0 ${Top}u 44% 14u "${Label}"
 Pop $3
 ${NSD_CreateDropList} 48% ${Top}u 52% 70u ""
 Pop ${Handle}
 ${NSD_CB_AddString} ${Handle} "保持当前"
 ${NSD_CB_AddString} ${Handle} "关闭"
 ${NSD_CB_AddString} ${Handle} "开启"
 IntOp $3 ${Variable} + 1
 ${NSD_CB_SetSelectionIndex} ${Handle} $3
!macroend
Function OptionsLoad
 StrCpy $OptionDesktop 1
 StrCpy $OptionPrograms 1
 ReadRegStr $0 HKCU "Software\Banapig${PRODUCT_SUFFIX}" "InstallLocation"
 StrCpy $ExistingInstall $0
 StrCpy $OptionAutoStart 0
 StrCpy $OptionProtocol 0
 ${If} $ExistingInstall != ""
  StrCpy $OptionAutoStart -1
  StrCpy $OptionProtocol -1
 ${EndIf}
 ${GetParameters} $2
 !insertmacro LoadOption $OptionDesktop Desktop DESKTOP
 !insertmacro LoadOption $OptionPrograms StartMenu STARTMENU
 !insertmacro LoadMode $OptionAutoStart AUTOSTART
 !insertmacro LoadMode $OptionProtocol PROTOCOL
FunctionEnd

Function OptionsCreate
 ${If} $ExistingInstall != ""
  ReadRegStr $0 HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\Banapig${PRODUCT_SUFFIX}" "DisplayVersion"
  !insertmacro MUI_HEADER_TEXT "升级或修复 Banapig" "当前版本 $0 → ${VERSION}；选择快捷方式和启动入口"
 ${Else}
  !insertmacro MUI_HEADER_TEXT "安装 Banapig ${VERSION}" "选择快捷方式和启动入口"
 ${EndIf}
 nsDialogs::Create 1018
 Pop $0
 ${If} $0 == error
  Abort
 ${EndIf}
 ${NSD_CreateCheckbox} 0 8u 100% 14u "创建桌面快捷方式"
 Pop $DesktopCheckbox
 ${NSD_SetState} $DesktopCheckbox $OptionDesktop
 ${NSD_CreateCheckbox} 0 32u 100% 14u "创建开始菜单快捷方式"
 Pop $ProgramsCheckbox
 ${NSD_SetState} $ProgramsCheckbox $OptionPrograms
 !insertmacro ModeChoice $AutoStartChoice $OptionAutoStart "登录 Windows 后启动" 66
 !insertmacro ModeChoice $ProtocolChoice $OptionProtocol "接收 banapig 链接" 94
 ${NSD_CreateLink} 0 132u 100% 14u "查看 Banapig 许可证"
 Pop $3
 ${NSD_OnClick} $3 ShowLicense
 nsDialogs::Show
FunctionEnd

Function OptionsLeave
 ${NSD_GetState} $DesktopCheckbox $OptionDesktop
 ${NSD_GetState} $ProgramsCheckbox $OptionPrograms
 ${NSD_CB_GetSelectionIndex} $AutoStartChoice $OptionAutoStart
 IntOp $OptionAutoStart $OptionAutoStart - 1
 ${NSD_CB_GetSelectionIndex} $ProtocolChoice $OptionProtocol
 IntOp $OptionProtocol $OptionProtocol - 1
FunctionEnd

Function FinishShow
 ${If} $ExistingInstall != ""
  ${NSD_SetState} $mui.FinishPage.Run ${BST_UNCHECKED}
 ${EndIf}
FunctionEnd

Function LaunchInstalled
 ; Silent mode never opens the application, including isolated installer tests.
 IfSilent launch_done
 !ifndef TEST_PRODUCT
  Exec '"$INSTDIR\Banapig.exe"'
 !endif
 launch_done:
FunctionEnd

Function ShowLicense
 ExecShell "open" "$PLUGINSDIR\bootstrap\LICENSE.txt"
FunctionEnd
