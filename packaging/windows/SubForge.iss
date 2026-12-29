; SubForge Windows Installer (Inno Setup 6)
#ifndef AppName
  #define AppName "SubForge"
#endif
#ifndef CompanyName
  #define CompanyName "SubForgeAudio"
#endif
#ifndef AppVersion
  #define AppVersion "0.1.0"
#endif
#ifndef BuildDir
  #define BuildDir "..\..\build"
#endif
#ifndef RepoRoot
  #define RepoRoot "..\.."
#endif
#ifndef OutputDir
  #define OutputDir "..\..\dist"
#endif

[Setup]
AppId={{6F3A9C12-8B41-4E7A-9D22-4A8F7C6B2E11}
AppName={#AppName}
AppVersion={#AppVersion}
AppPublisher={#CompanyName}
DefaultDirName={autopf64}\{#CompanyName}\{#AppName}
DefaultGroupName={#AppName}
DisableProgramGroupPage=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
OutputDir={#OutputDir}
OutputBaseFilename={#AppName}-{#AppVersion}-Windows-x64-Setup
Compression=lzma2/ultra64
SolidCompression=yes
WizardStyle=modern
PrivilegesRequired=admin
UsedUserAreasWarning=no
UninstallDisplayName={#AppName} {#AppVersion}
LicenseFile={#RepoRoot}\THIRD_PARTY_NOTICES.md

[Types]
Name: "full"; Description: "Full installation (VST3 + Standalone + Preset Library)"
Name: "plugin"; Description: "VST3 plug-in + Preset Library"
Name: "custom"; Description: "Custom installation"; Flags: iscustom

[Components]
Name: "vst3"; Description: "VST3 Plug-in (64-bit)"; Types: full plugin custom; Flags: fixed
Name: "standalone"; Description: "Standalone Application"; Types: full custom
Name: "presets"; Description: "Genre Preset Library (10 Banks, 76 .sfpreset files)"; Types: full plugin custom

[Files]
Source: "{#BuildDir}\SubForge_artefacts\Release\VST3\{#AppName}.vst3\*"; DestDir: "{commoncf64}\VST3\{#AppName}.vst3"; Components: vst3; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#BuildDir}\SubForge_artefacts\Release\Standalone\{#AppName}.exe"; DestDir: "{app}"; Components: standalone; Flags: ignoreversion
Source: "{#RepoRoot}\presets\*"; DestDir: "{userdocs}\{#AppName} Presets"; Components: presets; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#RepoRoot}\THIRD_PARTY_NOTICES.md"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#RepoRoot}\CHANGELOG.md"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{group}\{#AppName}"; Filename: "{app}\{#AppName}.exe"; Components: standalone
Name: "{group}\Uninstall {#AppName}"; Filename: "{uninstallexe}"
