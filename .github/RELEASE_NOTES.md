## Nouveautés de Diligence v1.0.1-beta.2

- **Suppression de groupes & capacité étendue (jusqu'à 64 groupes, sans limite visible)** :
  - Chaque carte de groupe dispose d'un bouton **×** en haut à droite (et d'une option **Supprimer ce groupe** au clic droit dans la Console) : débranche proprement toutes les entrées/sorties, retire les effets et réinitialise le groupe (avec confirmation s'il contient des branchements ou des effets).
  - La capacité du moteur passe à **64 groupes stéréo** simultanés (avec traitement temps réel uniquement sur les groupes actifs : coût CPU nul pour les emplacements libres), et le bouton **+ Nouveau groupe** n'affiche plus de plafond bloquant.
  - Migration automatique des anciennes sessions v4–v7 vers v8.
- **Rangement clarifié des menus « Reçoit » et « Envoie vers »** :
  - **Reçoit (sources)** organisé en 4 sections claires : **Applis Windows**, **Console & Interface audio**, **Périphériques & Micros Windows**, **Ableton / DAW** (avec sous-menus automatiques dès qu'une liste dépasse 6 éléments).
  - **Envoie vers (destinations)** organisé par priorité : **Sorties de l'interface** et **Casques & Sorties Windows** en accès direct en 1 clic, **Autres groupes** filtrés aux groupes actifs, et **VBMatrix Out / In** rangés dans des sous-menus dédiés.
- **Inclut toutes les nouveautés de `v1.0.1-beta.1`** (groupes réduits/agrandis, schéma visuel de câblage, VBAN Whitelist/Blacklist, OBS MegaDock + plugin OBS 32 bus optionnel à l'installation, vumètres synchronisés, démarrage Windows persistant).
