# Publier une version de Diligence

La compilation, l'installateur, la version portable et la release GitHub sont faits par la CI (`.github/workflows/build-windows.yml`) à chaque tag `v*`.

## Version stable

1. Mettre le numéro dans `CMakeLists.txt` : `project(Diligence VERSION 1.0.0 …)`.
2. Compléter `CHANGELOG.md` (section de la version).
3. Fusionner sur `main`, puis créer le tag : `git tag v1.0.0 && git push origin v1.0.0`.

La release contient `Diligence-Setup-1.0.0.exe`, `Diligence-Portable-1.0.0.zip` et `SHA256SUMS`. Tous les utilisateurs (canaux Stable et Bêta) se voient proposer la mise à jour.

## Pré-version (canal Bêta)

Même numéro dans `CMakeLists.txt`, mais un tag avec un tiret : `v1.0.0-beta.1`, `v1.0.0-beta.2`, `v1.0.0-rc.1`…

- La release est marquée « pré-version » sur GitHub.
- Seuls les utilisateurs du canal **Bêta** (Paramètres → Session → Canal de mise à jour) la reçoivent.
- La version affichée dans Diligence garde le suffixe (`1.0.0-beta.2`), et la version stable `1.0.0` la remplacera ensuite automatiquement.
- La CI refuse un tag dont les numéros ne correspondent pas à `CMakeLists.txt`.

Conseil : publier d'abord en bêta, attendre quelques jours sans régression, puis taguer la version stable.

## Version portable

Archive `.zip` produite par la CI : l'exe, les profils, la licence et un fichier `Diligence.portable`. Tant que ce fichier est à côté de `Diligence.exe`, toutes les données vont dans le sous-dossier `data\` (voir `Source/Core/AppInfo.h`).

## winget

Après une version stable, voir [packaging/winget/README.md](../packaging/winget/README.md).

## Page Patreon

Quand la page existe, renseigner son adresse à deux endroits :
- `Source/Core/AppInfo.h` : `patreonUrl` (affiche le bouton **Soutenir** et la carte Patreon de la page À propos) ;
- `.github/FUNDING.yml` : décommenter `patreon: NomDeLaPage` (bouton **Sponsor** de GitHub).
