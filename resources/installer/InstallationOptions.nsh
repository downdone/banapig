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
 ${UiLabel} 0 ${Top}u 44% ${UiRowU}u "${Label}"
 Pop $3
 ${NSD_CreateDropList} -${UiFieldU}u ${Top}u ${UiFieldU}u 70u ""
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
  !insertmacro MUI_HEADER_TEXT "安装选项" "当前版本 $0 → ${VERSION}"
 ${Else}
  !insertmacro MUI_HEADER_TEXT "安装选项" "选择快捷方式、登录启动和链接入口。"
 ${EndIf}
 nsDialogs::Create 1018
 Pop $0
 ${If} $0 == error
  Abort
 ${EndIf}
 !insertmacro UiHeading "快捷方式" 0
 ${NSD_CreateCheckbox} 0 24u 100% ${UiRowU}u "创建桌面快捷方式"
 Pop $DesktopCheckbox
 ${NSD_SetState} $DesktopCheckbox $OptionDesktop
 ${NSD_CreateCheckbox} 0 44u 100% ${UiRowU}u "创建开始菜单入口"
 Pop $ProgramsCheckbox
 ${NSD_SetState} $ProgramsCheckbox $OptionPrograms
 !insertmacro UiHeading "启动与链接" 72
 !insertmacro ModeChoice $AutoStartChoice $OptionAutoStart "登录 Windows 后启动" 96
 !insertmacro ModeChoice $ProtocolChoice $OptionProtocol "接收 banapig 链接" 120
 GetDlgItem $3 $HWNDPARENT 1
 SendMessage $3 ${WM_SETTEXT} 0 "STR:下一步(&N)"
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
