## Nouveautés de Diligence v1.0.1-beta.5

- **En-tête des cartes de groupes** : libellé `GROUPE N` désormais ancré à `10 px` à gauche du bouton `−` (plus aucun collage/chevauchement) et `6 px` d'espace entre les boutons `−` et `×`.
- **Inclut toutes les corrections d'espacement de `v1.0.1-beta.4`** :
  - **Onglets principaux (`CONSOLE`, `MATRICE`, `PARAMÈTRES`) et sous-onglets (`GROUPES`, `GRILLE`)** : suppression du chevauchement de `-16 px`, remplacé par un espacement propre de `6 px`.
  - **Barre d'outils de la Grille** : tous les boutons (`Stéréo`, `Mono`, `Tout replier`, `Tout déplier`, `Masquer inutilisés`, `Réinitialiser`, `Direct`, `Tout effacer`) sont maintenant espacés proprement (`6 px` / `14 px`, hauteur `28 px`).
  - **Console (`MixerView`)** :
    - Correction du compteur trompeur `56 masqués` (qui comptait les emplacements de groupes supprimés) et du menu `AFFICHAGE ▾` / bouton `Tout afficher`.
    - Voies élargies (`68 px`), groupes élargis (`74 px`), et espacement `4 px` entre les boutons `Ø`/`MONO`, `SOLO`/`MUTE`, `MUTE`/`MONO` et `8 px` sur la barre d'affichage.
  - **Groupes (`FlowView`)** : cartes élargies à `324 px` avec lignes à `28 px` pour que les noms, détails et pastilles `ST/MONO`, `FX`, `dB` et `×` respirent sans se chevaucher ; boutons `−/+` et `×` espacés proprement ; barre d'outils élargie avec `10 px` d'écart.
  - **Paramètres** : marges et largeurs de boutons élargies sur tous les onglets (Audio, Session, Plugins, Journal, TASCAM) et boutons **VB-Matrix / VASIO** répartis sur 2 lignes nettes pour ne jamais déborder sur écran compact.
  - **Texte des boutons** (`Controls.cpp`) : marge intérieure horizontale de `6 px` sur tous les boutons standards pour que le texte ne touche plus les bords.
