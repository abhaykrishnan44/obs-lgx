#ifndef StageDir
  #error "Pass /DStageDir=<path> to ISCC.exe"
#endif

[Setup]
AppId={{8D4D5E29-6C38-4F92-9A91-0F0B8C93452A}
AppName=obs-lgx (AVerMedia LGX / LGX2 OBS Plugin)
AppVersion=0.1.2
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

[Tasks]
Name: "installwinusb"; Description: "Bind WinUSB driver automatically (plug in your GC550 / GC551 via USB 3.0 first)"

[Files]
Source: "{#StageDir}\obs-plugins\64bit\obs-lgx.dll"; DestDir: "{app}\obs-plugins\64bit"; Flags: ignoreversion
Source: "{#StageDir}\obs-plugins\64bit\libusb-1.0.dll"; DestDir: "{app}\obs-plugins\64bit"; Flags: ignoreversion
Source: "{#StageDir}\obs-plugins\64bit\obs-lgx-tools\wdi-simple.exe"; DestDir: "{app}\obs-plugins\64bit\obs-lgx-tools"; Flags: ignoreversion
Source: "{#StageDir}\obs-plugins\64bit\obs-lgx-tools\Bind-WinUSB.bat"; DestDir: "{app}\obs-plugins\64bit\obs-lgx-tools"; Flags: ignoreversion
Source: "{#StageDir}\data\obs-plugins\obs-lgx\locale\*"; DestDir: "{app}\data\obs-plugins\obs-lgx\locale"; Flags: ignoreversion recursesubdirs createallsubdirs

[Run]
Filename: "{app}\obs-plugins\64bit\obs-lgx-tools\wdi-simple.exe"; Parameters: "-v 0x07ca -p 0x4710 -t 0 -m ""AVerMedia"" -n ""AVerMedia LGX (GC550)"" -s"; StatusMsg: "Binding WinUSB driver for AVerMedia LGX (GC550)..."; Flags: runhidden waituntilterminated; Tasks: installwinusb
Filename: "{app}\obs-plugins\64bit\obs-lgx-tools\wdi-simple.exe"; Parameters: "-v 0x07ca -p 0x0551 -t 0 -m ""AVerMedia"" -n ""AVerMedia LGX2 (GC551)"" -s"; StatusMsg: "Binding WinUSB driver for AVerMedia LGX2 (GC551)..."; Flags: runhidden waituntilterminated; Tasks: installwinusb
