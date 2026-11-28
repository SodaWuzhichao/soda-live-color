#define ProductName "Soda直播调色"
#define ProductVersion "0.3.2"
// Reuse the original receipt and Inno uninstall log for in-place upgrades.
#define ManagementDirectory "赛夫调色插件"
#define LegacyDllHash "4E465B9854B9151FD8698CA89C02B727B84502BF33881BE853105C0027E67A11"
#define LegacyEffectHash "D9506F5850EAB067C0C900957C60DA048661A669BA5169230E4FD1383637DDC2"
#ifndef ColorDll
  #error Pass the Windows x64 seif-color.dll to ISCC with /DColorDll
#endif

[Setup]
AppId=Seif.StandaloneColor
AppName={#ProductName}
AppVersion={#ProductVersion}
AppPublisher=Soda
DefaultDirName={code:DefaultObsDirectory}
AppendDefaultDirName=no
UsePreviousAppDir=no
DisableProgramGroupPage=yes
DirExistsWarning=no
UninstallFilesDir={app}\{#ManagementDirectory}
CreateUninstallRegKey=no
PrivilegesRequired=admin
ArchitecturesAllowed=x64os
ArchitecturesInstallIn64BitMode=x64os
MinVersion=10.0
OutputBaseFilename=Soda-Live-Color-{#ProductVersion}-Setup
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
SetupIconFile=..\assets\branding\soda-live-color.ico
WizardSmallImageFile=..\assets\branding\soda-live-color.png

[Languages]
Name: "chinesesimplified"; MessagesFile: "compiler:Default.isl,languages\ChineseSimplified.isl"

[Tasks]
Name: "portable"; Description: "将 OBS 33 作为便携版安装（用于通过 --portable 启动的副本）"; Flags: unchecked; Check: CanChoosePortable

[Files]
Source: "{#ColorDll}"; DestDir: "{code:ModuleDirectory}"; Flags: ignoreversion
Source: "..\data\effects\color-grade.effect"; DestDir: "{code:EffectDirectory}"; Flags: ignoreversion
Source: "..\LICENSE"; DestDir: "{app}\{#ManagementDirectory}"; Flags: ignoreversion
Source: "..\THIRD_PARTY_NOTICES.md"; DestDir: "{app}\{#ManagementDirectory}"; Flags: ignoreversion
Source: "languages\LICENSE"; DestDir: "{app}\{#ManagementDirectory}"; DestName: "INNO-CHINESE-LICENSE.txt"; Flags: ignoreversion

[INI]
Filename: "{app}\{#ManagementDirectory}\installation.ini"; Section: "SeifColor"; Key: "ObsRoot"; String: "{app}"; Flags: uninsdeletesection
Filename: "{app}\{#ManagementDirectory}\installation.ini"; Section: "SeifColor"; Key: "Layout"; String: "{code:InstallLayout}"; Flags: uninsdeletesection
Filename: "{app}\{#ManagementDirectory}\installation.ini"; Section: "SeifColor"; Key: "DllSHA256"; String: "{code:InstalledDllHash}"; Flags: uninsdeletesection
Filename: "{app}\{#ManagementDirectory}\installation.ini"; Section: "SeifColor"; Key: "EffectSHA256"; String: "{code:InstalledEffectHash}"; Flags: uninsdeletesection
Filename: "{commonappdata}\obs-studio\plugins\seif-color\owner.ini"; Section: "SeifColor"; Key: "ObsRoot"; String: "{app}"; Flags: uninsdeletesection; Check: UsesSharedDirectory

[UninstallDelete]
Type: files; Name: "{app}\{#ManagementDirectory}\installation.ini"
Type: dirifempty; Name: "{app}\{#ManagementDirectory}"

[Registry]
Root: HKLM64; Subkey: "{code:InstanceKey}"; ValueType: string; ValueName: "DisplayName"; ValueData: "{#ProductName}"; Flags: uninsdeletekey
Root: HKLM64; Subkey: "{code:InstanceKey}"; ValueType: string; ValueName: "DisplayVersion"; ValueData: "{#ProductVersion}"
Root: HKLM64; Subkey: "{code:InstanceKey}"; ValueType: string; ValueName: "Publisher"; ValueData: "Soda"
Root: HKLM64; Subkey: "{code:InstanceKey}"; ValueType: string; ValueName: "InstallLocation"; ValueData: "{app}\{#ManagementDirectory}"
Root: HKLM64; Subkey: "{code:InstanceKey}"; ValueType: string; ValueName: "UninstallString"; ValueData: """{uninstallexe}"""
Root: HKLM64; Subkey: "{code:InstanceKey}"; ValueType: string; ValueName: "DisplayIcon"; ValueData: """{uninstallexe}"",0"
Root: HKLM64; Subkey: "{code:InstanceKey}"; ValueType: dword; ValueName: "NoModify"; ValueData: "1"

[Code]
var
  LegacyDllStaged, LegacyEffectStaged, InstallationCommitted, MigrateLegacy: Boolean;
  RemoveSharedOwner: Boolean;

function GetFileAttributes(const Path: String): Cardinal;
  external 'GetFileAttributesW@kernel32.dll stdcall';

function SafePath(Path: String): Boolean;
var
  Attr: Cardinal;
  Parent: String;
begin
  Result := False;
  while Path <> '' do begin
    Attr := GetFileAttributes(Path);
    if (Attr <> $FFFFFFFF) and ((Attr and $400) <> 0) then Exit;
    Parent := ExtractFileDir(Path);
    if Parent = Path then Break;
    Path := Parent;
  end;
  Result := True;
end;

function DefaultObsDirectory(Param: String): String;
var Candidate: String;
begin
  Result := ExpandConstant('{autopf}\obs-studio');
  if RegQueryStringValue(HKLM64, 'SOFTWARE\OBS Studio', '', Candidate) and
    FileExists(Candidate + '\bin\64bit\obs64.exe') then
    Result := Candidate;
end;

function InstanceKey(Param: String): String;
begin
  Result := 'Software\Microsoft\Windows\CurrentVersion\Uninstall\SeifColor_' +
    Copy(GetSHA256OfString(Lowercase(ExpandConstant('{app}'))), 1, 24);
end;

function LegacyDll(const Root: String): String;
begin
  Result := Root + '\obs-plugins\64bit\seif-color.dll';
end;

function LegacyEffect(const Root: String): String;
begin
  Result := Root + '\data\obs-plugins\seif-color\effects\color-grade.effect';
end;

function Receipt(const Root: String): String;
begin
  Result := Root + '\{#ManagementDirectory}\installation.ini';
end;

function HostMajor(const Root: String): Integer;
var
  Major, Minor, Patch, Build: Word;
begin
  Result := 0;
  if GetVersionComponents(Root + '\bin\64bit\obs64.exe', Major, Minor, Patch, Build) then
    Result := Major;
end;

function HasPortableMarker(const Root: String): Boolean;
begin
  Result := FileExists(Root + '\portable_mode.txt') or FileExists(Root + '\portable_mode') or
    FileExists(Root + '\obs_portable_mode.txt') or FileExists(Root + '\obs_portable_mode');
end;

function CanChoosePortable: Boolean;
begin
  Result := (HostMajor(WizardDirValue) = 33) and not HasPortableMarker(WizardDirValue);
end;

function InstallLayout(Param: String): String;
var Root: String;
begin
  Root := ExpandConstant('{app}');
  Result := 'legacy';
  if HostMajor(Root) = 33 then
    if HasPortableMarker(Root) or WizardIsTaskSelected('portable') then Result := 'portable'
    else Result := 'shared';
end;

function UsesSharedDirectory: Boolean;
begin
  Result := InstallLayout('') = 'shared';
end;

function SharedDirectory: String;
begin
  Result := ExpandConstant('{commonappdata}\obs-studio\plugins\seif-color');
end;

function PayloadDirectory(const Root, Layout: String): String;
begin
  if Layout = 'shared' then Result := SharedDirectory
  else Result := Root + '\plugins\seif-color';
end;

function ModuleDirectory(Param: String): String;
var Root, Layout: String;
begin
  Root := ExpandConstant('{app}');
  Layout := InstallLayout('');
  if Layout = 'legacy' then Result := ExtractFileDir(LegacyDll(Root))
  else Result := PayloadDirectory(Root, Layout);
end;

function EffectDirectory(Param: String): String;
var Root, Layout: String;
begin
  Root := ExpandConstant('{app}');
  Layout := InstallLayout('');
  if Layout = 'legacy' then Result := ExtractFileDir(LegacyEffect(Root))
  else Result := PayloadDirectory(Root, Layout) + '\data\effects';
end;

function InstalledDllHash(Param: String): String;
begin
  Result := GetSHA256OfFile(ModuleDirectory('') + '\seif-color.dll');
end;

function InstalledEffectHash(Param: String): String;
begin
  Result := GetSHA256OfFile(EffectDirectory('') + '\color-grade.effect');
end;

function OwnedPathsSafe(const Root, Layout: String): Boolean;
var Payload: String;
begin
  Result := SafePath(LegacyDll(Root)) and SafePath(LegacyEffect(Root)) and SafePath(Receipt(Root)) and
    SafePath(Root + '\{#ManagementDirectory}\LICENSE') and
    SafePath(Root + '\{#ManagementDirectory}\THIRD_PARTY_NOTICES.md') and
    SafePath(Root + '\{#ManagementDirectory}\INNO-CHINESE-LICENSE.txt');
  if Result and (Layout <> 'legacy') then begin
    Payload := PayloadDirectory(Root, Layout);
    Result := SafePath(Payload + '\seif-color.dll') and SafePath(Payload + '\data\effects\color-grade.effect') and
      SafePath(Payload + '\owner.ini');
  end;
end;

function PrepareToInstall(var NeedsRestart: Boolean): String;
var
  Root, Layout, PriorLayout, Payload, SharedOwner, DllHash, EffectHash: String;
  Major: Integer;
  KnownInstall, HasLegacyFiles: Boolean;
begin
  Root := ExpandConstant('{app}');
  Major := HostMajor(Root);
  Result := '请选择 Windows x64 版 OBS Studio 30–33 的安装根目录。';
  if (Major < 30) or (Major > 33) or
    not FileExists(Root + '\bin\64bit\obs.dll') or
    not FileExists(Root + '\bin\64bit\obs-frontend-api.dll') or
    ((Major < 33) and not DirExists(Root + '\obs-plugins\64bit')) then Exit;
  Layout := InstallLayout('');
  Result := '插件目标包含目录联接或符号链接，请选择实际的 OBS 安装目录。';
  if not OwnedPathsSafe(Root, Layout) then Exit;
  KnownInstall := CompareText(GetIniString('SeifColor', 'ObsRoot', '', Receipt(Root)), Root) = 0;
  HasLegacyFiles := FileExists(LegacyDll(Root)) or FileExists(LegacyEffect(Root));
  PriorLayout := GetIniString('SeifColor', 'Layout', 'legacy', Receipt(Root));
  Result := '已经存在同名调色插件文件或目录，请先卸载对应的调色插件。';
  if not KnownInstall and (HasLegacyFiles or DirExists(Root + '\{#ManagementDirectory}')) then Exit;
  if KnownInstall and (PriorLayout <> Layout) and (PriorLayout <> 'legacy') then Exit;
  if Layout <> 'legacy' then begin
    Payload := PayloadDirectory(Root, Layout);
    if (FileExists(Payload + '\seif-color.dll') or FileExists(Payload + '\data\effects\color-grade.effect')) and
      (not KnownInstall or (PriorLayout <> Layout)) then Exit;
    if Layout = 'shared' then begin
      SharedOwner := GetIniString('SeifColor', 'ObsRoot', '', Payload + '\owner.ini');
      if (SharedOwner <> '') and (CompareText(SharedOwner, Root) <> 0) then Exit;
      if FileExists(Payload + '\owner.ini') and (SharedOwner = '') then Exit;
    end;
  end;
  MigrateLegacy := (Layout <> 'legacy') and HasLegacyFiles;
  if MigrateLegacy then begin
    Result := '旧版调色文件与安装记录不符。请先用旧版卸载程序移除插件文件，再安装此版本。';
    DllHash := GetIniString('SeifColor', 'DllSHA256', '{#LegacyDllHash}', Receipt(Root));
    EffectHash := GetIniString('SeifColor', 'EffectSHA256', '{#LegacyEffectHash}', Receipt(Root));
    if not KnownInstall or (PriorLayout <> 'legacy') or
      (FileExists(LegacyDll(Root)) and (CompareText(GetSHA256OfFile(LegacyDll(Root)), DllHash) <> 0)) or
      (FileExists(LegacyEffect(Root)) and (CompareText(GetSHA256OfFile(LegacyEffect(Root)), EffectHash) <> 0)) then Exit;
    Result := '找到未完成的旧版迁移文件。请先恢复旧版安装再重试。';
    if FileExists(LegacyDll(Root) + '.seif-backup') or FileExists(LegacyEffect(Root) + '.seif-backup') then Exit;
  end;
  Result := '';
end;

procedure CurStepChanged(CurStep: TSetupStep);
var Root: String;
begin
  if CurStep = ssPostInstall then InstallationCommitted := True;
  if (CurStep <> ssInstall) or not MigrateLegacy then Exit;
  Root := ExpandConstant('{app}');
  if FileExists(LegacyDll(Root)) then begin
    LegacyDllStaged := RenameFile(LegacyDll(Root), LegacyDll(Root) + '.seif-backup');
    if not LegacyDllStaged then RaiseException('无法移动旧版调色 DLL。请关闭 OBS 后重试。');
  end;
  if FileExists(LegacyEffect(Root)) then begin
    LegacyEffectStaged := RenameFile(LegacyEffect(Root), LegacyEffect(Root) + '.seif-backup');
    if not LegacyEffectStaged then RaiseException('无法移动旧版调色资源。请关闭 OBS 后重试。');
  end;
end;

procedure FinishLegacyMigration(const OldFile: String);
var Backup: String;
begin
  Backup := OldFile + '.seif-backup';
  if InstallationCommitted then begin
    if not DeleteFile(Backup) then Log('Old file backup retained: ' + Backup);
  end else if not RenameFile(Backup, OldFile) then
    Log('Could not restore old file backup: ' + Backup);
end;

procedure DeinitializeSetup;
begin
  if LegacyDllStaged then FinishLegacyMigration(LegacyDll(ExpandConstant('{app}')));
  if LegacyEffectStaged then FinishLegacyMigration(LegacyEffect(ExpandConstant('{app}')));
end;

function InitializeUninstall(): Boolean;
var Root, Layout, SharedOwner: String;
begin
  Root := ExpandConstant('{app}');
  Layout := GetIniString('SeifColor', 'Layout', '', Receipt(Root));
  Result := ((Layout = 'legacy') or (Layout = 'portable') or (Layout = 'shared')) and
    OwnedPathsSafe(Root, Layout) and (CompareText(GetIniString('SeifColor', 'ObsRoot', '', Receipt(Root)), Root) = 0);
  if Result and (Layout = 'shared') then begin
    SharedOwner := GetIniString('SeifColor', 'ObsRoot', '', SharedDirectory + '\owner.ini');
    Result := CompareText(SharedOwner, Root) = 0;
    RemoveSharedOwner := Result;
  end;
  if not Result then
    SuppressibleMsgBox('插件目录或所属 OBS 安装发生变化，无法安全卸载。', mbError, MB_OK, IDOK);
end;

procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
begin
  if (CurUninstallStep = usPostUninstall) and RemoveSharedOwner then begin
    DeleteFile(SharedDirectory + '\owner.ini');
    RemoveDir(SharedDirectory);
  end;
end;
