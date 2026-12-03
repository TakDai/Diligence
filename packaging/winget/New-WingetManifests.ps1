<#
    Génère les 3 fichiers de manifeste winget d'une version publiée de Diligence,
    à partir de l'installateur et du SHA256SUMS attachés à la release GitHub.

    Exemple :
        ./New-WingetManifests.ps1 -Version 1.0.0
    puis soumettre le dossier produit à https://github.com/microsoft/winget-pkgs
    (voir README.md dans ce dossier).

    Les pré-versions (1.0.0-beta.2) ne vont pas dans winget : seul le canal stable y est publié.
#>
param(
    [Parameter(Mandatory = $true)] [string] $Version,
    [string] $Publisher = "Diligence",          # nom d'éditeur affiché par winget (à remplacer par celui choisi pour la V1)
    [string] $OutDir = (Join-Path $PSScriptRoot "out")
)

$ErrorActionPreference = "Stop"
if ($Version -match '-') { throw "winget ne reçoit que les versions stables (pas $Version)." }

$id   = "TakDai.Diligence"
$repo = "https://github.com/TakDai/Diligence"
$exe  = "Diligence-Setup-$Version.exe"
$url  = "$repo/releases/download/v$Version/$exe"

# Empreinte publiée avec la release (même fichier que celui vérifié par la mise à jour automatique)
$sums = (Invoke-WebRequest -UseBasicParsing "$repo/releases/download/v$Version/SHA256SUMS").Content
if ($sums -is [byte[]]) { $sums = [System.Text.Encoding]::ASCII.GetString($sums) }
$line = ($sums -split "`n") | Where-Object { $_ -match "\s\*?$([regex]::Escape($exe))\s*$" } | Select-Object -First 1
if (-not $line) { throw "$exe absent de SHA256SUMS" }
$sha = ($line -split '\s+')[0].ToUpper()

$dir = Join-Path $OutDir "manifests/t/TakDai/Diligence/$Version"
New-Item -ItemType Directory -Force -Path $dir | Out-Null
$schema = "1.6.0"

@"
# yaml-language-server: `$schema=https://aka.ms/winget-manifest.version.$schema.schema.json
PackageIdentifier: $id
PackageVersion: $Version
DefaultLocale: fr-FR
ManifestType: version
ManifestVersion: $schema
"@ | Set-Content -Encoding utf8 (Join-Path $dir "$id.yaml")

@"
# yaml-language-server: `$schema=https://aka.ms/winget-manifest.installer.$schema.schema.json
PackageIdentifier: $id
PackageVersion: $Version
MinimumOSVersion: 10.0.19041.0
InstallerType: inno
Scope: machine
ElevationRequirement: elevatesSelf
UpgradeBehavior: install
Installers:
- Architecture: x64
  InstallerUrl: $url
  InstallerSha256: $sha
ManifestType: installer
ManifestVersion: $schema
"@ | Set-Content -Encoding utf8 (Join-Path $dir "$id.installer.yaml")

@"
# yaml-language-server: `$schema=https://aka.ms/winget-manifest.defaultLocale.$schema.schema.json
PackageIdentifier: $id
PackageVersion: $Version
PackageLocale: fr-FR
Publisher: $Publisher
PublisherUrl: $repo
PublisherSupportUrl: $repo/issues
PackageName: Diligence
PackageUrl: $repo
License: AGPL-3.0-only
LicenseUrl: $repo/blob/main/LICENSE
ShortDescription: Console de mixage et de routage audio tout-en-un pour Windows (ASIO, VST3, capture des applis).
Tags:
- audio
- asio
- mixer
- vst3
- streaming
- obs
ReleaseNotesUrl: $repo/releases/tag/v$Version
ManifestType: defaultLocale
ManifestVersion: $schema
"@ | Set-Content -Encoding utf8 (Join-Path $dir "$id.locale.fr-FR.yaml")

Write-Host "Manifestes écrits dans $dir"
Write-Host "Vérification : winget validate --manifest `"$dir`""
