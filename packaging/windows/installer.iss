; Rclone Explorer setup for Windows, built by the Update workflow with Inno Setup 6.
;   ISCC.exe /DMyVersion=5.4.2 /DSource=<folder with Rclone Explorer.exe> /O<out dir> installer.iss
; A page of the wizard asks who it is for: only me (the default: no
; administrator rights, into %LOCALAPPDATA%\Programs\Rclone Explorer, updated
; silently) or anyone who uses this computer (into C:\Program Files\Rclone
; Explorer, with an administrator prompt, also for updates). /CURRENTUSER or
; /ALLUSERS on the command line choose without asking. Without "Rclone Explorer.ini" the
; app runs in normal mode: settings live in the user profile, so updates never
; touch them; an uninstall by hand asks whether to delete them.

#ifndef MyVersion
  #error Pass /DMyVersion=x.y.z
#endif
#ifndef Source
  #error Pass /DSource=<folder>
#endif

[Setup]
AppId={{36FF6A8B-39E2-49C1-8A42-DE716F7CB67D}
AppName=Rclone Explorer
AppVersion={#MyVersion}
AppVerName=Rclone Explorer {#MyVersion}
AppPublisher=Jackpison
AppPublisherURL=https://jackpison.github.io/RcloneExplorer/
AppSupportURL=https://github.com/Jackpison/RcloneExplorer/issues
AppUpdatesURL=https://github.com/Jackpison/RcloneExplorer/releases
VersionInfoVersion={#MyVersion}
DefaultDirName={autopf}\Rclone Explorer
DefaultGroupName=Rclone Explorer
DisableProgramGroupPage=yes
PrivilegesRequired=lowest
; Only /ALLUSERS or /CURRENTUSER: Inno's own "for me / for all users" box
; appeared before the wizard and looked out of place, so the question is a
; page of the wizard instead (see [Code]). Inno would keep the earlier choice for
; an update only together with that box, so InitializeSetup does it.
PrivilegesRequiredOverridesAllowed=commandline
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0.17763
SetupIconFile=..\..\src\icon.ico
UninstallDisplayIcon={app}\Rclone Explorer.exe
UninstallDisplayName=Rclone Explorer
OutputBaseFilename=RcloneExplorer-{#MyVersion}-windows-x64-setup
Compression=lzma2/max
SolidCompression=yes
; Looks: follows Windows' light or dark mode; the gold logo in the corner,
; and a dark panel with it on the Welcome and Finish pages (pictures made by
; wizard\make_images.py, one per display scaling, Setup picks the best fit).
; No license page: the MIT license asks nothing of users (it is in docs\).
WizardStyle=modern dynamic
WizardImageFile=wizard\wizard-*.png
WizardImageBackColor=#0A0A0B
WizardSmallImageFile=wizard\small-*.png
WizardImageFileDynamicDark=wizard\wizard-*.png
WizardImageBackColorDynamicDark=#0A0A0B
WizardSmallImageFileDynamicDark=wizard\small-*.png
DisableWelcomePage=no
; Ready to Install only repeated the folder; the Tasks page now says Install
DisableReadyPage=yes
; an update closes the running app (the app quits by itself first)
CloseApplications=yes
RestartApplications=no

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Messages]
DiskSpaceMBLabel=Space required: [mb] MB
SelectTasksLabel2=Select the additional tasks you would like Setup to perform while installing [name], then click Install.

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked

[Files]
; everything from the portable folder except its ini (which would switch on
; portable mode)
Source: "{#Source}\*"; DestDir: "{app}"; Excludes: "Rclone Explorer.ini"; Flags: ignoreversion recursesubdirs createallsubdirs

[InstallDelete]
; runtime DLLs earlier versions shipped although nothing loads them
Type: files; Name: "{app}\concrt140.dll"
Type: files; Name: "{app}\vccorlib140.dll"
Type: files; Name: "{app}\vcruntime140_threads.dll"
Type: files; Name: "{app}\msvcp140_atomic_wait.dll"
Type: files; Name: "{app}\msvcp140_codecvt_ids.dll"
; up to 5.7.1: Windows has its own, which must be the one that is loaded
Type: files; Name: "{app}\icuuc.dll"

[Icons]
Name: "{autoprograms}\Rclone Explorer"; Filename: "{app}\Rclone Explorer.exe"
Name: "{autodesktop}\Rclone Explorer"; Filename: "{app}\Rclone Explorer.exe"; Tasks: desktopicon

[Run]
; also after a silent update from inside the app, so it comes back by itself
Filename: "{app}\Rclone Explorer.exe"; Description: "{cm:LaunchProgram,Rclone Explorer}"; Flags: nowait postinstall; Check: Launch

[Code]
// "/NOLAUNCH" on the command line: do not start the app afterwards (the
// release workflow's test install)
function Launch: Boolean;
begin
  Result := Pos('/NOLAUNCH', UpperCase(GetCmdTail)) = 0;
end;

const
  UninstKey = 'Software\Microsoft\Windows\CurrentVersion\Uninstall\{36FF6A8B-39E2-49C1-8A42-DE716F7CB67D}_is1';

var
  ScopePage: TInputOptionWizardPage;
  Relaunched: Boolean;
  DiskLabelText: String;
  ScopeNote: TNewStaticText;

function HasParam(const Name: String): Boolean;
begin
  Result := Pos(UpperCase(Name), UpperCase(GetCmdTail)) > 0;
end;

// Is the app installed for everyone (HKLM) or for this user (HKCU)? An entry
// whose folder was deleted by hand does not count.
function InstalledIn(const Root: Integer): Boolean;
var
  Folder: String;
begin
  Result := RegQueryStringValue(Root, UninstKey, 'InstallLocation', Folder) and
            FileExists(AddBackslash(Folder) + 'Rclone Explorer.exe');
end;

// "Install for: only me / anyone who uses this computer", a page of the
// wizard. Not shown for an update (it keeps the earlier choice), when
// /ALLUSERS or /CURRENTUSER is on the command line, or when silent.
function AskScope: Boolean;
begin
  Result := not HasParam('/ALLUSERS') and not HasParam('/CURRENTUSER') and
            not InstalledIn(HKCU) and not InstalledIn(HKLM);
end;

// When the copy for everyone was last installed: every install writes its
// uninstall information (unins000.dat) anew. Empty when there is none.
function InstallStamp: String;
var
  Folder: String;
  Found: TFindRec;
begin
  Result := '';
  if RegQueryStringValue(HKLM, UninstKey, 'InstallLocation', Folder) and
     FindFirst(AddBackslash(Folder) + 'unins*.dat', Found) then
  try
    repeat
      Result := Result + Found.Name + ' ' + IntToStr(Found.LastWriteTime.dwHighDateTime) + ' ' +
                IntToStr(Found.LastWriteTime.dwLowDateTime) + ';';
    until not FindNext(Found);
  finally
    FindClose(Found);
  end;
end;

// Starts this setup file again with these parameters and waits for it. Setup's
// own process may not open its file, so cmd starts it. With /ALLUSERS it asks
// Windows for administrator permission itself (the same prompt as "Run as
// administrator"). True when that installed something: the exit code can't tell,
// as it is also 0 when nobody answered the prompt.
function StartAgain(const Params: String): Boolean;
var
  Before: String;
  Code: Integer;
begin
  Before := InstallStamp;
  Exec(ExpandConstant('{cmd}'), '/c start "" /wait "' + ExpandConstant('{srcexe}') + '" ' + Params,
       '', SW_HIDE, ewWaitUntilTerminated, Code);
  Result := InstallStamp <> Before;
  Log(Format('The new setup ended (exit code %d)', [Code]));
  if not Result then
    Log('Installing for everyone did not go ahead');
end;

// An app that is installed for everyone is updated for everyone. Without this, a
// second copy was installed for this user only, and shortcuts kept opening the
// old one. Where that has happened, both copies are updated, as versions up to
// 6.0.1 start this setup without saying which one it is for; the app then asks
// which copy to keep.
function InitializeSetup: Boolean;
var
  Params, Param, Folder: String;
  I, Code: Integer;
  Both: Boolean;
begin
  Result := IsAdminInstallMode or HasParam('/ALLUSERS') or HasParam('/CURRENTUSER') or
            not InstalledIn(HKLM);
  if Result then
    Exit;
  Params := '/ALLUSERS';
  for I := 1 to ParamCount do
  begin
    Param := ParamStr(I);
    if Pos('/LOG=', UpperCase(Param)) = 1 then
      Param := Param + '.everyone.log'; // this setup still writes to its own
    Params := Params + ' "' + Param + '"';
  end;
  // both: first the one for everyone, unseen, then this setup goes on with this
  // user's (not when the app says that it is the one for everyone)
  Both := InstalledIn(HKCU) and not HasParam('/UPDATEEVERYONE');
  if Both then
    Params := Params + ' /SILENT /NOLAUNCH';
  Log('Installed for everyone: starting again with ' + Params);
  Result := Both; // this user's own copy needs no permission
  if StartAgain(Params) or Both then
    Exit;
  if not WizardSilent then
    MsgBox('Rclone Explorer was not updated. It is installed for everyone on this computer, ' +
           'so updating it needs administrator permission.', mbInformation, MB_OK)
  // "Update now" closed the app: bring it back as it was (/VERYSILENT: winget,
  // where nobody has closed it)
  else if not HasParam('/NOLAUNCH') and not HasParam('/VERYSILENT') and
          RegQueryStringValue(HKLM, UninstKey, 'InstallLocation', Folder) then
    Exec(AddBackslash(Folder) + 'Rclone Explorer.exe', '', '', SW_SHOWNORMAL, ewNoWait, Code);
end;

// one line under the choice, as other installers do
procedure UpdateScopeNote(Sender: TObject);
begin
  if ScopePage.Values[0] then
    ScopeNote.Caption := 'Fresh install for all users. (will prompt for admin credentials)'
  else
    ScopeNote.Caption := 'Fresh install for me only.';
end;

procedure InitializeWizard;
begin
  ScopePage := CreateInputOptionPage(wpWelcome,
    'Install for', 'Who should be able to use Rclone Explorer on this computer?',
    'Please select whether you wish to make this software available to all users or just yourself.',
    True, False);
  // index 0: everyone, 1: only me (the default), as in Windows' own wording
  ScopePage.Add('Anyone who uses this computer (all users)');
  ScopePage.Add('Only for me (' + GetUserNameString + ')');
  ScopePage.Values[1] := True;
  ScopeNote := TNewStaticText.Create(ScopePage);
  ScopeNote.Parent := ScopePage.Surface;
  ScopeNote.Left := 0;
  ScopeNote.Width := ScopePage.SurfaceWidth;
  ScopePage.CheckListBox.Height := ScaleY(52);
  ScopeNote.Top := ScopePage.CheckListBox.Top + ScopePage.CheckListBox.Height + ScaleY(16);
  ScopeNote.AutoSize := True;
  ScopePage.CheckListBox.OnClickCheck := @UpdateScopeNote;
  UpdateScopeNote(nil);
end;

function ShouldSkipPage(PageID: Integer): Boolean;
begin
  Result := False;
  if PageID = ScopePage.ID then
    Result := not AskScope
  else if PageID = wpWelcome then
    Result := HasParam('/SCOPECHOSEN'); // started again for everyone: seen already
end;

// Free space on the drive of the chosen folder, under Setup's own
// "At least ... MB of free disk space is required."
procedure UpdateDiskSpace(Sender: TObject);
var
  Free, Total: Int64;
  Drive: String;
begin
  Drive := ExtractFileDrive(WizardDirValue);
  if (Drive <> '') and GetSpaceOnDisk64(AddBackslash(Drive), Free, Total) then
    WizardForm.DiskSpaceLabel.Caption := DiskLabelText + #13#10 +
      Format('Space available: %.1f GB', [Free / 1073741824.0])
  else
    WizardForm.DiskSpaceLabel.Caption := DiskLabelText;
end;

procedure CurPageChanged(CurPageID: Integer);
begin
  // no Ready page: the Tasks page starts the install
  if CurPageID = wpSelectTasks then
    WizardForm.NextButton.Caption := SetupMessage(msgButtonInstall);
  if CurPageID = wpSelectDir then
  begin
    if DiskLabelText = '' then
    begin
      DiskLabelText := WizardForm.DiskSpaceLabel.Caption;
      WizardForm.DiskSpaceLabel.AutoSize := False;
      WizardForm.DiskSpaceLabel.Top := WizardForm.DiskSpaceLabel.Top - WizardForm.DiskSpaceLabel.Height;
      WizardForm.DiskSpaceLabel.Height := WizardForm.DiskSpaceLabel.Height * 2;
      WizardForm.DiskSpaceLabel.WordWrap := True;
      WizardForm.DirEdit.OnChange := @UpdateDiskSpace;
    end;
    UpdateDiskSpace(nil);
  end;
end;

// "Anyone who uses this computer" while running for this user only: start
// this setup again for everyone. When that did not go ahead, this wizard comes back.
function NextButtonClick(CurPageID: Integer): Boolean;
var
  Params: String;
begin
  Result := True;
  if (CurPageID = ScopePage.ID) and ScopePage.Values[0] and not IsAdminInstallMode then
  begin
    Result := False;
    Params := '/ALLUSERS /SCOPECHOSEN';
    if HasParam('/NOLAUNCH') then
      Params := Params + ' /NOLAUNCH';
    WizardForm.Hide;
    if StartAgain(Params) then
    begin
      Relaunched := True;
      // a hidden wizard ignores Close, and this setup would stay running
      // unseen (it held its own file and blocked signing out), so show it
      // again first; Relaunched skips the "Exit Setup?" question
      WizardForm.Show;
      WizardForm.Close;
    end
    else
    begin
      WizardForm.Show;
      MsgBox('Rclone Explorer was not installed for everyone. That needs administrator ' +
             'permission. Click Next to try again, or choose "Only for me".', mbInformation, MB_OK);
    end;
  end;
end;

procedure CancelButtonClick(CurPageID: Integer; var Cancel, Confirm: Boolean);
begin
  if Relaunched then
    Confirm := False;
end;

// Uninstalling by hand asks whether to also delete the app's own data: its
// settings (in the registry), saved tasks, mirrors, the rclone it downloaded
// and added remote logos. The names are still the old "rclone-browser" ones.
// rclone's own config (the remotes, in %APPDATA%\rclone) is never touched.
// A silent uninstall keeps everything, and so does removing one of two copies
// (for everyone and for this user): the other one uses the same settings.
procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
var
  StartCommand: String;
  OtherCopy: Boolean;
begin
  // "Start when I log in" (Settings): its entry goes with the app, also in a
  // silent uninstall, but only when it starts this copy
  if CurUninstallStep = usUninstall then
    if RegQueryStringValue(HKCU, 'Software\Microsoft\Windows\CurrentVersion\Run',
                           'RcloneExplorer', StartCommand) and
       (Pos(Lowercase(ExpandConstant('{app}\')), Lowercase(StartCommand)) > 0) then
      RegDeleteValue(HKCU, 'Software\Microsoft\Windows\CurrentVersion\Run', 'RcloneExplorer');

  if IsAdminInstallMode then
    OtherCopy := InstalledIn(HKCU)
  else
    OtherCopy := InstalledIn(HKLM);
  if (CurUninstallStep = usPostUninstall) and not UninstallSilent and not OtherCopy then
    if MsgBox('Also delete your Rclone Explorer settings, saved tasks and mirrors?' + #13#10#13#10 +
              'Your rclone remotes are kept either way.',
              mbConfirmation, MB_YESNO or MB_DEFBUTTON2) = IDYES then
    begin
      RegDeleteKeyIncludingSubkeys(HKCU, 'Software\rclone-browser\rclone-browser');
      RegDeleteKeyIfEmpty(HKCU, 'Software\rclone-browser');
      DelTree(ExpandConstant('{localappdata}\rclone-browser\rclone-browser'), True, True, True);
      RemoveDir(ExpandConstant('{localappdata}\rclone-browser'));
    end;
end;

[UninstallDelete]
; files an in-place update left behind
Type: files; Name: "{app}\*.old"
Type: files; Name: "{app}\update-leftovers.txt"
