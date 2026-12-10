; Inno Setup script for Mouse Polling Rate Tester (v1.1.0)
#define MyAppName "Mouse Polling Rate Tester"
#define MyAppVersion "1.1.0"
#define MyAppPublisher "Open Source Utility"
#define MyAppExeName "MousePollingTester.exe"

[Setup]
; Keep the exact same AppId across versions to enable seamless in-place upgrades
AppId={{8F3A9C21-4B7D-4E12-9A6F-2C8D5E103B44}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppPublisher={#MyAppPublisher}
DefaultDirName={localappdata}\Programs\MousePollingTester
DefaultGroupName={#MyAppName}
Uninstallable=yes
UninstallDisplayIcon={app}\{#MyAppExeName}
OutputDir=..\output
OutputBaseFilename=MousePollingTester_Setup_v{#MyAppVersion}
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
PrivilegesRequired=lowest
; Close running instance automatically during upgrade if needed
CloseApplications=yes

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "Create a &desktop shortcut"; GroupDescription: "Additional icons:"; Flags: unchecked

[Files]
; Note: If building directly from Visual Studio without copying to build\,
; change the Source path to: "..\x64\Release\{#MyAppExeName}"
Source: "..\build\{#MyAppExeName}"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{group}\{#MyAppName}"; Filename: "{app}\{#MyAppExeName}"
Name: "{group}\Uninstall {#MyAppName}"; Filename: "{uninstallexe}"
Name: "{autodesktop}\{#MyAppName}"; Filename: "{app}\{#MyAppExeName}"; Tasks: desktopicon

[Run]
Filename: "{app}\{#MyAppExeName}"; Description: "Launch {#MyAppName}"; Flags: nowait postinstall skipifsilent
