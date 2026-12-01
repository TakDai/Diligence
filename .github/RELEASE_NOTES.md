## Nouveautés de Diligence v0.20.0

- **Périphérique audio virtuel « Diligence ASIO » (Ableton Live / Reaper / FL Studio…)** :
  - Nouveau pilote ASIO 64 bits installé et enregistré automatiquement (`Diligence ASIO`) avec 8 sorties DAW → Diligence et 8 entrées DAW ← Diligence, sans dépendre de VB-Matrix ni VB-Cable.
  - Menu direct dans **Groupes → Ajouter une source → Ableton / DAW — direct (« Diligence ASIO »)**.
- **Grille de routage & VB-Matrix synchronisés** :
  - La Grille n'affiche désormais que les slots VB-Matrix (`VAIO`, `VASIO`, `VBAN`…) activés dans **Paramètres → VB-Matrix / VASIO**.
  - Synchronisation complète vers VB-Matrix en VBAN-TEXT et dans son fichier XML, avec boutons de renvoi du patch, redémarrage et désactivation des slots inutilisés.
  - En-têtes figés au défilement, libellés redimensionnables et info-bulles explicites sur les cases grisées non patchables.
- **VBAN réseau natif intuitif** :
  - Nouvelle interface visuelle par cartes dans **Paramètres → VBAN réseau** avec affichage de l'adresse IP locale, boutons `+ Recevoir` / `+ Envoyer`, état en direct et bouton **`Brancher…`** vers un Groupe ou depuis le Master / un Bus.
- **Adaptation universelle à tout matériel & installateur modulaire** :
  - Détection automatique de n'importe quelle interface ASIO physique, adaptation aux noms et au nombre de voies du pilote, et suppression des références figées à un modèle unique.
  - VB-Cable décoché par défaut dans l'installateur + sélection optionnelle d'outils VB-Audio et de plugins VST3 gratuits.
