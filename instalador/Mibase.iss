; 1.98: l'instal·lador de Mibase per a Windows (Inno Setup 6). El compila GitHub Actions:
;   ISCC.exe /DVersio=1.98.0 instalador\Mibase.iss   (els fitxers del programa, a «paquet\»)
; Demana la contrasenya de les baixades i els fitxers hi van xifrats. No cal ser administrador: de fàbrica
; s'instal·la a la carpeta de l'usuari, però es pot triar qualsevol carpeta.
; Mibase s'actualitza sol obrint-lo en mode silenciós: /SILENT /PASSWORD=... /DIR="carpeta on ja és".

#ifndef Versio
  #define Versio "0.0.0"
#endif

[Setup]
AppId={{6F2C8E1A-4B7D-4C3E-9A51-3D2B8E7F1C13}
AppName=Mibase
AppVersion={#Versio}
AppVerName=Mibase {#Versio}
AppPublisher=Carmen113music
AppPublisherURL=https://github.com/Carmen113music/Mibase
DefaultDirName={autopf}\Mibase
DefaultGroupName=Mibase
DisableProgramGroupPage=yes
PrivilegesRequired=lowest
PrivilegesRequiredOverridesAllowed=dialog
UsePreviousAppDir=yes
OutputDir=..\sortida
OutputBaseFilename=Mibase-instalador-{#Versio}
Password=113
Encryption=yes
Compression=lzma2/max
SolidCompression=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
CloseApplications=force
RestartApplications=no
UninstallDisplayIcon={app}\Mibase.exe
UninstallDisplayName=Mibase
WizardStyle=modern
VersionInfoVersion={#Versio}
VersionInfoProductName=Mibase

[Languages]
Name: "ca"; MessagesFile: "compiler:Languages\Catalan.isl"

[Tasks]
Name: "escriptori"; Description: "Crea un accés directe a l'escriptori"; GroupDescription: "Accessos directes:"

[Files]
Source: "..\paquet\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{autoprograms}\Mibase"; Filename: "{app}\Mibase.exe"
Name: "{autodesktop}\Mibase"; Filename: "{app}\Mibase.exe"; Tasks: escriptori

[Run]
; També en mode silenciós (quan Mibase s'actualitza sol): així es torna a obrir quan acaba
Filename: "{app}\Mibase.exe"; Description: "Obre Mibase"; Flags: nowait postinstall
