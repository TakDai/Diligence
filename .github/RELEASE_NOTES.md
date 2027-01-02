## Nouveautés de Diligence v1.1.0-beta.1

### 1. Monitoring très basse latence (Retour casque direct)
- **Bouton `MON` sur chaque voie de la console** : envoie directement votre micro ou instrument vers le retour casque sans passer par les bus ni buffers intermédiaires (zéro allocation / zéro verrou dans le thread audio).
- **Panneau `RETOUR` dédié** dans la console (à côté du Master) :
  - Sélecteur de paire de sorties physiques (`Out 1-2`, `Out 3-4`…) sauvegardé dans la session.
  - Mode **`PRÉ-FX`** (par défaut, 0 ms de latence d'effets) ou **`POST-FX`** (après EQ / compresseur / plugins).
  - Boutons **`DIM`** (−15 dB), **`MUTE`**, fader de volume dédié et **pastille de latence aller-retour en temps réel** (en `ms`).

### 2. Refonte complète — Direction Artistique Seeworld & `diligence.seeworld.fr`
- **Typographie officielle** : police **Glacial Indifference** (Regular & Bold, licence OFL) embarquée dans l'exécutable.
- **Palette officielle Seeworld / Diligence** : fond `#201313`, cartes `#0e0e10` aux coins arrondis `12 px` avec bordures pointillées et filet corail `#ffb7b5`, boutons pilules pointillés → pleins au survol.
- **Thème Nuit / Jour en direct** : basculez entre **Nuit (Seeworld)** et **Jour (Seeworld)** sans redémarrer dans *Paramètres → Affichage*.
- **Logo géométrique officiel** (les 3 faders dans un carré arrondi) unifié dans la barre supérieure, l'écran de démarrage et le **MegaDock OBS** (CSS également aligné sur Seeworld).

### 3. Organisation communautaire GitHub & Forge auto-hébergée
- **Branches par catégorie de fonctionnalités** : `main` (stable), `develop` (intégration), `feat/audio-*`, `feat/ui-*`, `feat/routing-*`, `feat/obs-*`, `feat/network-*`, `feat/device-*`, `fix/*`, `docs/*`, `ci/*`, `release/*`.
- **Documentation & templates** : `README.md`, `CONTRIBUTING.md`, `.github/PULL_REQUEST_TEMPLATE.md`, `CHANGELOG.md` et guide dédié `docs/FORGE-AUTOHEBERGEE.md` (Gitea / Forgejo + miroir GitHub + Actions Runner).
- **CI multi-branches** : les workflows Windows et Linux tournent désormais automatiquement sur `main`, `develop` et `feat/**`, et les labels Seeworld (`area:audio`, `area:ui`, `area:routing`, `area:obs`, `area:network`, `area:device`, `bon-premier-ticket`, `aide-bienvenue`) sont configurés.
