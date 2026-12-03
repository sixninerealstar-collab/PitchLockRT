; Inno Setup 6 script -> dist\PitchLockRT_Setup_1.0.0.exe
#define AppName "PitchLock RT"
#define AppVersion "1.0.0"
#define Art "..\build\PitchLockRT_artefacts\Release"

[Setup]
AppId={{B7C1E2A4-5D3F-4A8B-9C61-2F0E7A9D1C55}
AppName={#AppName}
AppVersion={#AppVersion}
AppPublisher=PitchLock
DefaultDirName={commonpf64}\PitchLock RT
DefaultGroupName=PitchLock RT
OutputDir=..\dist
OutputBaseFilename=PitchLockRT_Setup_{#AppVersion}
Compression=lzma2
SolidCompression=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
DisableProgramGroupPage=yes
UninstallDisplayName={#AppName}

[Files]
; VST3 bundle -> C:\Program Files\Common Files\VST3
Source: "{#Art}\VST3\PitchLock RT.vst3\*"; DestDir: "{commoncf64}\VST3\PitchLock RT.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs
; optional standalone test app
Source: "{#Art}\Standalone\PitchLock RT.exe"; DestDir: "{app}"; Flags: ignoreversion skipifsourcedoesntexist

[Icons]
Name: "{group}\PitchLock RT (Standalone)"; Filename: "{app}\PitchLock RT.exe"; Check: FileExists(ExpandConstant('{app}\PitchLock RT.exe'))

[Messages]
FinishedLabel=PitchLock RT was installed to the VST3 folder.%n%nIn FL Studio: Options > Manage plugins > "Find installed plugins" (verify scan), then add it from the Plugin database > Installed > Effects.
