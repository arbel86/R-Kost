; R-Kost installer (Inno Setup 6)
; Built by make_installer.bat from the files in the Output folder (run build.bat first).
; Installs the VST3 into C:\Program Files\Common Files\VST3 and the standalone app into Program Files\RBell.

#define AppName "R-Kost"
#define AppVer "0.1.0"
#define AppPublisher "RBell"

[Setup]
AppId={{1E43DF77-1515-40AD-8D1A-EA764CB32383}
AppName={#AppName}
AppVersion={#AppVer}
AppVerName={#AppName} {#AppVer}
AppPublisher={#AppPublisher}
DefaultDirName={autopf}\RBell\R-Kost
DefaultGroupName=RBell
DisableProgramGroupPage=yes
OutputDir=..\Installer
OutputBaseFilename=R-Kost-Setup-{#AppVer}
SetupIconFile=..\assets\rkost.ico
UninstallDisplayIcon={app}\R-Kost.exe
UninstallDisplayName={#AppName} by {#AppPublisher}
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
CloseApplications=yes

[Types]
Name: "full"; Description: "VST3 plugin + standalone app"
Name: "vst3only"; Description: "VST3 plugin only"
Name: "custom"; Description: "Custom"; Flags: iscustom

[Components]
Name: "vst3"; Description: "R-Kost VST3 plugin (for your DAW)"; Types: full vst3only custom; Flags: fixed
Name: "standalone"; Description: "R-Kost standalone app (the face window)"; Types: full

[Tasks]
Name: "desktopicon"; Description: "Create a desktop shortcut for the standalone app"; Components: standalone

[Files]
Source: "..\Output\R-Kost.vst3\*"; DestDir: "{commoncf64}\VST3\R-Kost.vst3"; Components: vst3; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "..\Output\R-Kost.exe"; DestDir: "{app}"; Components: standalone; Flags: ignoreversion

[Icons]
Name: "{group}\R-Kost"; Filename: "{app}\R-Kost.exe"; Components: standalone
Name: "{group}\Uninstall R-Kost"; Filename: "{uninstallexe}"
Name: "{autodesktop}\R-Kost"; Filename: "{app}\R-Kost.exe"; Tasks: desktopicon

[Run]
Filename: "{app}\R-Kost.exe"; Description: "Open R-Kost now"; Components: standalone; Flags: nowait postinstall skipifsilent

[UninstallDelete]
Type: filesandordirs; Name: "{commoncf64}\VST3\R-Kost.vst3"

[Messages]
FinishedLabel=R-Kost is installed.%n%nIn your DAW, rescan plugins: R-Kost is under RBell (VST3).%n28 factory presets are inside the plugin (preset bar, or the Programs list in your DAW).
