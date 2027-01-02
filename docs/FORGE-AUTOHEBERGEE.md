# Forge auto-hébergée (Forgejo / Gitea) & miroir GitHub

Diligence est conçu pour fonctionner aussi bien sur **GitHub** (`https://github.com/TakDai/Diligence`) que sur une **forge Git auto-hébergée** (Forgejo, Gitea ou GitLab), afin de permettre le développement communautaire indépendant tout en gardant la distribution automatique sur GitHub Releases.

---

## 1. Stratégie de branches commune aux deux forges

| Branche | Protection recommandée | Usage |
| --- | --- | --- |
| `main` | Protégée (PR obligatoire + CI verte, pas de force-push) | Versions stables et tags `vX.Y.Z` |
| `develop` | Protégée (PR obligatoire + CI verte) | Intégration des branches de features, pré-versions `vX.Y.Z-beta.N` |
| `feat/<domaine>-<nom>` | Libre pour les contributeurs | Une branche dédiée par fonctionnalité (`feat/audio-*`, `feat/ui-*`, `feat/routing-*`, `feat/obs-*`, `feat/network-*`, `feat/device-*`) |
| `fix/<zone>-<nom>` | Libre pour les contributeurs | Correctif ciblé mergé dans `develop` |
| `release/vX.Y.Z` | Mainteneurs | Préparation d'une version stable vers `main` |

---

## 2. Configurer le miroir sur Forgejo / Gitea

### Option A — Forge auto-hébergée en dépôt principal + Push Mirror vers GitHub (recommandé)
1. Créez le dépôt `Diligence` sur votre instance Forgejo / Gitea en important `https://github.com/TakDai/Diligence`.
2. Dans **Paramètres du dépôt → Dépôt → Paramètres de miroir → Ajouter un miroir Push** :
   - **URL distante** : `https://github.com/TakDai/Diligence.git`
   - **Authentification** : jeton GitHub (PAT fine-grained avec droits `Contents: Read & Write` sur `TakDai/Diligence`).
   - Cochez **Synchroniser lors d'un commit** (les branches `main`, `develop`, `feat/*` et les tags `v*` sont automatiquement répliqués sur GitHub, ce qui déclenche aussi les builds Windows/Linux GitHub Actions).
3. Renseignez l'URL publique de votre forge dans `Source/Core/AppInfo.h` (`forgeUrl`).

### Option B — GitHub en dépôt principal + Pull Mirror sur Forgejo / Gitea
1. Sur Forgejo / Gitea, choisissez **Nouvelle migration → GitHub**, cochez **Ce dépôt sera un miroir**.
2. Intervalle recommandé : `10m` ou synchronisation instantanée via Webhook GitHub.

---

## 3. Runners CI sur Forgejo / Gitea Actions

Les workflows dans `.github/workflows/` sont directement compatibles avec **Forgejo Actions** et **Gitea Actions** :
- `tests-linux.yml` tourne sur n'importe quel runner Linux Docker (`ubuntu-latest`) avec `ninja`, `cmake` et les bibliothèques X11/ALSA/FreeType.
- `build-windows.yml` nécessite un runner Windows x64 avec Visual Studio 2022 Build Tools et Inno Setup (ou reste exécuté automatiquement sur GitHub Actions lors du push mirror des tags `v*`).

## 4. Synchroniser les labels communautaires

Pour créer les labels standardisés (couleurs Seeworld) sur GitHub via `gh` :

```bash
gh label create "area:audio"         --color "ffb7b5" --description "Moteur DSP, monitoring basse latence, ASIO" --force
gh label create "area:ui"            --color "cdc3fe" --description "Interface, DA Seeworld, ergonomie, traductions" --force
gh label create "area:routing"       --color "f1d66e" --description "Matrice, groupes, VB-Matrix, Applis Windows" --force
gh label create "area:obs"           --color "9fd2ff" --description "Plugin OBS Studio et MegaDock" --force
gh label create "area:network"       --color "92e0b6" --description "VBAN réseau, filtrage Whitelist/Blacklist" --force
gh label create "area:device"        --color "ffbb92" --description "Profils JSON d'interfaces audio" --force
gh label create "bon-premier-ticket" --color "5fd08d" --description "Idéal pour une première contribution" --force
gh label create "aide-bienvenue"     --color "f2b84b" --description "Contribution communautaire bienvenue" --force
```
