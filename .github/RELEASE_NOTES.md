## Nouveautés de Diligence v0.20.2

### Correctifs audio critiques (« aucun son »)
- **VB-Matrix / VAIO** : correction d'un bug introduit en v0.20.0 qui pouvait désactiver `VAIO1..8` (`Online = 0`) au chargement d'une ancienne session (coupant le son Windows passant par VB-Matrix). Les slots `VAIO` utilisés par Windows, par la matrice ou par un point actif sont désormais toujours maintenus en ligne.
- **Interface audio principale** : au démarrage, si la session avait enregistré un périphérique virtuel (`VBMatrix In`, `CABLE`, `Diligence ASIO`…) ou un périphérique avec 0 sortie active, Diligence bascule automatiquement sur l'interface ASIO physique ou une vraie sortie audio Windows (jamais sur un câble virtuel).
- **Pont Ableton / DAW (« Diligence ASIO »)** : résolution du timer portée à 1 ms sous Windows (`timeBeginPeriod(1)`) et tampon `ClockBridge` ajusté pour supprimer les sous-remplissages / coupures de son entre Ableton et Diligence.
- **Sécurité sortie par défaut Windows** : Diligence ne bascule plus la sortie par défaut Windows vers `VBMatrix In` si VB-Matrix n'est pas installé.

### Rappel des nouveautés v0.20.x
- Pilote virtuel 64 bits **`Diligence ASIO`** natif (Ableton Live / Reaper / FL Studio…).
- Grille de routage filtrée sur les slots VB-Matrix activés dans **Paramètres → VB-Matrix / VASIO**.
- Interface visuelle par cartes pour le **VBAN réseau natif**.
- Adaptation universelle à tout matériel ASIO & installateur modulaire.

