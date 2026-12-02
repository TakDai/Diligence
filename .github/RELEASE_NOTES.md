## Nouveautés de Diligence v0.20.6

- **Multi-interface audio simultané** :
  - Nouvelle section **Interfaces audio secondaires (Multi-interface simultané)** directement dans **Paramètres → Interface audio**.
  - Permet d'activer en 1 clic plusieurs interfaces audio matérielles en même temps (ex. TASCAM ASIO + micro USB, casque USB/Bluetooth, seconde carte son, sortie HDMI/Realtek…), synchronisées en temps réel par `ClockBridge` et directement utilisables dans **Groupes** et **Matrice**.
- **Réparation en 1 clic du service audio Windows (`0x800706CC`)** :
  - Nouveau bouton **Réparer service Windows** dans **Paramètres → Interface audio** (et clic direct sur la pastille rouge `Service audio Windows en panne` en haut de la fenêtre) pour redémarrer `AudioEndpointBuilder` + `Audiosrv` et rouvrir immédiatement toutes les entrées/sorties Windows sans redémarrer le PC.
  - VB-Matrix évite désormais de choisir la sortie WDM de la même carte son que le pilote ASIO principal comme maître d'horloge (quand une autre sortie physique existe) pour prévenir les conflits `Audiosrv`.
  - Si le service audio Windows est en panne au démarrage, Diligence laisse la sortie par défaut Windows intacte au lieu de la bloquer sur `VBMatrix In`.
- **Inclut les améliorations v0.20.5** (désactivation réelle des blocs VB-Matrix + onglet **Journal (logs)** dans Paramètres + bouton **Bug** vers GitHub).






