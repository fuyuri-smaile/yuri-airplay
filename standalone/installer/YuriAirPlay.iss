; Setup for Yuri AirPlay (Inno Setup 6).
; Build with build-installer.bat, which builds the program first.

#ifndef AppVersion
  #define AppVersion "1.0.0"
#endif
#define AppName "Yuri AirPlay"
#define AppExe "YuriAirPlay.exe"
#define SourceDir "..\dist\YuriAirPlay"

[Setup]
; Never change AppId: Windows uses it to find the installed copy to update.
AppId={{6F0B7C64-3B7E-4E0A-9C1C-2B6A8E5D4F21}
AppName={#AppName}
AppVersion={#AppVersion}
AppVerName={#AppName} {#AppVersion}
AppPublisher={#AppName}
VersionInfoVersion={#AppVersion}
VersionInfoDescription={#AppName} Setup
DefaultDirName={autopf}\{#AppName}
DefaultGroupName={#AppName}
DisableProgramGroupPage=yes
UninstallDisplayName={#AppName}
UninstallDisplayIcon={app}\{#AppExe}
OutputDir=..\dist
OutputBaseFilename=YuriAirPlay-Setup-{#AppVersion}
SetupIconFile=..\src\app.ico
WizardStyle=modern
WizardImageFile=wizard-1x.bmp,wizard-2x.bmp
WizardSmallImageFile=wizard-small-1x.bmp,wizard-small-2x.bmp
Compression=lzma2/max
SolidCompression=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
; Installing for all users lets setup open the firewall for AirPlay.
; (/CURRENTUSER on the command line installs without admin rights.)
PrivilegesRequired=admin
PrivilegesRequiredOverridesAllowed=commandline
; Close a running copy before replacing its files
AppMutex=Local\YuriAirPlay.SingleInstance,Local\AirPlayReceiver.SingleInstance
CloseApplications=yes
; /PORTABLE=1 (in-app update of an unzipped copy) only replaces the files
Uninstallable=not IsPortable
CreateUninstallRegKey=not IsPortable
ShowLanguageDialog=yes
DisableWelcomePage=no

[Languages]
Name: "thai"; MessagesFile: "compiler:Languages\Thai.isl"
Name: "english"; MessagesFile: "compiler:Default.isl"

[CustomMessages]
english.DesktopIcon=Create a desktop shortcut
english.Shortcuts=Shortcuts:
english.Launch=Open Yuri AirPlay now
english.GetBonjour=Download Apple Bonjour (required, not installed yet)
english.Firewall=Allowing Yuri AirPlay through Windows Firewall...
english.BonjourMissing=Apple Bonjour is not installed on this PC.%n%nYuri AirPlay needs it so that iPhone, iPad and Mac can find this PC. After setup, install "Bonjour Print Services for Windows" from Apple (setup can open the download page for you).
thai.DesktopIcon=สร้างไอคอนบนเดสก์ท็อป
thai.Shortcuts=ทางลัด:
thai.Launch=เปิด Yuri AirPlay เลย
thai.GetBonjour=ดาวน์โหลด Apple Bonjour (จำเป็น ยังไม่ได้ติดตั้ง)
thai.Firewall=กำลังอนุญาต Yuri AirPlay ผ่านไฟร์วอลล์ของ Windows...
thai.BonjourMissing=เครื่องนี้ยังไม่ได้ติดตั้ง Apple Bonjour%n%nYuri AirPlay ต้องใช้ Bonjour เพื่อให้ iPhone, iPad และ Mac มองเห็นคอมพิวเตอร์เครื่องนี้ หลังติดตั้งเสร็จ ให้ติดตั้ง "Bonjour Print Services for Windows" ของ Apple (ตัวติดตั้งจะเปิดหน้าดาวน์โหลดให้)

[Tasks]
Name: "desktopicon"; Description: "{cm:DesktopIcon}"; GroupDescription: "{cm:Shortcuts}"

[InstallDelete]
; Left over from versions named "AirPlay Receiver"
Type: files; Name: "{app}\AirPlayReceiver.exe"
Type: files; Name: "{autoprograms}\AirPlay Receiver.lnk"; Check: not IsPortable
Type: files; Name: "{autodesktop}\AirPlay Receiver.lnk"; Check: not IsPortable

[Files]
Source: "{#SourceDir}\{#AppExe}"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#SourceDir}\*.dll"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#SourceDir}\README.txt"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#SourceDir}\LICENSE.txt"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#SourceDir}\Allow-Firewall.bat"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{autoprograms}\{#AppName}"; Filename: "{app}\{#AppExe}"; Check: not IsPortable
Name: "{autodesktop}\{#AppName}"; Filename: "{app}\{#AppExe}"; Tasks: desktopicon; Check: not IsPortable

[Run]
; Firewall: drop old rules for this program (including "Block" rules from a
; dismissed prompt), then allow it on private and domain networks.
Filename: "{sys}\WindowsPowerShell\v1.0\powershell.exe"; \
  Parameters: "-NoProfile -ExecutionPolicy Bypass -Command ""Get-NetFirewallApplicationFilter -Program '{app}\{#AppExe}' -ErrorAction SilentlyContinue | Get-NetFirewallRule | Remove-NetFirewallRule"""; \
  StatusMsg: "{cm:Firewall}"; Flags: runhidden waituntilterminated; Check: IsAdminInstallMode
Filename: "{sys}\netsh.exe"; \
  Parameters: "advfirewall firewall delete rule name=""AirPlay Receiver"""; \
  Flags: runhidden waituntilterminated; Check: IsAdminInstallMode
Filename: "{sys}\netsh.exe"; \
  Parameters: "advfirewall firewall add rule name=""{#AppName}"" dir=in action=allow program=""{app}\{#AppExe}"" enable=yes profile=private,domain"; \
  StatusMsg: "{cm:Firewall}"; Flags: runhidden waituntilterminated; Check: IsAdminInstallMode

Filename: "https://support.apple.com/kb/DL999"; Description: "{cm:GetBonjour}"; \
  Flags: postinstall shellexec skipifsilent; Check: not BonjourInstalled
Filename: "{app}\{#AppExe}"; Description: "{cm:Launch}"; \
  Flags: postinstall nowait skipifsilent
; In-app update: open the new version again, without setup's admin rights
Filename: "{app}\{#AppExe}"; Flags: nowait runasoriginaluser; Check: IsUpdate

[UninstallRun]
Filename: "{sys}\netsh.exe"; \
  Parameters: "advfirewall firewall delete rule name=""{#AppName}"" program=""{app}\{#AppExe}"""; \
  Flags: runhidden; RunOnceId: "DelFirewallRule"; Check: IsAdminInstallMode

[Code]
{ In-app update (src/updater.c) runs setup with /UPDATE=1. The program stays
  open until setup really runs - the UAC prompt may be declined - so setup
  creates the UpdateReady mutex and waits for the program to exit. }
var
  AppClosed, Finished: Boolean;

function IsUpdate: Boolean;
begin
  Result := ExpandConstant('{param:UPDATE|0}') = '1';
end;

function IsPortable: Boolean;
begin
  Result := ExpandConstant('{param:PORTABLE|0}') = '1';
end;

function InitializeSetup: Boolean;
var
  I: Integer;
begin
  Result := True;
  if IsUpdate then begin
    CreateMutex('Local\YuriAirPlay.UpdateReady');
    for I := 1 to 200 do begin
      if not CheckForMutexes('Local\YuriAirPlay.SingleInstance') then begin
        AppClosed := True;
        Break;
      end;
      Sleep(100);
    end;
    Result := AppClosed;
  end;
end;

procedure CurStepChanged(CurStep: TSetupStep);
begin
  if CurStep = ssPostInstall then
    Finished := True;
end;

procedure DeinitializeSetup;
var
  Dir: String;
  Code: Integer;
begin
  { The update failed and was rolled back: open the old version again }
  Dir := ExpandConstant('{param:DIR|}');
  if AppClosed and not Finished and (Dir <> '') then
    ExecAsOriginalUser(AddBackslash(Dir) + '{#AppExe}', '', '', SW_SHOWNORMAL,
      ewNoWait, Code);
end;

function BonjourInstalled: Boolean;
begin
  { The Bonjour service is what the program talks to }
  Result := RegKeyExists(HKLM, 'SYSTEM\CurrentControlSet\Services\Bonjour Service');
end;

procedure CurPageChanged(CurPageID: Integer);
begin
  if (CurPageID = wpReady) and not BonjourInstalled and not WizardSilent then
    MsgBox(CustomMessage('BonjourMissing'), mbInformation, MB_OK);
end;
