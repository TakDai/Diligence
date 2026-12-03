# Publier Diligence dans winget

Une fois une version **stable** publiée sur GitHub (tag `vX.Y.Z` sans tiret), Diligence peut être proposé dans [winget](https://learn.microsoft.com/windows/package-manager/), le gestionnaire de paquets de Windows. Les utilisateurs l'installent alors avec :

```powershell
winget install TakDai.Diligence
```

## Première publication

1. Sur un PC Windows, générer les manifestes :
   ```powershell
   ./packaging/winget/New-WingetManifests.ps1 -Version 1.0.0 -Publisher "Nom d'éditeur"
   ```
2. Les vérifier : `winget validate --manifest packaging/winget/out/manifests/t/TakDai/Diligence/1.0.0`
3. Tester l'installation locale : `winget install --manifest <même dossier>` (activer d'abord `winget settings --enable LocalManifestFiles`).
4. Forker [microsoft/winget-pkgs](https://github.com/microsoft/winget-pkgs), copier le dossier `manifests/t/TakDai/Diligence/1.0.0` au même endroit, puis ouvrir une pull request. Les robots de Microsoft valident l'installateur (compte une à trois journées).

## Versions suivantes

Même chose avec le nouveau numéro, ou plus simplement avec l'outil officiel :

```powershell
wingetcreate update TakDai.Diligence --version 1.0.1 --urls https://github.com/TakDai/Diligence/releases/download/v1.0.1/Diligence-Setup-1.0.1.exe --submit
```

Les pré-versions (`v1.0.0-beta.2`) ne vont pas dans winget : elles restent sur le canal Bêta de la mise à jour intégrée.

Un installateur signé (SignPath) évite les avertissements SmartScreen lors de la validation, mais n'est pas obligatoire.
