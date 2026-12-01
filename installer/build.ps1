<#
  Construit Diligence et son installateur Windows, de A à Z.

  Utilisation : double-cliquer sur Construire-installateur.bat (ou lancer ce script dans PowerShell).
  Résultat    : dist\Diligence-Setup-<version>.exe  (à distribuer : il installe tout le reste)

  Le script :
    1. installe ce qui manque via winget (Build Tools Visual Studio C++, CMake, Git, Inno Setup) ;
    2. télécharge le SDK ASIO de Steinberg (après acceptation de sa licence) dans installer\deps ;
    3. compile Diligence en Release avec ASIO, lance les tests ;
    4. compile le plugin OBS « Diligence » si OBS Studio est installé sur ce PC ;
    5. compile l'installateur avec Inno Setup.

  Options :
    -AcceptAsioLicense   accepte la licence du SDK ASIO sans la question
    -SkipTests           ne lance pas les tests automatiques
    -BuildDir <dossier>  dossier de compilation (par défaut C:\DiligenceBuild, hors du dossier source :
                         évite que OneDrive synchronise des milliers de fichiers temporaires)
    -SetupDir <dossier>  où déposer l'installateur produit (par défaut <source>\dist)
    -SkipObs             ne construit pas le plugin OBS
    -ObsDir <dossier>    dossier d'OBS Studio (celui qui contient bin\64bit\obs64.exe) s'il n'est pas trouvé tout seul
#>
param(
    [switch]$AcceptAsioLicense,
    [switch]$SkipTests,
    [string]$BuildDir = (Join-Path $env:SystemDrive 'DiligenceBuild'),
    [string]$SetupDir = '',
    [switch]$SkipObs,
    [string]$ObsDir = ''
)

$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'
$Root  = Split-Path -Parent $PSScriptRoot
$Deps  = Join-Path $PSScriptRoot 'deps'
$Build = [IO.Path]::GetFullPath($BuildDir)
if (-not $SetupDir) { $SetupDir = Join-Path $Root 'dist' }
$SetupDir = [IO.Path]::GetFullPath($SetupDir)
New-Item -ItemType Directory -Force -Path $Deps, $Build, $SetupDir | Out-Null
Write-Host "Source      : $Root"
Write-Host "Compilation : $Build"
Write-Host "Installateur: $SetupDir"

function Step($text) { Write-Host "`n==> $text" -ForegroundColor Cyan }
function Fail($text) { Write-Host "`nERREUR : $text" -ForegroundColor Red; exit 1 }

function Ensure-Winget($id, $name, $extraArgs = @()) {
    if (-not (Get-Command winget -ErrorAction SilentlyContinue)) {
        Fail "winget est introuvable : installez « App Installer » depuis le Microsoft Store, puis relancez."
    }
    Write-Host "Installation de $name via winget..."
    & winget install --id $id -e --accept-source-agreements --accept-package-agreements @extraArgs
}

function Refresh-Path {
    $env:Path = [Environment]::GetEnvironmentVariable('Path', 'Machine') + ';' + [Environment]::GetEnvironmentVariable('Path', 'User')
}

# ------------------------------------------------------------------------------
Step "1/5  Outils de compilation"
$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$vsPath = $null
if (Test-Path $vswhere) {
    $vsPath = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
}
if (-not $vsPath) {
    Ensure-Winget 'Microsoft.VisualStudio.2022.BuildTools' 'Visual Studio 2022 Build Tools (C++)' @(
        '--override', '--quiet --wait --norestart --add Microsoft.VisualStudio.Workload.VCTools --includeRecommended')
    $vsPath = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if (-not $vsPath) { Fail "Le compilateur C++ de Visual Studio n'a pas pu être installé." }
}
Write-Host "Visual Studio : $vsPath"

$cmake = Join-Path $vsPath 'Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe'
if (-not (Test-Path $cmake)) {
    $c = Get-Command cmake -ErrorAction SilentlyContinue
    if (-not $c) { Ensure-Winget 'Kitware.CMake' 'CMake'; Refresh-Path; $c = Get-Command cmake -ErrorAction SilentlyContinue }
    if (-not $c) { Fail "CMake introuvable." }
    $cmake = $c.Source
}
if (-not (Get-Command git -ErrorAction SilentlyContinue)) { Ensure-Winget 'Git.Git' 'Git'; Refresh-Path }

$iscc = @("${env:ProgramFiles(x86)}\Inno Setup 6\ISCC.exe", "$env:ProgramFiles\Inno Setup 6\ISCC.exe",
          "$env:LOCALAPPDATA\Programs\Inno Setup 6\ISCC.exe") | Where-Object { Test-Path $_ } | Select-Object -First 1
if (-not $iscc) {
    Ensure-Winget 'JRSoftware.InnoSetup' 'Inno Setup 6'
    $iscc = @("${env:ProgramFiles(x86)}\Inno Setup 6\ISCC.exe", "$env:ProgramFiles\Inno Setup 6\ISCC.exe",
              "$env:LOCALAPPDATA\Programs\Inno Setup 6\ISCC.exe") | Where-Object { Test-Path $_ } | Select-Object -First 1
    if (-not $iscc) { Fail "Inno Setup n'a pas pu être installé." }
}

# ------------------------------------------------------------------------------
Step "2/5  SDK ASIO de Steinberg"
$asioHeader = Get-ChildItem -Path $Deps -Recurse -Filter 'iasiodrv.h' -ErrorAction SilentlyContinue | Select-Object -First 1
if (-not $asioHeader) {
    Write-Host "Le SDK ASIO est gratuit mais soumis à la licence Steinberg :"
    Write-Host "  https://www.steinberg.net/developers/  (ASIO SDK, Steinberg Licensing Agreement)"
    if (-not $AcceptAsioLicense) {
        $answer = Read-Host "Acceptez-vous la licence du SDK ASIO de Steinberg ? (o/n)"
        if ($answer -notmatch '^[oOyY]') { Fail "Licence ASIO refusée : impossible de compiler avec ASIO." }
    }
    # [HYPOTHÈSE] ce lien renvoie vers le zip du SDK ; sinon, déposez le zip dans installer\deps et relancez.
    $zip = Join-Path $Deps 'asiosdk.zip'
    if (-not (Test-Path $zip)) {
        $existing = Get-ChildItem -Path $Deps -Filter 'asiosdk*.zip' | Select-Object -First 1
        if ($existing) { $zip = $existing.FullName }
        else {
            try { Invoke-WebRequest -Uri 'https://www.steinberg.net/asiosdk' -OutFile $zip -UseBasicParsing }
            catch { Fail "Téléchargement du SDK ASIO impossible. Téléchargez le zip sur https://www.steinberg.net/developers/, mettez-le dans $Deps et relancez." }
        }
    }
    Expand-Archive -Force -LiteralPath $zip -DestinationPath (Join-Path $Deps 'asiosdk')
    $asioHeader = Get-ChildItem -Path $Deps -Recurse -Filter 'iasiodrv.h' | Select-Object -First 1
    if (-not $asioHeader) { Fail "Le zip ne contient pas common\iasiodrv.h : ce n'est pas le SDK ASIO." }
}
$asioDir = Split-Path -Parent (Split-Path -Parent $asioHeader.FullName)
Write-Host "SDK ASIO : $asioDir"

# ------------------------------------------------------------------------------
Step "3/5  Compilation de Diligence (Release, ASIO)"
& $cmake -S $Root -B $Build -G 'Visual Studio 17 2022' -A x64 "-DASIO_SDK_DIR=$($asioDir -replace '\\','/')"
if ($LASTEXITCODE -ne 0) { Fail "Configuration CMake en échec." }
# Les fichiers copiés depuis un zip gardent leurs anciennes dates : MSBuild peut alors réutiliser des .obj périmés.
# Nouvelle version (ou sources plus récentes que le dernier build) = compilation complète.
$stamp = Join-Path $Build 'diligence-sources.stamp'
$sig = (Get-ChildItem -Path (Join-Path $Root 'Source'), (Join-Path $Root 'CMakeLists.txt') -Recurse -File |
        Sort-Object FullName | ForEach-Object { "$($_.FullName)|$((Get-FileHash -LiteralPath $_.FullName).Hash)" }) -join "`n"
$sigHash = [System.BitConverter]::ToString([System.Security.Cryptography.SHA256]::Create().ComputeHash([System.Text.Encoding]::UTF8.GetBytes($sig)))
$clean = -not (Test-Path $stamp) -or ((Get-Content $stamp -Raw).Trim() -ne $sigHash)
if ($clean) {
    Write-Host "Sources changées depuis le dernier build : compilation complète."
    & $cmake --build $Build --config Release --parallel --clean-first
} else {
    & $cmake --build $Build --config Release --parallel
}
if ($LASTEXITCODE -ne 0) { Fail "Compilation en échec." }
Set-Content -Path $stamp -Value $sigHash

$exe = Join-Path $Build 'Diligence_artefacts\Release\Diligence.exe'
if (-not (Test-Path $exe)) { Fail "Diligence.exe introuvable après la compilation." }

if (-not $SkipTests) {
    & (Join-Path $Build 'DiligenceTests_artefacts\Release\DiligenceTests.exe')
    if ($LASTEXITCODE -ne 0) { Fail "Des tests automatiques échouent : installateur non produit." }
}

# ------------------------------------------------------------------------------
Step "4/5  Plugin OBS"
$obsPluginDir = $null
$obsRoot = $null

function Test-ObsRoot($dir) { $dir -and (Test-Path (Join-Path $dir 'bin\64bit\obs.dll')) }

# 1. dossier donné en paramètre ; 2. registre ; 3. Program Files ; 4. raccourcis du menu Démarrer / Bureau
if ($ObsDir) {
    if (Test-ObsRoot $ObsDir) { $obsRoot = $ObsDir } else { Write-Host "-ObsDir : bin\64bit\obs.dll introuvable dans $ObsDir" -ForegroundColor Yellow }
}
if (-not $obsRoot) {
    foreach ($key in 'HKLM:\SOFTWARE\OBS Studio', 'HKCU:\SOFTWARE\OBS Studio', 'HKLM:\SOFTWARE\WOW6432Node\OBS Studio') {
        try { $d = (Get-ItemProperty -Path $key -ErrorAction Stop).'(default)'; if (Test-ObsRoot $d) { $obsRoot = $d; break } } catch {}
    }
}
if (-not $obsRoot -and (Test-ObsRoot "$env:ProgramFiles\obs-studio")) { $obsRoot = "$env:ProgramFiles\obs-studio" }
if (-not $obsRoot) {
    $shell = New-Object -ComObject WScript.Shell
    $places = @("$env:ProgramData\Microsoft\Windows\Start Menu\Programs", "$env:APPDATA\Microsoft\Windows\Start Menu\Programs",
                [Environment]::GetFolderPath('Desktop'), "$env:PUBLIC\Desktop")
    foreach ($lnk in (Get-ChildItem -Path $places -Recurse -Filter '*.lnk' -ErrorAction SilentlyContinue)) {
        $target = $shell.CreateShortcut($lnk.FullName).TargetPath
        if ($target -and (Split-Path -Leaf $target) -ieq 'obs64.exe') {
            $d = Split-Path -Parent (Split-Path -Parent (Split-Path -Parent $target))   # ...\bin\64bit\obs64.exe -> racine
            if (Test-ObsRoot $d) { $obsRoot = $d; break }
        }
    }
}
$obsDll = if ($obsRoot) { Join-Path $obsRoot 'bin\64bit\obs.dll' } else { $null }

if ($SkipObs) {
    Write-Host "Plugin OBS ignoré (-SkipObs)."
} elseif (-not $obsDll -or -not (Test-Path $obsDll)) {
    Write-Host "OBS Studio introuvable : plugin OBS non construit." -ForegroundColor Yellow
    Write-Host "  Indiquez son dossier : Construire-installateur.bat -ObsDir ""F:\...\obs-studio"" (celui qui contient bin\64bit)." -ForegroundColor Yellow
} else {
    try {
        # en-têtes de libobs : sources d'OBS de la même version majeure (lecture seule)
        $obsVersion = (Get-Item $obsDll).VersionInfo.ProductVersion
        if (-not $obsVersion) { $obsVersion = (Get-Item (Join-Path $obsRoot 'bin\64bit\obs64.exe')).VersionInfo.ProductVersion }
        $obsTag = ($obsVersion -split '[^0-9.]')[0]
        Write-Host "OBS Studio $obsTag trouvé : $obsRoot"
        $obsSrc = Join-Path $Deps "obs-studio-$obsTag"
        if (-not (Test-Path (Join-Path $obsSrc 'libobs\obs-module.h'))) {
            & git clone --depth 1 --branch $obsTag --filter=blob:none --sparse https://github.com/obsproject/obs-studio.git $obsSrc
            if ($LASTEXITCODE -ne 0) { throw "téléchargement des sources d'OBS $obsTag impossible" }
            & git -C $obsSrc sparse-checkout set libobs
        }

        # bibliothèque d'import obs.lib fabriquée à partir de obs.dll (outils dumpbin / lib de Visual Studio)
        $msvc = Get-ChildItem (Join-Path $vsPath 'VC\Tools\MSVC') | Sort-Object Name -Descending | Select-Object -First 1
        $bin = Join-Path $msvc.FullName 'bin\Hostx64\x64'
        $obsLibDir = Join-Path $Build 'obs-lib'
        New-Item -ItemType Directory -Force -Path $obsLibDir | Out-Null
        $exports = & (Join-Path $bin 'dumpbin.exe') /nologo /exports $obsDll
        $names = $exports | ForEach-Object { if ($_ -match '^\s+\d+\s+[0-9A-F]+\s+[0-9A-F]+\s+(\S+)') { $Matches[1] } }
        if (-not $names) { throw "aucune fonction exportée lue dans obs.dll" }
        $def = Join-Path $obsLibDir 'obs.def'
        @('LIBRARY obs', 'EXPORTS') + $names | Set-Content -Encoding ascii $def
        & (Join-Path $bin 'lib.exe') /nologo "/def:$def" /machine:x64 "/out:$(Join-Path $obsLibDir 'obs.lib')"
        if ($LASTEXITCODE -ne 0) { throw "création de obs.lib en échec" }

        $obsBuild = Join-Path $Build 'obs-plugin'
        & $cmake -S (Join-Path $Root 'obs-plugin') -B $obsBuild -G 'Visual Studio 17 2022' -A x64 `
            "-DLIBOBS_INCLUDE_DIR=$((Join-Path $obsSrc 'libobs') -replace '\\','/')" "-DLIBOBS_LIB=$((Join-Path $obsLibDir 'obs.lib') -replace '\\','/')"
        if ($LASTEXITCODE -ne 0) { throw "configuration CMake du plugin en échec" }
        & $cmake --build $obsBuild --config Release
        if ($LASTEXITCODE -ne 0) { throw "compilation du plugin en échec" }
        $obsPluginDir = Join-Path $obsBuild 'Release'
        Write-Host "Plugin OBS : $obsPluginDir\diligence-obs.dll" -ForegroundColor Green
    } catch {
        Write-Host "Plugin OBS non construit : $_ (l'installateur sera produit sans lui)." -ForegroundColor Yellow
        $obsPluginDir = $null
    }
}

# ------------------------------------------------------------------------------
Step "4b/5  Pilote virtuel Diligence ASIO (Ableton / DAW)"
$asioDriverDir = $null
try {
    $asioBuild = Join-Path $Build 'asio-driver'
    & $cmake -S (Join-Path $Root 'asio-driver') -B $asioBuild -G 'Visual Studio 17 2022' -A x64
    if ($LASTEXITCODE -eq 0) {
        & $cmake --build $asioBuild --config Release
        if ($LASTEXITCODE -eq 0 -and (Test-Path (Join-Path $asioBuild 'Release\diligence-asio.dll'))) {
            $asioDriverDir = Join-Path $asioBuild 'Release'
            Write-Host "Pilote Diligence ASIO : $asioDriverDir\diligence-asio.dll" -ForegroundColor Green
        }
    }
} catch {
    Write-Host "Pilote Diligence ASIO non construit : $_" -ForegroundColor Yellow
}

# ------------------------------------------------------------------------------
Step "5/5  Installateur"
$version = (Select-String -Path (Join-Path $Root 'CMakeLists.txt') -Pattern 'project\(Diligence VERSION ([0-9.]+)').Matches[0].Groups[1].Value
$isccArgs = @("/DAppVersion=$version", "/DBuildDir=$(Split-Path -Parent $exe)", "/O$SetupDir")
if ($obsPluginDir) { $isccArgs += "/DObsPluginDir=$obsPluginDir"; $isccArgs += "/DObsRootDir=$obsRoot" }
if ($asioDriverDir) { $isccArgs += "/DAsioDriverDir=$asioDriverDir" }
& $iscc @isccArgs (Join-Path $PSScriptRoot 'Diligence.iss')
if ($LASTEXITCODE -ne 0) { Fail "Inno Setup a échoué." }

$setup = Join-Path $SetupDir "Diligence-Setup-$version.exe"
Write-Host "`nTERMINÉ : $setup" -ForegroundColor Green
Write-Host "C'est ce fichier qu'on télécharge et qu'on lance : il installe Diligence, VB-Cable et le plugin OBS."
