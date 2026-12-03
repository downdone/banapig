Function un.LoadDataOption
 ${GetParameters} $2
 ClearErrors
 ${GetOptions} $2 "/DELETE_DATA=" $1
 ${IfNot} ${Errors}
  ${If} $1 != "0"
  ${AndIf} $1 != "1"
   SetErrorLevel 1
   Abort
  ${EndIf}
  StrCpy $DeleteData $1
 ${EndIf}
FunctionEnd

Function un.DataOptionsCreate
 !insertmacro MUI_HEADER_TEXT "应用数据" "默认保留配置和订阅"
 nsDialogs::Create 1018
 Pop $0
 ${If} $0 == error
  Abort
 ${EndIf}
 ${NSD_CreateCheckbox} 0 8u 100% 24u "删除此账户的 Banapig 配置、订阅、凭据、日志和缓存"
 Pop $DeleteDataCheckbox
 ${NSD_SetState} $DeleteDataCheckbox $DeleteData
 ${NSD_CreateLabel} 0 42u 100% 38u "主动选择后无法撤销。备份、自定义数据位置和未知文件保留。恢复未完成或仍有网络权限服务时，请先返回应用处理。"
 Pop $0
 nsDialogs::Show
FunctionEnd

Function un.DataOptionsLeave
 ${NSD_GetState} $DeleteDataCheckbox $DeleteData
 ${If} $DeleteData = 1
  MessageBox MB_YESNO|MB_ICONEXCLAMATION|MB_DEFBUTTON2 "确认永久删除此账户的已知应用数据？备份和未知文件会保留。" IDYES check_data
  Abort
  check_data:
  nsExec::ExecToStack '"$INSTDIR\Banapig.exe" --installer-clear-data --check'
  Pop $Result
  Pop $Detail
  ${If} $Result != 0
   MessageBox MB_OK|MB_ICONSTOP "暂时无法安全清理。请先退出应用，确认代理恢复完成并移除网络权限服务，再重试。"
   Abort
  ${EndIf}
 ${EndIf}
FunctionEnd
