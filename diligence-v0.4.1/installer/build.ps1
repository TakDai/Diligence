<#
  Construit Diligence et son installateur Windows, de A à Z.

  Utilisation : double-cliquer sur Construire-installateur.bat (ou lancer ce script dans PowerShell).
  Résultat    : dist\Diligence-Setup-<version>.exe  (à distribuer : il installe tout le reste)

  Le script :
    1. installe ce qui manque via winget (Build Tools Visual Studio C++, CMake, Git, Inno Setup) ;
    2. télécharge le SDK ASIO de Steinberg (après acceptation de sa licence) dans installer\deps ;
    3. compile Diligence en Release avec ASIO, lance les tests ;
    4. compile l'installateur avec Inno Setup.

  Options :
    -AcceptAsioLicense   accepte la licence du SDK ASIO sans la question
    -SkipTests           ne lance pas les tests automatiques
    -BuildDir <dossier>  dossier de compilation (par défaut C:\DiligenceBuild, hors du dossier source :
                         évite que OneDrive synchronise des milliers de fichiers temporaires)
    -SetupDir <dossier>  où déposer l'installateur produit (par défaut <source>\dist)
#>
param(
    [switch]$AcceptAsioLicense,
    [switch]$SkipTests,
    [string]$BuildDir = (Join-Path $env:SystemDrive 'DiligenceBuild'),
    [string]$SetupDir = ''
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
Step "1/4  Outils de compilation"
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
Step "2/4  SDK ASIO de Steinberg"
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
Step "3/4  Compilation de Diligence (Release, ASIO)"
& $cmake -S $Root -B $Build -G 'Visual Studio 17 2022' -A x64 "-DASIO_SDK_DIR=$($asioDir -replace '\\','/')"
if ($LASTEXITCODE -ne 0) { Fail "Configuration CMake en échec." }
& $cmake --build $Build --config Release --parallel
if ($LASTEXITCODE -ne 0) { Fail "Compilation en échec." }

$exe = Join-Path $Build 'Diligence_artefacts\Release\Diligence.exe'
if (-not (Test-Path $exe)) { Fail "Diligence.exe introuvable après la compilation." }

if (-not $SkipTests) {
    & (Join-Path $Build 'DiligenceTests_artefacts\Release\DiligenceTests.exe')
    if ($LASTEXITCODE -ne 0) { Fail "Des tests automatiques échouent : installateur non produit." }
}

# ------------------------------------------------------------------------------
Step "4/4  Installateur"
$version = (Select-String -Path (Join-Path $Root 'CMakeLists.txt') -Pattern 'project\(Diligence VERSION ([0-9.]+)').Matches[0].Groups[1].Value
& $iscc "/DAppVersion=$version" "/DBuildDir=$(Split-Path -Parent $exe)" "/O$SetupDir" (Join-Path $PSScriptRoot 'Diligence.iss')
if ($LASTEXITCODE -ne 0) { Fail "Inno Setup a échoué." }

$setup = Join-Path $SetupDir "Diligence-Setup-$version.exe"
Write-Host "`nTERMINÉ : $setup" -ForegroundColor Green
Write-Host "C'est ce fichier qu'on télécharge et qu'on lance : il installe Diligence et VB-Cable."
