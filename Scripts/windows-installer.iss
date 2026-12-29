; Inno Setup 6. Build the project first, then compile this script.
[Setup]
AppId={{6C1C9C2E-3E0B-4C5B-9C53-4B50334343A1}
AppName=KP3 Control Center
AppVersion=1.0.0
DefaultDirName={autopf}\KP3 Control Center
DefaultGroupName=KP3 Control Center
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
OutputDir=..\build
OutputBaseFilename=KP3-Control-Center-Setup
LicenseFile=..\LICENSE
WizardStyle=modern

[Components]
Name: app;  Description: "Standalone application"; Types: full custom; Flags: fixed
Name: vst3; Description: "VST3 plug-in"; Types: full

[Files]
Source: "..\build\KP3Standalone_artefacts\Release\KP3 Control Center.exe"; DestDir: "{app}"; Components: app; Flags: ignoreversion
Source: "..\build\KP3Plugin_artefacts\Release\VST3\KP3 Control Center.vst3\*"; DestDir: "{commoncf64}\VST3\KP3 Control Center.vst3"; Components: vst3; Flags: ignoreversion recursesubdirs

[Icons]
Name: "{group}\KP3 Control Center"; Filename: "{app}\KP3 Control Center.exe"
