; Owner: distribution. The updater alone owns payload verification and version removal.
; Never enable proxy/service, kill processes, adopt an unknown root or delete it recursively.
; Contract: docs/adr/0091-native-x64-installer.md; guard: managed_install_tests.
#include "build-config.iss"

[Setup]
AppId={#StringChange(ProductId, "{", "{{")}
AppName=Banapig{#ProductSuffix}
AppVersion={#AppVersion}
AppPublisher=Banapig
DefaultDirName={code:DefaultInstallDirectory}
PrivilegesRequired=lowest
SetupArchitecture=x64
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
CreateUninstallRegKey=no
UninstallFilesDir={app}\config\uninstaller
OutputDir={#OutputDir}
OutputBaseFilename={#OutputBase}
SetupIconFile={#BrandIcon}
UninstallDisplayIcon={app}\Banapig.exe
VersionInfoDescription=Banapig 安装程序
VersionInfoProductName=Banapig
VersionInfoVersion={#AppVersion}.0
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
DisableWelcomePage=no
DisableDirPage=no
DisableProgramGroupPage=yes
CloseApplications=no
RestartApplications=no
UsePreviousAppDir=no
SetupLogging=yes
LicenseFile={#RepoRoot}\LICENSE

[Languages]
Name: "chinesesimplified"; MessagesFile: "compiler:Languages\ChineseSimplified.isl"

[Files]
Source: "{#ManagedDir}\Banapig.exe"; DestDir: "{tmp}\bootstrap"; Flags: dontcopy
Source: "{#ManagedDir}\BanapigUpdater.exe"; DestDir: "{tmp}\bootstrap"; Flags: dontcopy
Source: "{#ManagedDir}\versions\{#AppVersion}\*"; DestDir: "{tmp}\payload"; Flags: dontcopy recursesubdirs createallsubdirs

[Run]
#ifdef TestProduct
; Keep the native choices visible in isolated wizard tests; neither action opens GUI/browser.
Filename: "{app}\Banapig.exe"; Parameters: "--version"; Description: "启动 Banapig"; Flags: postinstall nowait skipifsilent unchecked; Check: MayLaunch
Filename: "{app}\Banapig.exe"; Parameters: "--version"; Description: "查看本版本更新"; Flags: postinstall nowait skipifsilent unchecked; Check: MayLaunch
#else
Filename: "{app}\Banapig.exe"; Description: "启动 Banapig"; Flags: postinstall nowait skipifsilent unchecked; Check: MayLaunch
Filename: "https://github.com/downdone/banapig/releases/tag/v{#AppVersion}"; Description: "查看本版本更新"; Flags: postinstall shellexec skipifsilent unchecked; Check: MayLaunch
#endif

[UninstallDelete]
Type: dirifempty; Name: "{app}\config\uninstaller"
Type: dirifempty; Name: "{app}\config"
Type: dirifempty; Name: "{app}"

[Code]
const
  ProductId = '{#ProductId}';
  LegacyId = '{#LegacyId}';
  ProductKey = 'Software\Banapig{#ProductSuffix}';
  UninstallKey = 'Software\Microsoft\Windows\CurrentVersion\Uninstall\Banapig{#ProductSuffix}';
var
  OptionsPage: TWizardPage;
  DesktopOption, ProgramsOption: TNewCheckBox;
  AutoStartMode, ProtocolMode: TNewComboBox;
  ExistingRoot, OldProof, LastFailure: String;
  DesktopValue, ProgramsValue, AutoStartValue, ProtocolValue: Integer;
  HelpersReady, ProofChanged, InstallCommitted: Boolean;

function Quoted(const Value: String): String;
begin
  Result := '"' + Value + '"';
end;

function DefaultInstallDirectory(Param: String): String;
begin
  if not RegQueryStringValue(HKCU64,ProductKey,'InstallLocation',Result) then
    Result := ExpandConstant('{localappdata}\Programs\Banapig{#ProductSuffix}');
end;

procedure Fail(const MessageText: String);
begin
  Log('Blocked maintenance: '+MessageText);
  SuppressibleMsgBox(MessageText,mbError,MB_OK,IDOK);
  { Abort is fatal only at the guarded install/uninstall events used below. }
  Abort;
end;

function ProofPath: String;
begin
  Result := ExpandConstant('{app}\config\install-proof.ini');
end;

function RunHelper(const FileName, Params: String): Boolean;
var
  Code, I: Integer;
  Output: TExecOutput;
begin
  LastFailure := '';
  try
    Result := ExecAndCaptureOutput(FileName, Params, '', SW_HIDE, ewWaitUntilTerminated, Code, Output);
    for I := 0 to GetArrayLength(Output.StdOut)-1 do Log('maintenance: ' + Output.StdOut[I]);
    for I := 0 to GetArrayLength(Output.StdErr)-1 do Log('maintenance: ' + Output.StdErr[I]);
    Result := Result and (Code = 0) and not Output.Error;
    Log('maintenance exit='+IntToStr(Code));
    if not Result then LastFailure := '维护未完成，请完全退出 Banapig 后重试。';
  except
    Result := False;
    LastFailure := '维护程序无法运行，请关闭占用文件的程序后重试。';
    Log(GetExceptionMessage);
  end;
end;

procedure PrepareHelpers;
begin
  if HelpersReady then Exit;
  ExtractTemporaryFiles('{tmp}\bootstrap\*');
  HelpersReady := True;
end;

function ReadChoice(const Name: String; Default: Integer): Integer;
var
  Value: String;
begin
  Value := ExpandConstant('{param:' + Name + '|}');
  if Value = '' then begin Result := Default; Exit; end;
  if (Value <> '0') and (Value <> '1') then Fail(Name + ' 只能为 0 或 1。');
  Result := StrToInt(Value);
end;

function InitializeSetup: Boolean;
begin
  Result := not CheckForMutexes('Local\Banapig.Installer{#ProductSuffix}');
  if Result then CreateMutex('Local\Banapig.Installer{#ProductSuffix}');
  if not Result then SuppressibleMsgBox('另一个安装或卸载操作正在进行，请等待其结束后重试。',mbError,MB_OK,IDOK);
end;

procedure AddMode(const Caption: String; Y: Integer; var Mode: TNewComboBox; Value: Integer);
var
  LabelControl: TNewStaticText;
begin
  LabelControl := TNewStaticText.Create(OptionsPage);
  LabelControl.Parent := OptionsPage.Surface;
  LabelControl.Caption := Caption;
  LabelControl.SetBounds(0, ScaleY(Y+4), ScaleX(200), ScaleY(24));
  Mode := TNewComboBox.Create(OptionsPage);
  Mode.Parent := OptionsPage.Surface;
  Mode.Style := csDropDownList;
  Mode.SetBounds(ScaleX(220), ScaleY(Y), ScaleX(180), ScaleY(28));
  Mode.Items.Add('保持当前'); Mode.Items.Add('关闭'); Mode.Items.Add('开启');
  Mode.ItemIndex := Value+1;
end;

procedure InitializeWizard;
var
  DefaultMode: Integer;
begin
  RegQueryStringValue(HKCU64, ProductKey, 'InstallLocation', ExistingRoot);
  { DefaultDirName inherits registration; never overwrite an explicit native /DIR argument. }
  DefaultMode := 0;
  if ExistingRoot <> '' then DefaultMode := -1;
  DesktopValue := ReadChoice('DESKTOP', GetIniInt('Options','Desktop',1,0,1,ExistingRoot+'\config\install-proof.ini'));
  ProgramsValue := ReadChoice('STARTMENU', GetIniInt('Options','StartMenu',1,0,1,ExistingRoot+'\config\install-proof.ini'));
  AutoStartValue := ReadChoice('AUTOSTART', DefaultMode);
  ProtocolValue := ReadChoice('PROTOCOL', DefaultMode);
  OptionsPage := CreateCustomPage(wpSelectDir, '快捷方式与启动入口', '仅安装所选入口；网络权限在应用内按需配置。');
  DesktopOption := TNewCheckBox.Create(OptionsPage);
  DesktopOption.Parent := OptionsPage.Surface;
  DesktopOption.Caption := '创建桌面快捷方式';
  DesktopOption.SetBounds(0, 0, ScaleX(400), ScaleY(28));
  DesktopOption.Checked := DesktopValue = 1;
  ProgramsOption := TNewCheckBox.Create(OptionsPage);
  ProgramsOption.Parent := OptionsPage.Surface;
  ProgramsOption.Caption := '创建开始菜单快捷方式';
  ProgramsOption.SetBounds(0, ScaleY(36), ScaleX(400), ScaleY(28));
  ProgramsOption.Checked := ProgramsValue = 1;
  AddMode('登录 Windows 后启动', 84, AutoStartMode, AutoStartValue);
  AddMode('接收 banapig 链接', 128, ProtocolMode, ProtocolValue);
end;

function PrepareToInstall(var NeedsRestart: Boolean): String;
var
  Root, Owner: String;
  Found: TFindRec;
begin
  Result := '';
  Root := ExpandConstant('{app}');
  if (ExistingRoot <> '') and (CompareText(ExistingRoot, Root) <> 0) then begin
    Result := '已有安装在其他目录，请沿用原位置或先卸载。'; Exit;
  end;
  Owner := GetIniString('Banapig','Product','',ProofPath);
  if DirExists(Root) and FindFirst(Root+'\*',Found) then begin
    try
      repeat
        if (Found.Name <> '.') and (Found.Name <> '..') and (Owner <> ProductId) and (Owner <> LegacyId) then begin
          Result := '所选目录包含其他文件，请选择空目录。'; Exit;
        end;
      until not FindNext(Found);
    finally FindClose(Found); end;
  end;
  PrepareHelpers;
  if not RunHelper(ExpandConstant('{tmp}\bootstrap\BanapigUpdater.exe'), '--check-root '+Quoted(Root)) then Result := LastFailure;
end;

procedure RequireWrite(Success: Boolean);
begin
  if not Success then Fail('无法写入安装入口，请关闭占用文件的程序后重试。');
end;

function ShortcutRoot(Desktop: Boolean): String;
begin
#ifdef TestProduct
  Result := ExtractFileDir(ExpandConstant('{app}'))+'\shortcuts\';
  if Desktop then Result := Result+'Desktop' else Result := Result+'Programs';
#else
  if Desktop then Result := ExpandConstant('{userdesktop}') else Result := ExpandConstant('{userprograms}');
#endif
end;

procedure ApplyShortcut(Desktop: Boolean; Enabled: Integer);
var
  Root, Link: String;
begin
  Root := ShortcutRoot(Desktop); Link := Root+'\Banapig.lnk';
  if Enabled = 1 then begin
    RequireWrite(ForceDirectories(Root));
    CreateShellLink(Link, 'Banapig', ExpandConstant('{app}\Banapig.exe'), '', ExpandConstant('{app}'), ExpandConstant('{app}\Banapig.exe'), 0, SW_SHOWNORMAL);
  end else if FileExists(Link) then RequireWrite(DeleteFile(Link));
end;

procedure CurStepChanged(CurStep: TSetupStep);
var
  Root, UninstallExe, Legacy: String;
begin
  { ssPostInstall exceptions are non-fatal; all guarded work must precede native installation. }
  if CurStep <> ssInstall then Exit;
  Root := ExpandConstant('{app}');
  DesktopValue := Ord(DesktopOption.Checked); ProgramsValue := Ord(ProgramsOption.Checked);
  AutoStartValue := AutoStartMode.ItemIndex-1; ProtocolValue := ProtocolMode.ItemIndex-1;
  ExtractTemporaryFiles('{tmp}\payload\*');
  if not RunHelper(ExpandConstant('{tmp}\bootstrap\BanapigUpdater.exe'), '--stage-root '+Quoted(Root)+' '+Quoted(ExpandConstant('{tmp}\payload'))+' {#AppVersion} {#PayloadHash}') then Fail('版本校验或暂存未完成，请检查磁盘空间并重新运行安装程序。'+LastFailure);
  RequireWrite(CopyFile(ExpandConstant('{tmp}\bootstrap\Banapig.exe'), Root+'\Banapig.exe', False));
  RequireWrite(CopyFile(ExpandConstant('{tmp}\bootstrap\BanapigUpdater.exe'), Root+'\BanapigUpdater.exe', False));
  OldProof := GetIniString('Banapig','Product','',ProofPath);
  RequireWrite(SetIniString('Banapig','Product',ProductId,ProofPath)); ProofChanged := True;
  if not RunHelper(Root+'\Banapig.exe','--installer-options '+IntToStr(AutoStartValue)+' '+IntToStr(ProtocolValue)) then Fail('启动入口未能保存。若链接由其他程序管理，请关闭“接收 banapig 链接”选项后重试。'+LastFailure);
  ApplyShortcut(True, DesktopValue); ApplyShortcut(False, ProgramsValue);
  RequireWrite(SetIniString('Options','Desktop',IntToStr(DesktopValue),ProofPath));
  RequireWrite(SetIniString('Options','StartMenu',IntToStr(ProgramsValue),ProofPath));
  RequireWrite(SetIniString('Options','AutoStart',IntToStr(AutoStartValue),ProofPath));
  RequireWrite(SetIniString('Options','Protocol',IntToStr(ProtocolValue),ProofPath));
  UninstallExe := Root+'\config\uninstaller\unins000.exe';
  RequireWrite(RegWriteStringValue(HKCU64,ProductKey,'InstallLocation',Root));
  RequireWrite(RegWriteStringValue(HKCU64,UninstallKey,'DisplayName','Banapig{#ProductSuffix}'));
  RequireWrite(RegWriteStringValue(HKCU64,UninstallKey,'DisplayVersion','{#AppVersion}'));
  RequireWrite(RegWriteStringValue(HKCU64,UninstallKey,'Publisher','Banapig'));
  RequireWrite(RegWriteStringValue(HKCU64,UninstallKey,'InstallLocation',Root));
  RequireWrite(RegWriteStringValue(HKCU64,UninstallKey,'DisplayIcon',Root+'\Banapig.exe'));
  RequireWrite(RegWriteStringValue(HKCU64,UninstallKey,'UninstallString',Quoted(UninstallExe)));
  RequireWrite(RegWriteStringValue(HKCU64,UninstallKey,'QuietUninstallString',Quoted(UninstallExe)+' /VERYSILENT /SUPPRESSMSGBOXES /NORESTART'));
  RequireWrite(RegWriteDWordValue(HKCU64,UninstallKey,'NoModify',1));
  RequireWrite(RegWriteDWordValue(HKCU64,UninstallKey,'NoRepair',1));
  if (OldProof = LegacyId) and FileExists(Root+'\Uninstall.exe') then begin
    Legacy := Root+'\config\legacy-nsis'; RequireWrite(ForceDirectories(Legacy));
    RequireWrite(RenameFile(Root+'\Uninstall.exe',Legacy+'\Uninstall.exe'));
  end;
  InstallCommitted := True;
end;

procedure DeinitializeSetup;
begin
  if ProofChanged and not InstallCommitted and (OldProof <> '') then SetIniString('Banapig','Product',OldProof,ProofPath);
end;

function ChoiceSummary(Value: Integer): String;
begin
  case Value of
    0: Result := '关闭';
    1: Result := '开启';
  else Result := '保持原设置'; end;
end;

procedure CurPageChanged(CurPageID: Integer);
var
  InstallKind: String;
  RunBottom, RunTop: Integer;
begin
  if (CurPageID <> wpFinished) or not InstallCommitted then Exit;
  InstallKind := '已安装';
  if ExistingRoot <> '' then InstallKind := '已更新或修复';
  WizardForm.FinishedLabel.Caption := InstallKind+' Banapig {#AppVersion}'+#13#10+#13#10+
    '桌面快捷方式：'+ChoiceSummary(DesktopValue)+#13#10+
    '开始菜单入口：'+ChoiceSummary(ProgramsValue)+#13#10+
    '登录后启动：'+ChoiceSummary(AutoStartValue)+#13#10+
    'banapig 链接：'+ChoiceSummary(ProtocolValue);
  { Native FinishedLabel starts with a one-paragraph budget; reflow both siblings. }
  RunBottom := WizardForm.RunList.Top + WizardForm.RunList.Height;
  WizardForm.FinishedLabel.AdjustHeight;
  RunTop := WizardForm.FinishedLabel.Top + WizardForm.FinishedLabel.Height + ScaleY(12);
  WizardForm.RunList.SetBounds(WizardForm.RunList.Left, RunTop,
    WizardForm.RunList.Width, RunBottom - RunTop);
  { Repair offers launch without assuming permission to restart the application. }
  if WizardForm.RunList.Items.Count > 0 then
    WizardForm.RunList.Checked[0] := ExistingRoot = '';
end;

function MayLaunch: Boolean;
begin
  Result := InstallCommitted;
end;

function InitializeUninstall: Boolean;
begin
  Result := (GetIniString('Banapig','Product','',ProofPath) = ProductId) and
    not CheckForMutexes('Local\Banapig.Installer{#ProductSuffix}');
  if Result then CreateMutex('Local\Banapig.Installer{#ProductSuffix}');
  if not Result then begin
    Log('Uninstall rejected: proof mismatch or another maintenance operation');
    SuppressibleMsgBox('安装归属无法确认，或另一个维护操作正在进行。请等待操作结束，必要时重新运行同一安装程序修复后重试卸载。',mbError,MB_OK,IDOK);
  end;
end;

procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
var
  Root, Helper, RemoveData: String;
begin
  if CurUninstallStep <> usUninstall then Exit;
  Root := ExpandConstant('{app}');
  Helper := ExpandConstant('{tmp}\BanapigUpdater.exe');
  RequireWrite(CopyFile(Root+'\BanapigUpdater.exe', Helper, False));
  if not RunHelper(Helper,'--check-root '+Quoted(Root)) then Fail(LastFailure);
  RemoveData := ExpandConstant('{param:DELETE_DATA|0}');
  if (RemoveData <> '0') and (RemoveData <> '1') then Fail('DELETE_DATA 只能为 0 或 1。');
  if not UninstallSilent and (RemoveData = '0') then
    if MsgBox('是否同时删除已知应用数据？选择“否”保留配置、订阅和历史。备份及未知文件始终保留。',mbConfirmation,MB_YESNO or MB_DEFBUTTON2) = IDYES then RemoveData := '1';
  if RemoveData = '1' then
    if not RunHelper(Root+'\Banapig.exe','--installer-clear-data') then Fail('应用数据暂不能删除。请先在应用内完成网络恢复、移除权限服务并完全退出，再重试；也可选择保留数据卸载。');
  if not RunHelper(Root+'\Banapig.exe','--installer-options 0 0') then Fail('启动入口清理未完成，请在应用设置中处理登录启动和链接关联，完全退出后重试卸载。');
  RequireWrite(RenameFile(Root+'\Banapig.exe',Root+'\Banapig.exe.uninstall'));
  if not RunHelper(Helper,'--cleanup-root '+Quoted(Root)+' '+ProductId) then begin
    RenameFile(Root+'\Banapig.exe.uninstall',Root+'\Banapig.exe'); Fail('版本文件被占用或无法验证，卸载未完成。请关闭占用程序后重试；未知文件会保留。');
  end;
  RequireWrite(DeleteFile(Root+'\Banapig.exe.uninstall'));
  RequireWrite(DeleteFile(Root+'\BanapigUpdater.exe'));
  ApplyShortcut(True,0); ApplyShortcut(False,0);
  RegDeleteKeyIncludingSubkeys(HKCU64,UninstallKey); RegDeleteKeyIncludingSubkeys(HKCU64,ProductKey);
end;
