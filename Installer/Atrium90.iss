; Inno Setup script. Run after the Release build: ISCC Installer\Atrium90.iss
#define Version "1.1.0"
#define Build "..\build\Atrium90Plugin_artefacts\Release"

[Setup]
AppId={{C7EF7769-2290-46D4-A08A-F5810812C4E9}
AppName=Atrium 90
AppVersion={#Version}
AppPublisher=Atrium Audio
DefaultDirName={autopf}\Atrium 90
DefaultGroupName=Atrium 90
DisableProgramGroupPage=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
Compression=lzma2
SolidCompression=yes
OutputDir=..\build\installer
OutputBaseFilename=Atrium90-Setup-{#Version}
WizardStyle=modern

[Components]
Name: "vst3"; Description: "VST3"; Types: full compact custom; Flags: fixed
Name: "app"; Description: "Standalone"; Types: full

[Files]
Source: "{#Build}\VST3\Atrium 90.vst3\*"; DestDir: "{commoncf64}\VST3\Atrium 90.vst3"; Components: vst3; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#Build}\Standalone\Atrium 90.exe"; DestDir: "{app}"; Components: app; Flags: ignoreversion

[Icons]
Name: "{group}\Atrium 90"; Filename: "{app}\Atrium 90.exe"; Components: app
