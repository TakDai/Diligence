## Nouveautés de Diligence v1.1.0-beta.3

### Volume individuel par monitor (Retour casque très basse latence)
- **Potard de volume Monitor sur chaque voie de la console** : juste à côté du bouton **`MON`**, un potard rotatif dédié permet de doser précisément le niveau de chaque micro ou instrument dans votre retour casque (de `−∞` à `+12 dB`), indépendamment du fader de mix principal et du volume global `RETOUR`.
- **Confort d'utilisation** :
  - Bulle dB affichée en direct pendant le réglage, double-clic = remise à `0.0 dB`.
  - Assignable en **MIDI Learn** par clic droit et sauvegardé automatiquement dans la session (`chXX.monitor.level`).
  - Lissage de gain individuel par voie dans le moteur audio (aucun clic ni bruit de commutation lors du réglage ou à l'activation/coupure de `MON`).

### Inclut toutes les nouveautés de `v1.1.0-beta.1` et `v1.1.0-beta.2`
- **Routage sélectif vers OBS Studio** : fin de l'attribution automatique — choisissez explicitement quels groupes vont vers OBS (*Groupes → `+ Envoyer vers…`* ou *Console → `ENVOI ▾`*).
- **Monitoring très basse latence** : panneau **`RETOUR`** avec `PRÉ-FX` / `POST-FX`, `DIM` (−15 dB), `MUTE`, volume global et pastille de latence temps réel.
- **Refonte complète Seeworld & `diligence.seeworld.fr`** : police **Glacial Indifference**, thème **Nuit / Jour** en direct, logo géométrique officiel et MegaDock OBS.
- **Organisation communautaire** : branches par catégorie de fonctionnalités (`develop`, `feat/*`), documentation et forge auto-hébergée.
