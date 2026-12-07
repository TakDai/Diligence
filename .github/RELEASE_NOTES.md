## Nouveautés de Diligence v1.0.1-beta.3

- **Masquage complet des fonctionnalités désactivées (Paramètres → Modules)** :
  - Ajout des modules **OBS Studio (bus audio + MegaDock)** et **Ableton / DAW** dans **Paramètres → Modules** (en plus de VB-Matrix, VBAN, Applis Windows, MIDI et Diagnostic matériel).
  - Quand un module est désactivé, il disparaît **partout en temps réel** sans redémarrage :
    - **VBAN** : onglet masqué dans Paramètres et aucune mention inutile.
    - **OBS Studio** : ligne OBS retirée des cartes de groupes, nœud OBS retiré du schéma de câblage, section OBS retirée du menu d'envoi de la Console, et bouton OBS MegaDock masqué dans Session.
    - **VB-Matrix** : onglet masqué, sous-menus VBMatrix In/Out et VASIO masqués, lignes/colonnes VB-Matrix masquées dans la Grille, bouton renommage VAIO masqué.
    - **Applis Windows** : section Applis masquée dans le menu « Reçoit », bandeau Applis masqué dans la Grille.
    - **Ableton / DAW** : section DAW masquée dans le menu « Reçoit ».
    - **MIDI** : pastille MIDI masquée en haut (espace récupéré), onglet MIDI masqué, et « MIDI Learn » masqué du clic droit sur les faders/boutons.
- **Corrections graphiques & finitions design** :
  - **Couleurs de boutons personnalisées corrigées** dans `DiligenceLookAndFeel` : les boutons d'action (`+ Nouveau groupe`, `OBS MegaDock`, `×` supprimer rouge, `Bug`, `Soutenir`) affichent désormais bien leur vraie couleur d'accent et un contraste net.
  - **Barre du haut (`HeaderBar`)** : correction du chevauchement potentiel des pastilles d'état avec le bouton `Soutenir`, et récupération automatique de l'espace quand MIDI est masqué.
  - **Cartes de groupes réduites** : élargies à `112 px` pour une lisibilité parfaite du nom, des boutons `− / +` et `×`, du Mute, du fader et des vumètres stéréo.
  - **Schéma de câblage** : affiche désormais jusqu'à **10 éléments par colonne** (au lieu de 6).
  - **Paramètres → Session** : hauteur ajustée pour éviter toute coupure du bas de page sur écran 768p.
