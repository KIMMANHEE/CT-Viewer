; Inno Setup script for CT DICOM Viewer.
; Build the standalone folder first (see DEPLOY.md):
;   cmake --build build --config Release
;   cmake --install build --config Release --prefix dist
; Then open this script in Inno Setup Compiler and Build -> it produces
; installer\Output\CTViewerSetup.exe.

#define MyAppName "CT DICOM Viewer"
#define MyAppVersion "0.1.0"
#define MyAppExeName "CTViewer.exe"

[Setup]
AppName={#MyAppName}
AppVersion={#MyAppVersion}
DefaultDirName={autopf}\CT DICOM Viewer
DefaultGroupName={#MyAppName}
DisableProgramGroupPage=yes
OutputBaseFilename=CTViewerSetup
Compression=lzma2
SolidCompression=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
WizardStyle=modern

[Files]
; Everything produced by `cmake --install ... --prefix dist` (exe + all DLLs).
Source: "..\dist\*"; DestDir: "{app}"; Flags: recursesubdirs ignoreversion

[Icons]
Name: "{group}\{#MyAppName}"; Filename: "{app}\{#MyAppExeName}"
Name: "{autodesktop}\{#MyAppName}"; Filename: "{app}\{#MyAppExeName}"; Tasks: desktopicon

[Tasks]
Name: "desktopicon"; Description: "Create a desktop shortcut"; GroupDescription: "Additional shortcuts:"

[Run]
Filename: "{app}\{#MyAppExeName}"; Description: "Launch {#MyAppName}"; Flags: nowait postinstall skipifsilent
