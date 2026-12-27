#define AppVersion "0.3.20"
#define AppKey "fdSnap.CurrentUser"
[Setup]
AppId={#AppKey}
AppName=fdSnap
AppPublisher=fdSnap
AppVersion={#AppVersion}
AppVerName=fdSnap {#AppVersion}
VersionInfoVersion={#AppVersion}.0
VersionInfoDescription=fdSnap 安装与升级
DefaultDirName={code:ChooseFolder}
UsePreviousAppDir=yes
UsePreviousTasks=no
DisableDirPage=no
DisableProgramGroupPage=yes
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
WizardStyle=modern
SetupMutex=Local\fdSnap.Setup
CloseApplications=no
RestartApplications=no
AlwaysRestart=no
RestartIfNeededByRun=no
AllowNetworkDrive=no
AllowUNCPath=no
AllowRootDirectory=no
UninstallDisplayIcon={app}\fdSnap.exe
SetupIconFile=..\assets\fdSnap.ico
Compression=lzma2
SolidCompression=yes
#ifdef Probe
OutputBaseFilename=fdSnap-probe
#else
OutputBaseFilename=fdSnap-{#AppVersion}-setup-x64
#endif
[Languages]
Name: "zh"; MessagesFile: "{#Translation}"
[Messages]
SelectDirDesc=选择 fdSnap 安装位置
SelectDirLabel3=升级会沿用原安装位置，保留快捷键、保存设置和标注偏好。
ConfirmUninstall=要卸载 %1 吗？%n%n将移除程序和快捷方式，保留个人设置、截图和录屏。
[Tasks]
Name: "desktop"; Description: "在桌面创建快捷方式"
Name: "startup"; Description: "登录 Windows 后自动启动，驻留托盘"; Flags: unchecked
[Files]
#include "payload.iss"
[Icons]
Name: "{userprograms}\fdSnap"; Filename: "{app}\fdSnap.exe"; WorkingDir: "{app}"
Name: "{userdesktop}\fdSnap"; Filename: "{app}\fdSnap.exe"; WorkingDir: "{app}"; Tasks: desktop
Name: "{userstartup}\fdSnap"; Filename: "{app}\fdSnap.exe"; Parameters: "--tray"; WorkingDir: "{app}"; Tasks: startup
[Run]
Filename: "{app}\fdSnap.exe"; Description: "打开 fdSnap"; Flags: nowait postinstall skipifsilent
[Code]
const
  UpgradeCode = '{DFC164C2-AC1C-46BC-8E8F-44E7067DD862}';
  UninstallKey = 'Software\Microsoft\Windows\CurrentVersion\Uninstall\{#AppKey}_is1';
  AppLock = 'Local\fdSnapPreview32';
  GuardLock = 'Local\fdSnap.Maintenance';
  UpdateMessage = $8061;
  MainExe = 'fdSnap.exe';
var
  OldDir, MsiId, DesktopLink, LoginLink, MenuLink: String;
  Saved, Backup: array[0..27] of String;
  SavedCount: Integer;
  AppliedTasks: Boolean;
  Guard: THandle;

function EnumMsi(Code: String; Flags, Index: Cardinal; Product: String): Cardinal;
  external 'MsiEnumRelatedProductsW@msi.dll stdcall';
procedure NotifyShellItem(Event, Flags: Cardinal; Path: String; Unused: Integer);
  external 'SHChangeNotify@shell32.dll stdcall';
procedure RefreshIcon(Path: String);
begin
  // SHCNE_UPDATEITEM, SHCNF_PATHW. Invalidate just our own icons after upgrades.
  if FileExists(Path) then NotifyShellItem($2000, $0005, Path, 0);
end;

function SendBounded(Window: HWND; Msg, WParam, LParam, Flags, Delay: Cardinal; var Reply: Cardinal): Integer;
  external 'SendMessageTimeoutW@user32.dll stdcall';
function WindowPID(Window: HWND; var Pid: Cardinal): Cardinal;
  external 'GetWindowThreadProcessId@user32.dll stdcall';
function OpenProcessForQuery(Access: Cardinal; Inherit: Boolean; Pid: Cardinal): THandle;
  external 'OpenProcess@kernel32.dll stdcall';
function ProcessFile(Process: THandle; Flags: Cardinal; Path: String; var Size: Cardinal): Boolean;
  external 'QueryFullProcessImageNameW@kernel32.dll stdcall';
function WindowVisible(Window: HWND): Boolean;
  external 'IsWindowVisible@user32.dll stdcall';
function NewGuard(Security: Integer; Owner: Boolean; Name: String): THandle;
  external 'CreateMutexW@kernel32.dll stdcall';
function CloseNative(H: THandle): Boolean;
  external 'CloseHandle@kernel32.dll stdcall';
function OpenNative(Path: String; Access, Share, Security, Creation, Flags, Template: Cardinal): THandle;
  external 'CreateFileW@kernel32.dll stdcall';
function Attr(Path: String): Cardinal;
  external 'GetFileAttributesW@kernel32.dll stdcall';

function SamePath(A,B: String): Boolean;
begin
  Result := (A <> '') and (B <> '') and (CompareText(RemoveBackslashUnlessRoot(A),RemoveBackslashUnlessRoot(B)) = 0);
end;

procedure LinkNames;
begin
  DesktopLink := ExpandConstant('{userdesktop}\fdSnap.lnk');
  LoginLink := ExpandConstant('{userstartup}\fdSnap.lnk');
  MenuLink := ExpandConstant('{userprograms}\fdSnap.lnk');
end;

function LinkTarget(Path: String): String;
var Shell, Link: Variant;
begin
  Result := '';
  if not FileExists(Path) then exit;
  try
    Shell := CreateOleObject('WScript.Shell');
    Link := Shell.CreateShortcut(Path);
    Result := Link.TargetPath;
  except
    Log('Cannot read shortcut');
  end;
end;

function LegacyBinary(Path: String): Boolean;
var Digest: String;
begin
  Result := False;
  if not FileExists(Path) then exit;
  try
    Digest := Uppercase(GetSHA256OfFile(Path));
    Result :=
      (Digest='09965E8ADE8084627E755CDE2A99803DB41F3005DD580765943A39AA6EDF695E') or
      (Digest='FC3BEBFD52BB1A8D8B3116AF727BC7F059335218C8C7D34C8317CCB0E8DD7918') or
      (Digest='6130A53AF2D9547E51DA414E71ED97AA22CC1D50F78F17EB24716668185C964C');
  except
    Log('Cannot validate earlier file');
  end;
end;

procedure CheckLegacy(Path: String);
begin
  if (OldDir='') and (CompareText(ExtractFileName(Path),MainExe)=0) and
    (Copy(Path,2,2)=':\') and LegacyBinary(Path) then OldDir:=ExtractFileDir(Path);
end;

function FindMsi(var Id: String): Cardinal;
var Buffer: String;
begin
  Id:='';
  SetLength(Buffer,39);
  Result:=EnumMsi(UpgradeCode,0,0,Buffer);
  if Result=0 then Id:=Copy(Buffer,1,38);
end;

function Discover: Boolean;
var Registered: String; Status: Cardinal;
begin
  LinkNames;
  Status:=FindMsi(MsiId);
  Result:=(Status=0) or (Status=259);
  OldDir:='';
  if RegQueryStringValue(HKCU,UninstallKey,'InstallLocation',Registered) then
    OldDir:=RemoveBackslashUnlessRoot(Registered);
  CheckLegacy(LinkTarget(LoginLink));
  CheckLegacy(LinkTarget(MenuLink));
  CheckLegacy(LinkTarget(DesktopLink));
  CheckLegacy(ExpandConstant('{localappdata}\Programs\fdSnap\fdSnap.exe'));
  CheckLegacy(ExpandConstant('{sd}\fdSnap\fdSnap.exe'));
  if OldDir='' then CheckLegacy('D:\fdSnap\fdSnap.exe');
end;

function ChooseFolder(Param: String): String;
begin
  Result:=OldDir;
  if Result='' then Result:=ExpandConstant('{localappdata}\Programs\fdSnap');
end;

function OwnLink(Path, Dir: String): Boolean;
begin
  Result:=SamePath(LinkTarget(Path),AddBackslash(Dir)+MainExe);
end;

function CheckFile(Path: String): String;
var Handle: THandle;
begin
  Result:='';
  if not FileExists(Path) and not DirExists(Path) then exit;
  if (Attr(Path) and ($400 or 1 or $10))<>0 then begin
    Result:='发现只读文件、链接或同名目录，请先检查。'+#13#10+Path;
    exit;
  end;
  Handle:=OpenNative(Path,$40010000,7,0,3,0,0);
  if Handle = THandle(-1) then
    Result:='文件正在使用或当前用户无法修改。请关闭占用它的程序，检查目录写入权限后重试。'+#13#10+Path
  else CloseNative(Handle);
end;

function Preflight(Dir: String): String;
var Parent, Temp: String; Handle: THandle;
begin
  Result:='';
  Parent:=Dir;
  while not DirExists(Parent) do begin
    if (Parent='') or (ExtractFileDir(Parent)=Parent) then begin Result:='安装目录不可用。'; exit; end;
    Parent:=ExtractFileDir(Parent);
  end;
  if ((Attr(Parent) and $400)<>0) or (DirExists(AddBackslash(Dir)+'assets') and
    ((Attr(AddBackslash(Dir)+'assets') and $400)<>0)) then begin
    Result:='请使用实际目录，避免通过目录链接写入其他位置。';exit;
  end;
  Temp:=AddBackslash(Parent)+'fdSnap-write-'+IntToStr(Random(1000000000))+'.tmp';
  Handle:=OpenNative(Temp,$40010000,0,0,1,$04000100,0);
  if Handle=THandle(-1) then begin
    Result:='当前用户无法在此位置创建和删除文件。请检查权限或选择用户程序目录。'+#13#10+Parent;exit;
  end;
  CloseNative(Handle);
  #include "preflight.iss"
end;

function IdleLegacyHost(H: HWND): Boolean;
var Pid, Size: Cardinal; Proc: THandle; Path: String; Capture: HWND;
begin
  Result:=False;
  if MsiId='' then exit;
  Capture:=FindWindowByClassName('fdSnapCapture');
  if (Capture<>0) and WindowVisible(Capture) then exit;
  if WindowPID(H,Pid)=0 then exit;
  Proc:=OpenProcessForQuery($1000,False,Pid);
  if Proc=0 then exit;
  try
    Size:=1024;SetLength(Path,Size);
    if not ProcessFile(Proc,0,Path,Size) then exit;
    SetLength(Path,Size);
    Result:=SamePath(Path,AddBackslash(OldDir)+MainExe) and LegacyBinary(Path);
  finally
    CloseNative(Proc);
  end;
end;

function FinishApp: String;
var H: HWND; Reply: Cardinal; I: Integer;
begin
  Result:='';
  if not CheckForMutexes(AppLock) then exit;
  Result:='请从系统托盘退出 fdSnap，再重试。关闭设置窗口会保留托盘进程。';
  H:=FindWindowByClassName('fdSnapPreviewHost');
  if (H=0) or (SendBounded(H,UpdateMessage,0,0,2,800,Reply)=0) then exit;
  if Reply=2 then begin Result:='请先结束截图、录屏或保存任务，再重试。';exit; end;
  if Reply=1 then begin
    if SuppressibleMsgBox('需要先退出 fdSnap。现在正常退出并继续吗？',mbConfirmation,MB_YESNO,IDNO)<>IDYES then exit;
    if SendBounded(H,UpdateMessage,1,0,2,800,Reply)=0 then exit;
  end else begin
    if not IdleLegacyHost(H) then exit;
    if SuppressibleMsgBox('旧版 fdSnap 正在运行。请先结束录制并保存工作。现在请求旧版正常退出并继续升级吗？',
        mbConfirmation,MB_YESNO,IDNO)<>IDYES then exit;
    if not IdleLegacyHost(H) then exit;
    if SendBounded(H,$0010,0,0,2,1000,Reply)=0 then exit;
  end;
  for I:=1 to 50 do begin
    if not CheckForMutexes(AppLock) then begin Result:='';exit;end;
    Sleep(100);
  end;
end;

procedure ReleaseGuard;
begin
  if Guard<>0 then begin CloseNative(Guard);Guard:=0;end;
end;

function LockAndCheck(Dir: String): String;
begin
  if CheckForMutexes(GuardLock) then begin Result:='另一项安装或卸载正在进行。';exit;end;
  Guard:=NewGuard(0,False,GuardLock);
  if Guard=0 then begin Result:='无法进入维护模式。请稍后重试。';exit;end;
  Result:=FinishApp;
  if Result='' then Result:=Preflight(Dir);
  if Result<>'' then ReleaseGuard;
end;

function NewerVersion(Dir: String): Boolean;
var Found, ThisBuild: Int64;
begin
  Result:=GetPackedVersion(AddBackslash(Dir)+MainExe,Found) and
    StrToVersion('{#AppVersion}.0',ThisBuild) and (ComparePackedVersion(Found,ThisBuild)>0);
end;

function CheckDest(Dir: String): String;
var Path, Pending: String;
begin
  Result:='';
  Path:=AddBackslash(Dir)+MainExe;
  if (OldDir<>'') and not SamePath(OldDir,Dir) then begin
    Result:='检测到已有安装，请在原目录升级，避免留下两份会争用快捷键的程序。'+#13#10+OldDir;exit;
  end;
  if NewerVersion(Dir) then begin Result:='已安装更新的 fdSnap。已停止降级。';exit; end;
  if (FileExists(Path) and not (SamePath(OldDir,Dir) or LegacyBinary(Path))) or
     DirExists(AddBackslash(Dir)+'native') then begin
    Result:='此处已有其他程序或源码，请选择单独的 fdSnap 目录。';exit;
  end;
  if RegQueryMultiStringValue(HKLM,'SYSTEM\CurrentControlSet\Control\Session Manager',
      'PendingFileRenameOperations',Pending) and
      (Pos(Uppercase(AddBackslash(Dir)),Uppercase(Pending))<>0) then
    Result:='Windows 仍有上次安装的文件替换任务。为防止新版被覆盖，请在原任务完成后重试。';
end;

function CheckLinks(Dir: String): String;
begin
  Result:='';
  if (FileExists(LoginLink) and not OwnLink(LoginLink,Dir)) or
     (FileExists(MenuLink) and not OwnLink(MenuLink,Dir)) or
     (FileExists(DesktopLink) and not OwnLink(DesktopLink,Dir)) then begin
    Result:='发现其他位置的同名快捷方式。为避免覆盖，请先核对 fdSnap 的桌面、开始菜单和启动项。';exit;
  end;
  Result:=CheckFile(LoginLink);
  if Result='' then Result:=CheckFile(MenuLink);
  if Result='' then Result:=CheckFile(DesktopLink);
end;

// MSI 0.2.x stored its backup files at the drive root. Keep verified
// legacy files on the same volume until the new installation succeeds.
procedure FinishStage(Commit: Boolean);
var I: Integer;
begin
  for I:=SavedCount-1 downto 0 do begin
    if Commit then begin
      if not DeleteFile(Backup[I]) then Log('Old file retained in place');
    end else if not FileExists(Saved[I]) then begin
      if not RenameFile(Backup[I],Saved[I]) then Log('Could not restore earlier file');
    end;
  end;
  SavedCount:=0;
end;

function StageFile(Path: String): Boolean;
var Target: String;
begin
  Result:=True;
  if not FileExists(Path) then exit;
  Result:=False;
  Target:=Path+'.fdSnap-prev-'+IntToStr(Random(1000000000));
  if (SavedCount>=28) or FileExists(Target) or (CheckFile(Path)<>'') then exit;
  if not RenameFile(Path,Target) then exit;
  Saved[SavedCount]:=Path;
  Backup[SavedCount]:=Target;
  SavedCount:=SavedCount+1;
  Result:=True;
end;

function StageKnown(Dir, FileName, Digests: String): Boolean;
var Path: String;
begin
  Path:=AddBackslash(Dir)+FileName;
  Result:=not FileExists(Path);
  if Result then exit;
  try
    if Pos(','+Uppercase(GetSHA256OfFile(Path))+',',','+Digests+',')>0 then Result:=StageFile(Path);
  except
    Result:=False;
  end;
end;

function StageLegacy(Dir: String): Boolean;
begin
  Result:=False;
  if not LegacyBinary(AddBackslash(Dir)+MainExe) then exit;
  #include "legacy-files.iss"
  Result:=True;
end;

function InitializeSetup: Boolean;
#ifdef Probe
var Report, Dir, Changed: String;
#endif
begin
  Result:=Discover;
#ifdef Probe
  Result:=True;
  Dir:=ExpandConstant('{src}\fixture');
  Report:='previous='+OldDir+#13#10+'msi='+MsiId+#13#10+
    'login='+IntToStr(Ord(OwnLink(LoginLink,OldDir)))+#13#10+
    'desktop='+IntToStr(Ord(OwnLink(DesktopLink,OldDir)))+#13#10+
    'legacy='+IntToStr(Ord(LegacyBinary(AddBackslash(Dir)+MainExe)))+#13#10+
    'writable='+IntToStr(Ord(Preflight(Dir)=''))+#13#10;
  Changed:=OldDir;OldDir:=Dir;
  Report:=Report+'mismatch='+IntToStr(Ord(CheckDest(Dir+'-other')<>''))+#13#10+
    'newer='+IntToStr(Ord(NewerVersion(ExpandConstant('{src}\future'))))+#13#10;
  OldDir:=Changed;
  if StageLegacy(Dir) then Report:=Report+'staged='+IntToStr(SavedCount)+#13#10
  else Report:=Report+'staged=blocked'+#13#10;
  FinishStage(False);
  Report:=Report+'restored='+IntToStr(Ord(LegacyBinary(AddBackslash(Dir)+MainExe)))+#13#10;
  SaveStringToFile(ExpandConstant('{src}\probe.txt'),Report,False);
  exit;
#else
  if not Result then MsgBox('无法确认旧版本状态，请稍后再试。',mbError,MB_OK);
  if Result and (OldDir<>'') and NewerVersion(OldDir) then begin
    MsgBox('已安装更新的 fdSnap，已取消降级。',mbError,MB_OK);Result:=False;
  end;
#endif
end;

procedure InitializeWizard;
begin
  if OldDir<>'' then begin
    WizardForm.DirEdit.Text:=OldDir;
    WizardForm.SelectDirLabel.Caption:='已找到旧版 fdSnap。本次在原位置升级，保留个人设置和已保存的文件。';
    WizardForm.DirEdit.ReadOnly:=True;
    WizardForm.DirBrowseButton.Enabled:=False;
  end;

end;

procedure SetExistingTasks;
begin
  if AppliedTasks or (OldDir='') then exit;
  if WizardForm.TasksList.Items.Count<2 then exit;
    if OwnLink(DesktopLink,OldDir) then WizardSelectTasks('desktop') else WizardSelectTasks('!desktop');
    if OwnLink(LoginLink,OldDir) then WizardSelectTasks('startup') else WizardSelectTasks('!startup');
  AppliedTasks:=True;
end;
procedure CurPageChanged(PageId: Integer);
begin
  if PageId=wpSelectTasks then SetExistingTasks;
end;
function NextButtonClick(PageId: Integer): Boolean;
var Error: String;
begin
  Result:=True;
  if PageId<>wpSelectDir then exit;
  Error:=CheckDest(WizardDirValue);
  if Error='' then Error:=CheckLinks(WizardDirValue);
  if Error<>'' then begin MsgBox(Error,mbError,MB_OK);Result:=False;end;
end;

function MigrateMsi: String;
var Code: Integer; Previous, Remaining: String;
begin
  Result:='';
  if MsiId='' then exit;
  Result:='旧版 Windows Installer 安装尚未移除，未写入新文件。请检查 %LOCALAPPDATA% 下的 fdSnap-msi.log。';
  if (MsiId<>'{EA67DBA0-417A-423C-962C-88FAF6665E8C}') and
     (MsiId<>'{F3F364FE-977C-47B5-ADD6-69D32C99D624}') and
     (MsiId<>'{68295253-B749-4060-B7B0-422C331C5461}') then exit;
  if SuppressibleMsgBox('检测到旧版 MSI。继续时将先通过 Windows 卸载旧程序，再安装新版本。个人偏好、截图和录屏会保留。是否继续？',
    mbConfirmation,MB_YESNO,IDNO)<>IDYES then exit;
  if not StageLegacy(WizardDirValue) then begin
    Result:='旧文件被修改或仍在使用。已停止迁移，未请求卸载。请检查安装目录。';exit;
  end;
  if not StageFile(LoginLink) or not StageFile(MenuLink) or not StageFile(DesktopLink) then begin
    Result:='快捷方式仍在使用，请关闭相关程序再试。';exit;
  end;
  Previous:=MsiId;
  if not Exec(ExpandConstant('{sys}\msiexec.exe'),'/x '+Previous+' /qn /norestart /Lwe "'+
      ExpandConstant('{localappdata}\fdSnap-msi.log')+'"','',SW_HIDE,ewWaitUntilTerminated,Code) then exit;
  if (Code=3010) or (Code=1641) then begin
    Result:='旧 MSI 有待完成的文件操作。已中止升级，请在 Windows 完成清理后再运行此安装包。';exit;
  end;
  if ((Code<>0) and (Code<>1605)) or (FindMsi(Remaining)<>259) then begin
    Result:=Result+'  Windows 错误 '+IntToStr(Code);exit;
  end;
  MsiId:='';Result:='';
end;

function PrepareToInstall(var NeedsRestart: Boolean): String;
var Dir: String;
begin
  SetExistingTasks;
#ifdef Probe
  Result:='Probe mode is read-only';
  SaveStringToFile(ExpandConstant('{src}\probe.txt'),'wizard='+WizardDirValue+#13#10+
      'tasks='+WizardSelectedTasks(False)+#13#10,True);
  #include "checksums.iss"
  SaveStringToFile(ExpandConstant('{src}\probe.txt'),'verified=22'+#13#10,True);
  Abort;
#else
  Dir:=WizardDirValue;
  Result:=CheckDest(Dir);
  if Result='' then Result:=LockAndCheck(Dir);
  if Result='' then Result:=CheckLinks(Dir);
  if Result='' then Result:=MigrateMsi;
  if Result='' then Result:=CheckDest(Dir);
  if Result<>'' then begin FinishStage(False);ReleaseGuard;end;
#endif
end;

procedure CurStepChanged(Step: TSetupStep);
begin
#ifdef Probe
  Abort;
#else
  if Step=ssPostInstall then begin
    FinishStage(True);
    if not WizardIsTaskSelected('startup') and OwnLink(LoginLink,ExpandConstant('{app}')) then DeleteFile(LoginLink);
    if not WizardIsTaskSelected('desktop') and OwnLink(DesktopLink,ExpandConstant('{app}')) then DeleteFile(DesktopLink);
    RefreshIcon(ExpandConstant('{app}\fdSnap.exe'));
    RefreshIcon(MenuLink);
    RefreshIcon(DesktopLink);
    RefreshIcon(LoginLink);
    ReleaseGuard;
  end;
#endif
end;
procedure DeinitializeSetup;
begin
  FinishStage(False);ReleaseGuard;
end;

function InitializeUninstall: Boolean;
var Error, Dir: String;
begin
  LinkNames;Dir:=ExpandConstant('{app}');
  Error:=LockAndCheck(Dir);
  if Error='' then Error:=CheckLinks(Dir);
  Result:=Error='';
  if not Result then begin
    ReleaseGuard;SuppressibleMsgBox(Error,mbError,MB_OK,IDOK);
  end;
end;
procedure CurUninstallStepChanged(Step: TUninstallStep);
begin
  if (Step=usUninstall) and OwnLink(LoginLink,ExpandConstant('{app}')) then DeleteFile(LoginLink);
end;
procedure DeinitializeUninstall;
begin
  ReleaseGuard;
end;
