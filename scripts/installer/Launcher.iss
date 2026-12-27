; SPDX-License-Identifier: Apache-2.0
; The Setup program, for Inno Setup 6.4 or later. scripts\Build-Release.ps1 gives it AppVersion, Program and Output.
; It installs for one user and needs no administrator. The player's saves are the game's and are never touched.

#define Name "Gardendless Launcher"

[Setup]
; This number ties all versions together. It must never change.
AppId={{6C1C5A52-4E0B-4B7E-9C0E-2D8D6B0F3A71}
AppName={#Name}
AppVersion={#AppVersion}
AppVerName={#Name} {#AppVersion}
AppPublisher=Dumb Kid
AppPublisherURL=https://github.com/VinsmokeSomya/Gardendless-Launcher
VersionInfoVersion={#AppVersion}
VersionInfoDescription={#Name} Setup
DefaultDirName={localappdata}\Programs\{#Name}
DisableProgramGroupPage=yes
DisableReadyPage=yes
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0.17763
OutputDir={#Output}
OutputBaseFilename=Gardendless-Launcher-{#AppVersion}-Setup
SetupIconFile={#Icon}
UninstallDisplayIcon={app}\{#Name}.exe
UninstallDisplayName={#Name}
WizardStyle=modern
Compression=lzma2/max
SolidCompression=yes
CloseApplications=no
ShowLanguageDialog=no

[Files]
Source: "{#Program}"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\..\LICENSE"; DestDir: "{app}"; DestName: "LICENSE.txt"; Flags: ignoreversion
Source: "..\..\NOTICE"; DestDir: "{app}"; DestName: "NOTICE.txt"; Flags: ignoreversion

[Tasks]
Name: desktop; Description: "Create a &Desktop Shortcut"

[Icons]
Name: "{autoprograms}\{#Name}"; Filename: "{app}\{#Name}.exe"
Name: "{autodesktop}\{#Name}"; Filename: "{app}\{#Name}.exe"; Tasks: desktop

[Run]
Filename: "{app}\{#Name}.exe"; Description: "&Open the Launcher"; Flags: nowait postinstall skipifsilent
Filename: "{app}\{#Name}.exe"; Parameters: "--launcher"; Flags: nowait; Check: OpenAgain

[Messages]
SetupWindowTitle=Setup - %1
UninstallAppFullTitle=Uninstall - %1
ButtonNext=&Next
ButtonInstall=&Install
ButtonBack=&Back
ButtonCancel=Cancel
ButtonFinish=&Finish
ButtonBrowse=&Browse...
ButtonWizardBrowse=B&rowse...
ButtonNewFolder=&Make New Folder
WizardSelectDir=Choose the Folder
SelectDirDesc=Where Should the Launcher Be Installed?
SelectDirLabel3=Setup Will Install [name] into This Folder. The Game Has a Folder of Its Own.
SelectDirBrowseLabel=To Continue, Click Next. To Choose Another Folder, Click Browse.
DiskSpaceMBLabel=At Least [mb] MB of Free Space Is Needed.
DiskSpaceGBLabel=At Least [gb] GB of Free Space Is Needed.
BrowseDialogTitle=Choose a Folder
BrowseDialogLabel=Choose a Folder in the List, Then Click OK.
DirExistsTitle=The Folder Exists
DirExists=This Folder Exists Already:%n%n%1%n%nInstall into It Anyway?
WizardSelectTasks=Shortcuts
SelectTasksDesc=What Else Should Be Done?
SelectTasksLabel2=Choose What Setup Should Do While Installing [name], Then Click Next.
WizardInstalling=Installing
InstallingLabel=Please Wait While [name] Is Installed.
StatusExtractFiles=Copying the Files...
StatusCreateIcons=Creating the Shortcuts...
StatusCreateRegistryEntries=Telling Windows...
StatusSavingUninstall=Saving How to Uninstall It...
StatusRunProgram=Finishing...
FinishedHeadingLabel=[name] Is Installed
FinishedLabelNoIcons=Start It from the Start Menu or the Desktop.
FinishedLabel=Start It from the Start Menu or the Desktop. It Finds the Game, or Gets It from Its Makers.
ClickFinish=Click Finish to Close Setup.
ExitSetupTitle=Leave Setup
ExitSetupMessage=The Launcher Is Not Installed Yet.%n%nLeave Setup Now?
ConfirmUninstall=Uninstall %1?%n%nThe Game and Your Save Stay as They Are.
UninstallStatusLabel=Please Wait While %1 Is Removed.
WizardUninstalling=Uninstalling
StatusUninstalling=Uninstalling %1...
UninstalledAll=%1 Is Removed.
UninstalledMost=%1 Is Removed. Some Files Could Not Be Deleted; You Can Delete Them Yourself.

[Code]
function OpenAgain: Boolean;
begin
  Result := WizardSilent and (Pos('/OPENLAUNCHER', Uppercase(GetCmdTail)) > 0);
end;

{ An update begins while the old launcher is still closing. While the game runs, the launcher runs too, and ending it would end the game. }
function LauncherIsGone(Seconds: Integer): Boolean;
var
  I: Integer;
begin
  for I := 1 to Seconds * 5 do begin
    if not CheckForMutexes('GardendlessLauncherIsOpen') then begin
      Result := True;
      Exit;
    end;
    Sleep(200);
  end;
  Result := False;
end;

function InitializeSetup: Boolean;
begin
  Result := LauncherIsGone(10);
  while not Result do begin
    if WizardSilent then Exit;
    if MsgBox('Close the Game and the Launcher First, Then Click Retry.', mbInformation, MB_RETRYCANCEL) <> IDRETRY then Exit;
    Result := LauncherIsGone(1);
  end;
end;

function InitializeUninstall: Boolean;
begin
  Result := LauncherIsGone(1);
  if not Result and not UninstallSilent then MsgBox('Close the Game and the Launcher First.', mbInformation, MB_OK);
end;

{ The launcher's own things: its settings and the old copies of the save. Whoever uninstalls silently keeps them. }
procedure CurUninstallStepChanged(Step: TUninstallStep);
var
  Folder: String;
begin
  if Step <> usPostUninstall then Exit;
  DelTree(ExpandConstant('{localappdata}\Gardendless Launcher'), True, True, True);
  Folder := ExpandConstant('{userappdata}\Gardendless Launcher');
  if DirExists(Folder) and not UninstallSilent then
    if MsgBox('Delete Your Own Levels, the Old Copies of Your Save and the Launcher''s Settings Too?' + #13#10#13#10 + 'The Save That You Play with Stays in Any Case.', mbConfirmation, MB_YESNO or MB_DEFBUTTON2) = IDYES then
      DelTree(Folder, True, True, True);
end;
