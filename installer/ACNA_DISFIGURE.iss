#define MyAppName "ACNA DISFIGURE"
#define MyAppVersion "0.8.1"
#define MyAppPublisher "ACNA Audio"
#define MyAppURL "https://acna.audio"

[Setup]
WizardImageFile=..\Assets\acna-wizard.bmp
WizardSmallImageFile=..\Assets\acna-wizard-small.bmp
SetupIconFile=..\Assets\acna-audio.ico
AppId={{7C4E1A52-9F3B-4D8E-B1A7-2E5C6D9F0A31}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppPublisher={#MyAppPublisher}
AppPublisherURL={#MyAppURL}
DefaultDirName={autopf}\ACNA Audio\ACNA DISFIGURE
DefaultGroupName={#MyAppName}
DisableProgramGroupPage=yes
OutputDir=..\dist
OutputBaseFilename=ACNA_DISFIGURE_{#MyAppVersion}_Setup
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
ArchitecturesInstallIn64BitMode=x64compatible
ArchitecturesAllowed=x64compatible

[Files]
Source: "..\build\ACNA_DISFIGURE_artefacts\Release\VST3\ACNA DISFIGURE.vst3\*"; DestDir: "{commoncf}\VST3\ACNA DISFIGURE.vst3"; Flags: recursesubdirs createallsubdirs ignoreversion
Source: "..\build\ACNA_DISFIGURE_artefacts\Release\Standalone\ACNA DISFIGURE.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\README.md"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\docs\MANUAL.md"; DestDir: "{app}\docs"; Flags: ignoreversion

Source: "..\docs\*.docx"; DestDir: "{app}\docs"; Flags: ignoreversion skipifsourcedoesntexist
Source: "..\README.md"; DestDir: "{app}"; Flags: ignoreversion skipifsourcedoesntexist

[Icons]
Name: "{group}\ACNA DISFIGURE"; Filename: "{app}\ACNA DISFIGURE.exe"
Name: "{group}\Manual"; Filename: "{app}\docs\MANUAL.md"
Name: "{group}\Uninstall ACNA DISFIGURE"; Filename: "{uninstallexe}"

[UninstallDelete]
Type: filesandordirs; Name: "{commoncf}\VST3\ACNA DISFIGURE.vst3"

