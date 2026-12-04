; Installer presentation only. The main script owns validation, commit and four option values.
; NSIS dialog units scale with the generated global font; do not add a second size table.
Var UiHeadingFont
Var UiSummary
Var UiRun
Var UiReleaseNotes
Var UiIcon
Var UiIconHandle

; All custom sections use the native page surface, including offscreen/print rendering.
; Transparent static labels depend on a live parent backing store and can disappear on redraw.
!define UiLabel `!insertmacro UiLabel `
!macro UiLabel X Y Width Height Text
 Push $R9
 ${NSD_CreateLabel} ${X} ${Y} ${Width} ${Height} "${Text}"
 Pop $R9
 ${NSD_RemoveExStyle} $R9 ${WS_EX_TRANSPARENT}
 Exch $R9
!macroend

!macro UiHeading Text Top
 ${UiLabel} 0 ${Top}u 100% ${UiRowU}u "${Text}"
 Pop $3
 SendMessage $3 ${WM_SETFONT} $UiHeadingFont 1
!macroend

!macro CreateUiFont Prefix
Function ${Prefix}UiInit
 CreateFont $UiHeadingFont "Microsoft YaHei UI" ${UiHeadingPoints} 700
FunctionEnd
Function ${Prefix}UiEnd
 System::Call 'gdi32::DeleteObject(p $UiHeadingFont)'
FunctionEnd
!macroend
!insertmacro CreateUiFont ""
!insertmacro CreateUiFont un.

!macro DescribeOption Variable Output
 StrCpy ${Output} "保持原设置"
 ${If} ${Variable} = 0
  StrCpy ${Output} "关闭"
 ${ElseIf} ${Variable} = 1
  StrCpy ${Output} "开启"
 ${EndIf}
!macroend

Function BuildEntrySummary
 Push $0
 Push $1
 Push $2
 Push $3
 !insertmacro DescribeOption $OptionDesktop $0
 !insertmacro DescribeOption $OptionPrograms $1
 !insertmacro DescribeOption $OptionAutoStart $2
 !insertmacro DescribeOption $OptionProtocol $3
 StrCpy $UiSummary "桌面快捷方式：$0$\r$\n开始菜单入口：$1$\r$\n登录后启动：$2$\r$\nbanapig 链接：$3"
 Pop $3
 Pop $2
 Pop $1
 Pop $0
FunctionEnd

Function WelcomeCreate
 !insertmacro MUI_HEADER_TEXT "Banapig" "${VERSION} · Windows x64"
 nsDialogs::Create 1018
 Pop $0
 ${If} $0 == error
  Abort
 ${EndIf}
 ${NSD_CreateIcon} 0 0 24u 24u ""
 Pop $UiIcon
 ${NSD_SetIcon} $UiIcon "$PLUGINSDIR\bootstrap\brand.ico" $UiIconHandle
 StrCpy $1 "安装 Banapig"
 ${If} $ExistingInstall != ""
  StrCpy $1 "更新或修复 Banapig"
 ${EndIf}
 ${UiLabel} 32u 4u -32u ${UiRowU}u "$1"
 Pop $3
 SendMessage $3 ${WM_SETFONT} $UiHeadingFont 1
 ${UiLabel} 0 36u 100% 20u "代理与隧道，一个窗口管好。"
 Pop $3
 ${UiLabel} 0 68u 100% 32u "安装范围：当前 Windows 用户$\r$\n应用版本：${VERSION}"
 Pop $3
 ${If} $ExistingInstall != ""
  ${UiLabel} 0 108u 100% 20u "已有配置和订阅将保留。"
  Pop $3
 ${EndIf}
 nsDialogs::Show
 ${NSD_FreeIcon} $UiIconHandle
FunctionEnd

!macro UiDirectory Top
 ${NSD_CreateText} 0 ${Top}u 100% ${UiRowU}u "$INSTDIR"
 Pop $3
 ${NSD_Edit_SetReadOnly} $3 1
!macroend

Function ReadyCreate
 !insertmacro MUI_HEADER_TEXT "确认安装" "核对安装位置和所选入口。"
 nsDialogs::Create 1018
 Pop $0
 ${If} $0 == error
  Abort
 ${EndIf}
 !insertmacro UiHeading "Banapig ${VERSION}" 0
 ${UiLabel} 0 24u 100% 12u "安装位置"
 Pop $3
 !insertmacro UiDirectory 40
 Call BuildEntrySummary
 ${UiLabel} 0 72u 100% 64u "$UiSummary"
 Pop $3
 GetDlgItem $3 $HWNDPARENT 1
 StrCpy $1 "安装(&I)"
 ${If} $ExistingInstall != ""
  StrCpy $1 "更新或修复(&I)"
 ${EndIf}
 SendMessage $3 ${WM_SETTEXT} 0 "STR:$1"
 nsDialogs::Show
FunctionEnd

Function CompleteCreate
 !insertmacro MUI_HEADER_TEXT "安装完成" "Banapig ${VERSION}"
 nsDialogs::Create 1018
 Pop $0
 ${If} $0 == error
  Abort
 ${EndIf}
 !insertmacro UiDirectory 0
 Call BuildEntrySummary
 ${UiLabel} 0 32u 100% 64u "$UiSummary"
 Pop $3
 ${NSD_CreateCheckbox} 0 104u 100% ${UiRowU}u "启动 Banapig"
 Pop $UiRun
 ${If} $ExistingInstall == ""
  ${NSD_Check} $UiRun
 ${EndIf}
 ${NSD_CreateCheckbox} 0 124u 100% ${UiRowU}u "查看本版本更新"
 Pop $UiReleaseNotes
 GetDlgItem $3 $HWNDPARENT 1
 SendMessage $3 ${WM_SETTEXT} 0 "STR:完成(&F)"
 GetDlgItem $3 $HWNDPARENT 3
 EnableWindow $3 0
 nsDialogs::Show
FunctionEnd

Function CompleteLeave
 IfSilent complete_done
 ${NSD_GetState} $UiRun $0
 ${If} $0 = ${BST_CHECKED}
  !ifdef TEST_PRODUCT
   Exec '"$INSTDIR\Banapig.exe" --version'
  !else
   Exec '"$INSTDIR\Banapig.exe"'
  !endif
 ${EndIf}
 ${NSD_GetState} $UiReleaseNotes $0
 ${If} $0 = ${BST_CHECKED}
  !ifndef TEST_PRODUCT
   ExecShell "open" "https://github.com/downdone/banapig/releases/tag/v${VERSION}"
  !endif
 ${EndIf}
 complete_done:
FunctionEnd

Function un.CompleteCreate
 !insertmacro MUI_HEADER_TEXT "卸载完成" "Banapig 已从当前账户移除。"
 nsDialogs::Create 1018
 Pop $0
 ${If} $0 == error
  Abort
 ${EndIf}
 ${If} $DeleteData = 0
  ${UiLabel} 0 8u 100% 32u "配置、订阅和历史已保留。"
 ${Else}
  ${UiLabel} 0 8u 100% 32u "已删除所选应用数据。"
 ${EndIf}
 Pop $3
 ${UiLabel} 0 52u 100% 32u "备份和未知文件已保留。"
 Pop $3
 GetDlgItem $3 $HWNDPARENT 1
 SendMessage $3 ${WM_SETTEXT} 0 "STR:完成(&F)"
 GetDlgItem $3 $HWNDPARENT 3
 EnableWindow $3 0
 nsDialogs::Show
FunctionEnd

; Native progress is indeterminate while helpers run; never display a completed extraction as 100% installation.
!macro InstallerStage Text
 ; MUI owns the nested progress page; the bar is not a child of the outer wizard.
 StrCpy $9 $mui.InstFilesPage.ProgressBar
 System::Call 'user32::GetWindowLongW(p r9, i -16) i.r8'
 IntOp $8 $8 | 8
 System::Call 'user32::SetWindowLongW(p r9, i -16, i r8)'
 SendMessage $9 0x040A 1 30
 SetDetailsPrint textonly
 DetailPrint "${Text}"
 SetDetailsPrint none
!macroend
!macro InstallerStageDone
 StrCpy $9 $mui.InstFilesPage.ProgressBar
 SendMessage $9 0x040A 0 0
 SendMessage $9 0x0402 100 0
 SetDetailsPrint textonly
 DetailPrint "操作完成"
!macroend

Function .onGUIEnd
 Call UiEnd
FunctionEnd
Function un.onGUIEnd
 Call un.UiEnd
FunctionEnd
