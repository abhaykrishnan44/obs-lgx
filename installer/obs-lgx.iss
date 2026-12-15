#ifndef StageDir
  #error "Pass /DStageDir=<path> to ISCC.exe"
#endif

[Setup]
AppId={{8D4D5E29-6C38-4F92-9A91-0F0B8C93452A}
AppName=obs-lgx (AVerMedia LGX / LGX2 OBS Plugin)
AppVersion=0.1.1
AppPublisher=lgx2userspace Contributors
AppPublisherURL=https://github.com/abhaykrishnan44/obs-lgx
DefaultDirName={autopf}\obs-studio
DisableProgramGroupPage=yes
LicenseFile=..\LICENSE
OutputBaseFilename=obs-lgx-windows-x64-setup
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
DirExistsWarning=no

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Files]
Source: "{#StageDir}\obs-plugins\64bit\obs-lgx.dll"; DestDir: "{app}\obs-plugins\64bit"; Flags: ignoreversion
Source: "{#StageDir}\obs-plugins\64bit\libusb-1.0.dll"; DestDir: "{app}\obs-plugins\64bit"; Flags: ignoreversion
Source: "{#StageDir}\data\obs-plugins\obs-lgx\locale\*"; DestDir: "{app}\data\obs-plugins\obs-lgx\locale"; Flags: ignoreversion recursesubdirs createallsubdirs

[Run]
Filename: "https://zadig.akeo.ie/"; Description: "Open Zadig download page (required once to bind WinUSB to 07ca:4710 or 07ca:0551)"; Flags: shellexec postinstall skipifsilent unchecked
