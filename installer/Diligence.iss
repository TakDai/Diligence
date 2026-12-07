; ------------------------------------------------------------------------------
; Installateur Windows de Diligence (Inno Setup 6.1 ou plus récent)
;
; Normalement on ne le lance pas à la main : installer\Construire-installateur.bat (ou la CI GitHub)
; compile Diligence puis ce script, et produit dist\Diligence-Setup-<version>.exe.
;
;   - Installation Standard (recommandée) ou Personnalisée (choix des composants) ;
;   - français ou anglais selon la langue de Windows ;
;   - composants : Diligence, pilote « Diligence ASIO » pour les DAW, plugin OBS, profils d'interfaces ;
;   - options : raccourci Bureau, lancement au démarrage de Windows, VB-Cable (décoché) ;
;   - la désinstallation demande s'il faut garder les sessions et réglages de l'utilisateur.
;
; VB-Cable : www.vb-cable.com — VB-CABLE est un donationware, toutes les participations sont bienvenues.
; ------------------------------------------------------------------------------

#ifndef AppVersion
  #define AppVersion "0.0.0"
#endif
; Version purement numérique pour les propriétés du fichier (« 1.0.0 » pour « 1.0.0-beta.2 »)
#ifndef AppVersionNumeric
  #define AppVersionNumeric Copy(AppVersion, 1, Pos("-", AppVersion + "-") - 1)
#endif
#ifndef BuildDir
  #define BuildDir "..\build\Diligence_artefacts\Release"
#endif

#define AppUrl      "https://github.com/TakDai/Diligence"

; [HYPOTHÈSE] lien direct du paquet VB-Cable : à mettre à jour si VB-Audio change de version
#define VBCableUrl  "https://download.vb-audio.com/Download_CABLE/VBCABLE_Driver_Pack46.zip"
#define VBCableUrlOld "https://download.vb-audio.com/Download_CABLE/VBCABLE_Driver_Pack45.zip"
#define VBCablePage "https://vb-audio.com/Cable/"

[Setup]
AppId={{6F1D2C4E-8B7A-4E39-9C1D-D11163CE0A42}
AppName=Diligence
AppVersion={#AppVersion}
AppVerName=Diligence {#AppVersion}
AppPublisher=Diligence
AppPublisherURL={#AppUrl}
AppSupportURL={#AppUrl}/issues
AppUpdatesURL={#AppUrl}/releases
AppCopyright=Diligence, licence GNU AGPL v3.0
VersionInfoVersion={#AppVersionNumeric}
VersionInfoDescription=Installateur de Diligence
DefaultDirName={autopf}\Diligence
DefaultGroupName=Diligence
DisableProgramGroupPage=yes
DisableWelcomePage=no
OutputDir=..\dist
OutputBaseFilename=Diligence-Setup-{#AppVersion}
SetupIconFile=diligence.ico
WizardImageFile=wizard.bmp
WizardSmallImageFile=wizard-small.bmp
UninstallDisplayIcon={app}\Diligence.exe
UninstallDisplayName=Diligence
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern
WizardSizePercent=110
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
; Windows 10 2004 minimum : nécessaire pour capter le son des applis
MinVersion=10.0.19041
PrivilegesRequired=admin
CloseApplications=yes
RestartApplications=no
ShowLanguageDialog=auto

[Languages]
Name: "fr"; MessagesFile: "compiler:Languages\French.isl"
Name: "en"; MessagesFile: "compiler:Default.isl"

[CustomMessages]
fr.TypeStandard=Standard (recommandé)
en.TypeStandard=Standard (recommended)
fr.TypeCustom=Personnalisée
en.TypeCustom=Custom
fr.CompMain=Diligence (console, routage, effets)
en.CompMain=Diligence (mixer, routing, effects)
fr.CompAsio=Pilote « Diligence ASIO » pour Ableton Live, Reaper, FL Studio…
en.CompAsio="Diligence ASIO" driver for Ableton Live, Reaper, FL Studio…
fr.CompObs=Plugin OBS Studio (une source audio par groupe)
en.CompObs=OBS Studio plugin (one audio source per group)
fr.CompProfiles=Profils d'interfaces audio
en.CompProfiles=Audio interface profiles
fr.GroupShortcuts=Raccourcis et démarrage :
en.GroupShortcuts=Shortcuts and startup:
fr.TaskDesktop=Créer un raccourci sur le Bureau
en.TaskDesktop=Create a desktop shortcut
fr.TaskStartup=Lancer Diligence au démarrage de Windows (réduit dans la zone de notification)
en.TaskStartup=Start Diligence with Windows (minimised to the notification area)
fr.GroupDrivers=Pilote tiers optionnel :
en.GroupDrivers=Optional third-party driver:
fr.TaskVBCable=Installer VB-Cable (micro virtuel pour Discord ; donationware de www.vb-cable.com, téléchargé depuis vb-audio.com)
en.TaskVBCable=Install VB-Cable (virtual microphone for Discord; donationware from www.vb-cable.com, downloaded from vb-audio.com)
fr.RunApp=Lancer Diligence
en.RunApp=Launch Diligence
fr.OpenGuide=Ouvrir le guide de démarrage
en.OpenGuide=Open the getting-started guide
fr.Uninstall=Désinstaller Diligence
en.Uninstall=Uninstall Diligence
fr.VBDownloadTitle=Téléchargement de VB-Cable
en.VBDownloadTitle=Downloading VB-Cable
fr.VBDownloadText=Récupération du pilote depuis vb-audio.com…
en.VBDownloadText=Fetching the driver from vb-audio.com…
fr.VBDownloadFailed=VB-Cable n'a pas pu être téléchargé (%1).%nDiligence s'installe quand même ; installez VB-Cable plus tard depuis %2.
en.VBDownloadFailed=VB-Cable could not be downloaded (%1).%nDiligence is still installed; install VB-Cable later from %2.
fr.VBInstalling=Installation de VB-Cable…
en.VBInstalling=Installing VB-Cable…
fr.VBInstallFailed=L'installation automatique de VB-Cable n'a pas abouti.%nLancez « VBCABLE_Setup_x64.exe » en administrateur depuis %1.
en.VBInstallFailed=The automatic VB-Cable installation did not complete.%nRun "VBCABLE_Setup_x64.exe" as administrator from %1.
fr.KeepUserData=Garder vos sessions, configurations, profils et journaux ?%n%n%1%n%nOui : ils resteront si vous réinstallez Diligence.%nNon : ils sont supprimés.
en.KeepUserData=Keep your sessions, configurations, profiles and logs?%n%n%1%n%nYes: they stay if you reinstall Diligence.%nNo: they are deleted.

[Types]
Name: "standard"; Description: "{cm:TypeStandard}"
Name: "custom"; Description: "{cm:TypeCustom}"; Flags: iscustom

[Components]
Name: "main"; Description: "{cm:CompMain}"; Types: standard custom; Flags: fixed
#ifdef AsioDriverDir
Name: "asio"; Description: "{cm:CompAsio}"; Types: standard custom
#endif
#ifdef ObsPluginDir
Name: "obs"; Description: "{cm:CompObs}"; Types: standard custom; Check: IsObsInstalled
#endif
#if DirExists(AddBackslash(SourcePath) + "..\profiles")
  #define HasProfiles
Name: "profiles"; Description: "{cm:CompProfiles}"; Types: standard custom
#endif

[Tasks]
Name: "desktopicon"; Description: "{cm:TaskDesktop}"; GroupDescription: "{cm:GroupShortcuts}"
Name: "startup"; Description: "{cm:TaskStartup}"; GroupDescription: "{cm:GroupShortcuts}"; Flags: unchecked
Name: "vbcable"; Description: "{cm:TaskVBCable}"; GroupDescription: "{cm:GroupDrivers}"; Flags: unchecked; Check: not IsVBCableInstalled

[Files]
Source: "{#BuildDir}\Diligence.exe"; DestDir: "{app}"; Components: main; Flags: ignoreversion
#ifdef AsioDriverDir
; Pilote ASIO virtuel 64 bits « Diligence ASIO » : enregistré sous HKLM\SOFTWARE\ASIO pour Ableton Live, Reaper, FL Studio…
Source: "{#AsioDriverDir}\diligence-asio.dll"; DestDir: "{app}"; Components: asio; Flags: ignoreversion regserver 64bit
#endif
Source: "..\README.md"; DestDir: "{app}"; DestName: "LISEZMOI.md"; Components: main; Flags: ignoreversion
Source: "..\docs\TASCAM-US16x08.md"; DestDir: "{app}\docs"; Components: main; Flags: ignoreversion
#ifdef ObsPluginDir
; plugin OBS : dans le dossier d'OBS s'il est trouvé, sinon dans le dossier commun des plugins (OBS 28+) [HYPOTHÈSE]
Source: "{#ObsPluginDir}\diligence-obs.dll"; DestDir: "{code:ObsPluginDest}"; Components: obs; Flags: ignoreversion
#endif

#ifdef HasProfiles
; Profils d'interfaces audio (JSON) lus au démarrage ; les profils personnels vont dans %APPDATA%\Diligence\profiles
Source: "..\profiles\*"; DestDir: "{app}\profiles"; Components: profiles; Flags: ignoreversion recursesubdirs createallsubdirs
#endif
#if FileExists(AddBackslash(SourcePath) + "..\LICENSE")
Source: "..\LICENSE"; DestDir: "{app}"; DestName: "LICENCE.txt"; Components: main; Flags: ignoreversion
Source: "..\THIRD-PARTY-NOTICES.md"; DestDir: "{app}"; Components: main; Flags: ignoreversion
#endif

[Icons]
Name: "{group}\Diligence"; Filename: "{app}\Diligence.exe"
Name: "{group}\{cm:Uninstall}"; Filename: "{uninstallexe}"
Name: "{autodesktop}\Diligence"; Filename: "{app}\Diligence.exe"; Tasks: desktopicon

[Registry]
; Même clé que l'option « Lancer au démarrage » de Diligence (UI/Tray.cpp) : cochable/décochable ensuite dans l'application.
Root: HKCU; Subkey: "Software\Microsoft\Windows\CurrentVersion\Run"; ValueType: string; ValueName: "Diligence"; ValueData: """{app}\Diligence.exe"" --tray"; Tasks: startup; Flags: uninsdeletevalue
Root: HKCU; Subkey: "Software\Microsoft\Windows\CurrentVersion\Run"; ValueName: "Diligence"; Flags: dontcreatekey uninsdeletevalue

[Run]
Filename: "{app}\Diligence.exe"; Description: "{cm:RunApp}"; Flags: nowait postinstall skipifsilent
Filename: "{#AppUrl}#readme"; Description: "{cm:OpenGuide}"; Flags: shellexec runasoriginaluser nowait postinstall skipifsilent unchecked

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
  DownloadPage := CreateDownloadPage(CustomMessage('VBDownloadTitle'), CustomMessage('VBDownloadText'), nil);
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
        MsgBox(FmtMessage(CustomMessage('VBDownloadFailed'), [GetExceptionMessage, '{#VBCablePage}']),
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

  WizardForm.StatusLabel.Caption := CustomMessage('VBInstalling');
  Exec('powershell.exe', '-NoProfile -ExecutionPolicy Bypass -Command "Expand-Archive -Force -LiteralPath ''' + Zip + ''' -DestinationPath ''' + Dir + '''"',
       '', SW_HIDE, ewWaitUntilTerminated, Code);

  { [HYPOTHÈSE] options d'installation silencieuse du setup VB-Audio : -i (installer) -h (sans fenêtre) }
  if Exec(Dir + '\VBCABLE_Setup_x64.exe', '-i -h', Dir, SW_HIDE, ewWaitUntilTerminated, Code) and IsVBCableInstalled then
    VBCableDone := True
  else
    MsgBox(FmtMessage(CustomMessage('VBInstallFailed'), ['{#VBCablePage}']), mbInformation, MB_OK);
end;

procedure RefreshAutoStart;
var
  Existing: String;
begin
  { Si l'utilisateur avait activé le démarrage avec Windows, on met à jour le chemin vers la nouvelle version
    et on nettoie toute entrée StartupApproved obsolète qui bloquerait le lancement après une mise à jour. }
  if RegQueryStringValue(HKCU, 'Software\Microsoft\Windows\CurrentVersion\Run', 'Diligence', Existing) then
  begin
    RegWriteStringValue(HKCU, 'Software\Microsoft\Windows\CurrentVersion\Run', 'Diligence',
                        '"' + ExpandConstant('{app}\Diligence.exe') + '" --tray');
    RegDeleteValue(HKCU, 'Software\Microsoft\Windows\CurrentVersion\Explorer\StartupApproved\Run', 'Diligence');
  end;
end;

procedure CurStepChanged(CurStep: TSetupStep);
begin
  if CurStep = ssPostInstall then
  begin
    RefreshAutoStart;
    if WizardIsTaskSelected('vbcable') then
      InstallVBCable;
  end;
end;

function NeedRestart: Boolean;
begin
  { un nouveau pilote audio est pris en compte de façon fiable après un redémarrage }
  Result := VBCableDone;
end;

{ Désinstallation : on demande avant d'effacer les sessions, configurations, profils et journaux de l'utilisateur. }
procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
var
  Data: String;
begin
  if CurUninstallStep = usPostUninstall then
  begin
    Data := ExpandConstant('{userappdata}\Diligence');
    if DirExists(Data) and not UninstallSilent then
      if MsgBox(FmtMessage(CustomMessage('KeepUserData'), [Data]), mbConfirmation, MB_YESNO or MB_DEFBUTTON1) = IDNO then
        DelTree(Data, True, True, True);
  end;
end;

