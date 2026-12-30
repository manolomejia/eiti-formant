; EITI Formant - Windows installer (Inno Setup 6)
; Installs the VST3 bundle to C:\Program Files\Common Files\VST3
; Compiled by .github/workflows/build-windows.yml after the CMake build.

#define MyAppName "EITI Formant"
#define MyAppVersion "1.0.0"
#define MyAppPublisher "EITI"
#define MyAppURL "https://eitibeats.netlify.app"

[Setup]
AppId={{E171F04A-0001-4000-8000-000000000001}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppPublisher={#MyAppPublisher}
AppPublisherURL={#MyAppURL}
DefaultDirName={commoncf64}\VST3
DisableDirPage=yes
DisableProgramGroupPage=yes
PrivilegesRequired=admin
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
OutputDir=..\dist
OutputBaseFilename=EITI-Formant-Windows-Installer
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
UninstallDisplayName={#MyAppName} (VST3)

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"
Name: "spanish"; MessagesFile: "compiler:Languages\Spanish.isl"

[Files]
; Whole VST3 bundle (folder with Contents\x86_64-win\*.vst3 inside)
Source: "..\build\EitiFormant_artefacts\Release\VST3\EITI Formant.vst3\*"; DestDir: "{commoncf64}\VST3\EITI Formant.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs

[Messages]
english.WelcomeLabel2=This will install [name] as a VST3 plug-in in C:\Program Files\Common Files\VST3.%n%nClose your DAW (Ableton, FL Studio, etc.) before continuing, then rescan plug-ins after installing.
spanish.WelcomeLabel2=Esto instalara [name] como plugin VST3 en C:\Program Files\Common Files\VST3.%n%nCierra tu DAW (Ableton, FL Studio, etc.) antes de continuar y reescanea los plugins despues de instalar.
