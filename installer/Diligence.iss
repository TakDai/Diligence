; ------------------------------------------------------------------------------
; Installateur Windows de Diligence (Inno Setup 6.1 ou plus récent)
;
; Normalement on ne le lance pas à la main : installer\Construire-installateur.bat
; compile Diligence puis ce script, et produit dist\Diligence-Setup-<version>.exe.
;
; Ce que fait l'installateur, sans étape manuelle :
;   1. installe Diligence (exe autonome, runtime C++ inclus) + raccourcis ;
;   2. si VB-Cable est absent, le télécharge depuis vb-audio.com et l'installe
;      en silencieux (option, décochée par défaut) ;
;   3. installe le plugin OBS « Diligence » si OBS Studio est présent (une source audio par bus) ;
;   4. aucune interface audio imposée : Diligence s'adapte à celle que vous choisissez.
;
; VB-Cable : www.vb-cable.com — VB-CABLE est un donationware, toutes les participations sont bienvenues.
; ------------------------------------------------------------------------------

#ifndef AppVersion
  #define AppVersion "0.4.0"
#endif
#ifndef BuildDir
  #define BuildDir "..\build\Diligence_artefacts\Release"
#endif

; [HYPOTHÈSE] lien direct du paquet VB-Cable : à mettre à jour si VB-Audio change de version
#define VBCableUrl  "https://download.vb-audio.com/Download_CABLE/VBCABLE_Driver_Pack46.zip"
#define VBCableUrlOld "https://download.vb-audio.com/Download_CABLE/VBCABLE_Driver_Pack45.zip"
#define VBCablePage "https://vb-audio.com/Cable/"
#define TascamPage  "https://tascam.com/int/product/us-16x08/download"

[Setup]
AppId={{6F1D2C4E-8B7A-4E39-9C1D-D11163CE0A42}
AppName=Diligence
AppVersion={#AppVersion}
AppVerName=Diligence {#AppVersion}
AppPublisher=Diligence
DefaultDirName={autopf}\Diligence
DefaultGroupName=Diligence
DisableProgramGroupPage=yes
OutputDir=..\dist
OutputBaseFilename=Diligence-Setup-{#AppVersion}
SetupIconFile=diligence.ico
WizardImageFile=wizard.bmp
WizardSmallImageFile=wizard-small.bmp
UninstallDisplayIcon={app}\Diligence.exe
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
; Windows 10 2004 minimum : nécessaire pour capter le son des applis
MinVersion=10.0.19041
PrivilegesRequired=admin
CloseApplications=yes

[Languages]
Name: "fr"; MessagesFile: "compiler:Languages\French.isl"

[Tasks]
Name: "desktopicon"; Description: "Créer un raccourci sur le Bureau"; GroupDescription: "Raccourcis :"
Name: "vbcable"; Description: "Installer VB-Cable (micro virtuel pour Discord, donationware de www.vb-cable.com, téléchargé depuis vb-audio.com)"; GroupDescription: "Composants optionnels (décochés par défaut) :"; Flags: unchecked; Check: not IsVBCableInstalled
Name: "coconut"; Description: "VB-Audio Matrix Coconut (routeur audio, ASIO virtuel pour Ableton / DAW) : ouvre la page de téléchargement officielle"; GroupDescription: "Autres logiciels VB-Audio (optionnels, ouvrent le site officiel) :"; Flags: unchecked
Name: "voicemeeter"; Description: "Voicemeeter (Banana / Potato : mixeur virtuel) : ouvre la page de téléchargement officielle"; GroupDescription: "Autres logiciels VB-Audio (optionnels, ouvrent le site officiel) :"; Flags: unchecked
Name: "vban"; Description: "VBAN / VB-Audio Apps (Cable A+B, HiFi Cable, Virtual Apps) : ouvre la page officielle"; GroupDescription: "Autres logiciels VB-Audio (optionnels, ouvrent le site officiel) :"; Flags: unchecked
Name: "vstreaplugs"; Description: "ReaPlugs (EQ, compresseur, gate, de-esser… gratuits, VST) : ouvre la page officielle"; GroupDescription: "Plugins VST pratiques (optionnels, gratuits, ouvrent le site officiel) :"; Flags: unchecked
Name: "vsttdr"; Description: "TDR Nova (EQ dynamique gratuit, VST3) : ouvre la page officielle"; GroupDescription: "Plugins VST pratiques (optionnels, gratuits, ouvrent le site officiel) :"; Flags: unchecked
Name: "vstmeter"; Description: "Youlean Loudness Meter (mesure du volume, VST3 gratuit) : ouvre la page officielle"; GroupDescription: "Plugins VST pratiques (optionnels, gratuits, ouvrent le site officiel) :"; Flags: unchecked
Name: "vstdenoise"; Description: "Réduction de bruit micro gratuite (RNNoise, VST3, projet « noise-suppression-for-voice ») : ouvre la page des versions"; GroupDescription: "Plugins VST pratiques (optionnels, gratuits, ouvrent le site officiel) :"; Flags: unchecked

[Files]
Source: "{#BuildDir}\Diligence.exe"; DestDir: "{app}"; Flags: ignoreversion
#ifdef AsioDriverDir
; Pilote ASIO virtuel 64 bits « Diligence ASIO » : enregistré sous HKLM\SOFTWARE\ASIO pour Ableton Live, Reaper, FL Studio…
Source: "{#AsioDriverDir}\diligence-asio.dll"; DestDir: "{app}"; Flags: ignoreversion regserver 64bit
#endif
Source: "..\README.md"; DestDir: "{app}"; DestName: "LISEZMOI.md"; Flags: ignoreversion
Source: "..\LICENSE"; DestDir: "{app}"; DestName: "LICENCE.txt"; Flags: ignoreversion
Source: "..\THIRD-PARTY-NOTICES.md"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\docs\TASCAM-US16x08.md"; DestDir: "{app}\docs"; Flags: ignoreversion
; Profils d'interfaces audio (JSON) lus au démarrage ; les profils personnels vont dans %APPDATA%\Diligence\profiles
Source: "..\profiles\*"; DestDir: "{app}\profiles"; Flags: ignoreversion recursesubdirs createallsubdirs
#ifdef ObsPluginDir
; plugin OBS : dans le dossier d'OBS s'il est trouvé, sinon dans le dossier commun des plugins (OBS 28+) [HYPOTHÈSE]
Source: "{#ObsPluginDir}\diligence-obs.dll"; DestDir: "{code:ObsPluginDest}"; Flags: ignoreversion; Check: IsObsInstalled
#endif

[Icons]
Name: "{group}\Diligence"; Filename: "{app}\Diligence.exe"
Name: "{group}\Désinstaller Diligence"; Filename: "{uninstallexe}"
Name: "{autodesktop}\Diligence"; Filename: "{app}\Diligence.exe"; Tasks: desktopicon

[Run]
Filename: "https://vb-audio.com/Matrix/coconut.htm"; Flags: shellexec runasoriginaluser nowait skipifsilent; Tasks: coconut
Filename: "https://vb-audio.com/Voicemeeter/"; Flags: shellexec runasoriginaluser nowait skipifsilent; Tasks: voicemeeter
Filename: "https://vb-audio.com/Cable/"; Flags: shellexec runasoriginaluser nowait skipifsilent; Tasks: vban
Filename: "https://www.reaper.fm/reaplugs/"; Flags: shellexec runasoriginaluser nowait skipifsilent; Tasks: vstreaplugs
Filename: "https://www.tokyodawn.net/tdr-nova/"; Flags: shellexec runasoriginaluser nowait skipifsilent; Tasks: vsttdr
Filename: "https://youlean.co/youlean-loudness-meter/"; Flags: shellexec runasoriginaluser nowait skipifsilent; Tasks: vstmeter
Filename: "https://github.com/werman/noise-suppression-for-voice/releases"; Flags: shellexec runasoriginaluser nowait skipifsilent; Tasks: vstdenoise
Filename: "{app}\Diligence.exe"; Description: "Lancer Diligence"; Flags: nowait postinstall skipifsilent

[Code]
var
  DownloadPage: TDownloadWizardPage;
  VBCableDone: Boolean;

{ VB-Cable présent ? On regarde le pilote installé (noms de fichiers des versions récentes). [HYPOTHÈSE] }
function IsVBCableInstalled: Boolean;
begin
  Result := FileExists(ExpandConstant('{sys}\drivers\vbaudio_cable64_win10.sys'))
         or FileExists(ExpandConstant('{sys}\drivers\vbaudio_cable64_win7.sys'))
         or FileExists(ExpandConstant('{sys}\drivers\vbaudio_cable64.sys'));
end;

{ Pilote ASIO TASCAM présent ? Les pilotes ASIO s'enregistrent sous HKLM\SOFTWARE\ASIO. }
function IsTascamAsioInstalled: Boolean;
var
  Names: TArrayOfString;
  I: Integer;
begin
  Result := False;
  if RegGetSubkeyNames(HKLM64, 'SOFTWARE\ASIO', Names) then
    for I := 0 to GetArrayLength(Names) - 1 do
      if (Pos('US-16x08', Names[I]) > 0) or (Pos('TASCAM', Uppercase(Names[I])) > 0) then
        Result := True;
end;

{ Dossier d'OBS Studio : celui trouvé à la compilation (même PC), sinon le registre, sinon Program Files. }
function IsObsRoot(Dir: String): Boolean;
begin
  Result := (Dir <> '') and FileExists(AddBackslash(Dir) + 'bin\64bit\obs.dll');
end;

function ObsDir: String;
begin
  Result := '';
#ifdef ObsRootDir
  if IsObsRoot('{#ObsRootDir}') then Result := '{#ObsRootDir}';
#endif
  if (Result = '') and RegQueryStringValue(HKLM64, 'SOFTWARE\OBS Studio', '', Result) and not IsObsRoot(Result) then
    Result := '';
  if (Result = '') and RegQueryStringValue(HKCU, 'SOFTWARE\OBS Studio', '', Result) and not IsObsRoot(Result) then
    Result := '';
  if (Result = '') and IsObsRoot(ExpandConstant('{commonpf64}\obs-studio')) then
    Result := ExpandConstant('{commonpf64}\obs-studio');
end;

function IsObsInstalled: Boolean;
begin
  Result := (ObsDir <> '') or DirExists(ExpandConstant('{commonappdata}\obs-studio'));
end;

function ObsPluginDest(Param: String): String;
begin
  if (ObsDir <> '') and DirExists(ObsDir + '\obs-plugins\64bit') then
    Result := ObsDir + '\obs-plugins\64bit'
  else
    Result := ExpandConstant('{commonappdata}\obs-studio\plugins\diligence-obs\bin\64bit');
end;

procedure InitializeWizard;
begin
  DownloadPage := CreateDownloadPage('Téléchargement de VB-Cable', 'Récupération du pilote depuis vb-audio.com…', nil);
end;

function NextButtonClick(CurPageID: Integer): Boolean;
begin
  Result := True;
  if (CurPageID = wpReady) and WizardIsTaskSelected('vbcable') then
  begin
    DownloadPage.Clear;
    DownloadPage.Add('{#VBCableUrl}', 'vbcable.zip', '');
    DownloadPage.Show;
    try
      try
        DownloadPage.Download;
      except
        try
          DownloadPage.Clear;
          DownloadPage.Add('{#VBCableUrlOld}', 'vbcable.zip', '');
          DownloadPage.Download;
        except
        MsgBox('VB-Cable n''a pas pu être téléchargé (' + GetExceptionMessage + ').' + #13#10 +
               'Diligence s''installe quand même ; installez VB-Cable plus tard depuis {#VBCablePage}.',
               mbInformation, MB_OK);
        end;
      end;
    finally
      DownloadPage.Hide;
    end;
  end;
end;

procedure InstallVBCable;
var
  Zip, Dir: String;
  Code: Integer;
begin
  Zip := ExpandConstant('{tmp}\vbcable.zip');
  Dir := ExpandConstant('{tmp}\vbcable');
  if not FileExists(Zip) then Exit;

  WizardForm.StatusLabel.Caption := 'Installation de VB-Cable…';
  Exec('powershell.exe', '-NoProfile -ExecutionPolicy Bypass -Command "Expand-Archive -Force -LiteralPath ''' + Zip + ''' -DestinationPath ''' + Dir + '''"',
       '', SW_HIDE, ewWaitUntilTerminated, Code);

  { [HYPOTHÈSE] options d'installation silencieuse du setup VB-Audio : -i (installer) -h (sans fenêtre) }
  if Exec(Dir + '\VBCABLE_Setup_x64.exe', '-i -h', Dir, SW_HIDE, ewWaitUntilTerminated, Code) and IsVBCableInstalled then
    VBCableDone := True
  else
    MsgBox('L''installation automatique de VB-Cable n''a pas abouti.' + #13#10 +
           'Lancez « VBCABLE_Setup_x64.exe » en administrateur depuis {#VBCablePage}.', mbInformation, MB_OK);
end;

procedure CurStepChanged(CurStep: TSetupStep);
begin
  if (CurStep = ssPostInstall) and WizardIsTaskSelected('vbcable') then
    InstallVBCable;
end;

function NeedRestart: Boolean;
begin
  { un nouveau pilote audio est pris en compte de façon fiable après un redémarrage }
  Result := VBCableDone;
end;
