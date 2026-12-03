[← Retour au README](../README.md) · [Guide](GUIDE.md) · [Fonctionnalités](FONCTIONNALITES.md) · [Développement](DEVELOPPEMENT.md)

# Fonctionnalités de Diligence

### 🎚️ 1. Console de Mixage & Traitement DSP Temps Réel
- **16 tranches d'entrée matérielles** (Micros 1–8, Lignes 9–16) + **8 Bus/Groupes stéréo nommés** + **Bus Master stéréo**.
- **Couplage Stéréo (`LINK`)** par paire (1–2, 3–4…) : la voie paire suit automatiquement les réglages et la chaîne FX de la voie impaire, et le panoramique bascule en mode balance.
- **Chaînes d'effets (FX) modulaires façon Reaper** sur chaque tranche et chaque groupe :
  - **Égaliseur 4 bandes (filtres RBJ Biquad)** avec visualisation de la courbe de réponse en temps réel :
    - *Low Shelf* (±12 dB, 32 Hz – 1,6 kHz)
    - *Low-Mid Peak* (±12 dB, 32 Hz – 16 kHz, Q 0,25 – 16)
    - *High-Mid Peak* (±12 dB, 32 Hz – 16 kHz, Q 0,25 – 16)
    - *High Shelf* (±12 dB, 1,7 kHz – 18 kHz)
  - **Compresseur dynamique intégré** : Seuil (*Threshold* -32 à 0 dB), Ratio (1:1 à 20:1), Attaque (2 à 200 ms), Relâchement (10 à 1000 ms), Gain de compensation (0 à +20 dB) et vu-mètre de réduction de gain (`GR`).
  - **Hôte de plugins VST3 intégré** : chargez vos plugins VST3 favoris (réducteurs de bruit, gates, réverbes, égaliseurs tiers) dans l'ordre souhaité avec bypass individuel et sauvegarde complète de l'état dans la session.
- **Gestion Mono / Stéréo avancée (`v0.13` – `v0.15`)** :
  - Bouton **`MONO`** sur chaque tranche et chaque groupe pour forcer la chaîne d'effets en mono (corrige automatiquement les plugins VST3 qui ne traitent que le canal gauche sur une source mono).
  - Une voie mono équipée d'un plugin stéréo conserve son image gauche/droite (le pan agit comme une balance).
  - Choix **`FX` / `SANS` (ou `BRUT` / `FX`)** et **`ST` / `MONO`** individuellement sur **chaque envoi** (pré-fader avec/sans effets de la voie, ou post-fader).
- **Affichage sur mesure** : masquez ou affichez individuellement les voies Micros, Lignes ou Groupes d'un simple clic droit ou via le menu `Affichage`.

### 🔀 2. Double Approche du Routage : Vue « GROUPES » & Vue « GRILLE »
- **Vue GROUPES (intuitive par cartes de flux)** :
  - Chaque groupe est représenté par une carte verticale : **`REÇOIT`** (sources : voies physiques, applications Windows, micros virtuels, autres groupes sans boucle) ➔ **`VOLUME & FX`** (chaîne d'effets, fader, mute, vu-mètres L/R) ➔ **`ENVOIE VERS`** (sorties physiques TASCAM, VB-Cable, haut-parleurs Windows, plugin OBS).
  - Boutons rapides sur chaque liaison : **`FX / SANS`** (ou **`BRUT / FX`** sur une entrée directe `IN n`), **`ST / MONO`**, réglage du gain par point et suppression en un clic.
- **Vue GRILLE (matrice 66 × 40 façon VB-Matrix)** :
  - Mode **STÉRÉO** (patch L/R en un seul clic) ou **MONO (L / R)** canal par canal, avec familles repliables.
  - Réglage continu du gain à la souris sur chaque point de croisement (**-60 dB à +12 dB**), peinture rapide par glisser-déposer, menu contextuel de gains prédéfinis.
  - Intégration directe des lignes **VBMatrix In 1..8** et colonnes **VBMatrix Out 1..8** dans la grille unique de Diligence.

### 🪟 3. Capture d'Applications Windows & Pont Horloge (`ClockBridge`)
- **Capture directe par processus (WASAPI Process Loopback)** :
  - Captez le son de n'importe quelle application Windows (Discord, Firefox/Chrome, jeu, Spotify) sur **tout son arbre de processus** (processus parent + processus enfants, idéal pour Discord ou les navigateurs) sans passer par un câble virtuel.
  - Suit automatiquement l'application si elle est fermée puis relancée.
- **Capture « Applis par défaut + sons Windows »** :
  - Permet de router toutes les applications non assignées et les sons système Windows dans un groupe dédié via un slot `VBMatrix In`, `VB-Cable` ou une sortie physique en loopback, avec protection automatique contre les boucles de rétroaction (feedback).
- **Mélangeur de sorties d'applications intégré** :
  - Le bandeau repliable **APPLIS WINDOWS** sous la grille permet d'assigner la sortie Windows de chaque application ouverte (exactement comme le mélangeur de volume de Windows 10/11), sauvegardé dans votre session.
- **16 Entrées & 16 Sorties Windows externes avec resynchronisation** :
  - 8 slots **VBMatrix 1..8** fixes (renommables) + 8 slots libres pour n'importe quel micro USB, casque, sortie optique/HDMI ou **VB-Cable**.
  - Chaque entrée/sortie externe traverse un **pont d'horloge (`ClockBridge`)** avec FIFO sans verrou et rééchantillonnage adaptatif : vos périphériques Windows tournent à leur fréquence native (ex. 48 kHz) même si votre moteur ASIO est à 44,1 kHz ou 96 kHz, sans clic ni dérive dans le temps.
- **Alignement automatique de Windows sur Diligence** :
  - Option *« Windows suit Diligence »* : aligne en tâche de fond le format par défaut des périphériques virtuels sur la fréquence d'échantillonnage de Diligence, règle les volumes VBMatrix à 100 % non-muets, et restaure automatiquement les noms Windows des périphériques VAIO s'ils ont été réinitialisés par une mise à jour Windows.

### 🤝 4. Pilotage Transparent de VB-Audio Matrix
- **Gestion autonome** : Diligence peut lancer **VB-Matrix** de manière invisible au démarrage, corriger sa configuration pour l'empêcher de monopoliser le pilote ASIO de votre interface, synchroniser son horloge interne, appliquer toute votre grille de patch (VAIO 1..8 et VASIO-8 à VASIO-512) via fichier de configuration et commandes `VBAN-TEXT`, puis le fermer proprement lorsque vous quittez Diligence.

### 🎥 5. Plugin Natif OBS Studio (`diligence-obs.dll`)
- **Zéro câble virtuel, zéro latence supplémentaire** : Diligence publie le flux audio post-fader de ses 8 bus stéréo en **mémoire partagée Windows** (`BusShare`).
- Dans OBS Studio (28+), ajoutez simplement une source **`Diligence (bus audio)`**, sélectionnez le groupe désiré (*Stream*, *Casque*, *Discord*, *Musique*…) et assignez chaque groupe sur une piste audio VOD/Stream séparée (pistes 1 à 6).

### 🎹 6. Contrôle MIDI Universel (`MIDI Learn`)
- **Assignation instantanée** : clic droit sur n'importe quel fader, panoramique, bouton (`M`, `S`, `Ø`, `LNK`, `MONO`) ou paramètre d'EQ/Compresseur ➔ **MIDI Learn** ➔ bougez un contrôle sur votre surface MIDI (ex. M-Audio Oxygen 49, contrôleur DIY).
- **Support complet** : Control Change (CC) absolus, encodeurs relatifs (Complément à 2, Sign Magnitude, Binary Offset), Notes (mode Momentané ou Bascule/Toggle) et Pitch Bend.
- **Branchement à chaud (Hot-Plug)** : ouverture automatique de tous les contrôleurs MIDI connectés, reconnexion automatique toutes les 3 secondes si un périphérique était temporairement occupé par un autre logiciel, et témoin lumineux d'activité MIDI dans la barre supérieure.

### 💾 7. Configurations Nommées, Ergonomie & Diagnostic
- **Système de Configurations (Snapshots / Presets)** : enregistrez, chargez, renommez, exportez et importez différentes configurations complètes (mixage, chaînes FX/VST3, routage, applis, MIDI) en un clic depuis la pastille **`CONFIG ▾`** de la barre supérieure sans interrompre l'interface audio ASIO.
- **Interface moderne et personnalisable** :
  - Fenêtre sans bordure Windows avec écran de démarrage animé, transitions fluides et mise à l'échelle vectorielle (**Zoom `Ctrl +` / `Ctrl -` / `Ctrl 0`** ou *Paramètres → Affichage*).
  - **Barre `INFO` au survol** (façon *Ableton Info View*) décrivant le rôle de chaque contrôle sous le curseur.
  - Intégration dans la **zone de notification Windows (System Tray)** : réduction ou fermeture vers la barre des tâches et option de lancement automatique au démarrage de Windows.
- **Diagnostic matériel & journalisation** :
  - Détection automatique d'une panne du service audio Windows (`0x800706CC`), détecteur de blocage d'interface, outil d'inspection du pilote TASCAM (`DriverProbe`), et journaux détaillés dans `%APPDATA%\Diligence\diligence.log`.

---
