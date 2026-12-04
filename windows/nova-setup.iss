#define NovaVersion "0.2.0"

[Setup]
AppId={{F4A0BA7E-59B5-49F7-8438-9B30DE4720A7}
AppName=Nova
AppVersion={#NovaVersion}
DefaultDirName={localappdata}\Programs\Nova
DefaultGroupName=Nova
PrivilegesRequired=lowest
OutputDir=..\installer-output
OutputBaseFilename=Nova-Setup
Compression=lzma2
SolidCompression=yes
ChangesEnvironment=yes
ChangesAssociations=yes

[Tasks]
Name: "addpath"; Description: "Add Nova to your user PATH (open a new terminal afterward)"; Flags: unchecked
Name: "shortcut"; Description: "Create a Start menu shortcut to the Nova folder"
Name: "associate"; Description: "Add Nova to Open with for .nv files"; Flags: unchecked

[Files]
Source: "staging\nova.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "staging\nova-update.ps1"; DestDir: "{app}"; Flags: ignoreversion
Source: "staging\msys-*.dll"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{group}\Nova folder"; Filename: "{app}"; Tasks: shortcut

[Registry]
; Register in Open With; do not silently replace the user's default .nv app.
Root: HKCU; Subkey: "Software\Classes\.nv\OpenWithProgids"; ValueType: string; ValueName: "NovaLang.Script"; ValueData: ""; Flags: uninsdeletevalue; Tasks: associate
Root: HKCU; Subkey: "Software\Classes\NovaLang.Script"; ValueType: string; ValueData: "Nova source file"; Flags: uninsdeletekey; Tasks: associate
Root: HKCU; Subkey: "Software\Classes\NovaLang.Script\shell\open\command"; ValueType: string; ValueData: """{app}\nova.exe"" ""%1"""; Tasks: associate

[Code]
function HasPathEntry(Value, Entry: String): Boolean;
var P: Integer; Part: String;
begin
  Result := False;
  while Value <> '' do begin
    P := Pos(';', Value);
    if P = 0 then begin Part := Value; Value := ''; end
    else begin Part := Copy(Value, 1, P - 1); Delete(Value, 1, P); end;
    if CompareText(RemoveBackslashUnlessRoot(Trim(Part)), RemoveBackslashUnlessRoot(Entry)) = 0 then begin
      Result := True; Exit;
    end;
  end;
end;

procedure CurStepChanged(CurStep: TSetupStep);
var Existing, Target: String;
begin
  if (CurStep = ssPostInstall) and WizardIsTaskSelected('addpath') then begin
    Target := ExpandConstant('{app}');
    Existing := '';
    RegQueryStringValue(HKCU, 'Environment', 'Path', Existing);
    if not HasPathEntry(Existing, Target) then begin
      if (Existing <> '') and (Copy(Existing, Length(Existing), 1) <> ';') then Existing := Existing + ';';
      if not RegWriteExpandStringValue(HKCU, 'Environment', 'Path', Existing + Target) then
        MsgBox('Could not update your user PATH. Add this folder manually: ' + Target, mbError, MB_OK);
    end;
  end;
end;
