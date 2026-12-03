<div align="center">

<img src="Resources/icon.png" alt="Diligence Logo" width="110" />

# Diligence

**Console de mixage logicielle basse latence, matrice de routage universelle & hôte VST3 pour Windows**  
*Conçue en C++20 / JUCE 8 / ASIO pour remplacer **Reaper + VB-Audio Matrix Coconut + TASCAM US-16x08 Settings Panel** au sein d'une seule et même application.*

[![Version](https://img.shields.io/badge/version-0.15.3-ff8c00?style=for-the-badge)](https://github.com/TakDai/Diligence/releases/latest)
[![Platform](https://img.shields.io/badge/Windows-10%20%2F%2011%20(x64)-0078D6?style=for-the-badge&logo=windows)](https://github.com/TakDai/Diligence/releases/latest)
[![C++20](https://img.shields.io/badge/C%2B%2B-20-00599C?style=for-the-badge&logo=c%2B%2B)](CMakeLists.txt)
[![JUCE 8](https://img.shields.io/badge/JUCE-8.0.4-8BC34A?style=for-the-badge)](https://juce.com/)
[![Audio](https://img.shields.io/badge/Audio-ASIO%20%7C%20WASAPI%20%7C%20VST3-e91e63?style=for-the-badge)](docs/TASCAM-US16x08.md)
[![Licence](https://img.shields.io/badge/Licence-AGPLv3-blue?style=for-the-badge)](LICENSE)

[**📥 Télécharger l'installateur Windows (`Diligence-Setup-0.15.3.exe`)**](https://github.com/TakDai/Diligence/releases/latest) · [**📖 Tutoriel & Guide d'utilisation**](#-tutoriel--guide-dutilisation-pas-à-pas) · [**🎛️ Fonctionnalités**](#-fonctionnalités-principales) · [**🛠️ Compilation**](#-compilation--développement)

</div>

---

## 🎯 Présentation

**Diligence** est une station de mixage et de routage audio temps réel ultra-basse latence pour Windows. Pensée initialement autour de l'interface **TASCAM US-16x08** (et compatible avec toute interface ASIO/WASAPI), elle unifie trois outils habituellement séparés dans un setup de studio, de streaming ou de création :

1. **Le panneau de contrôle & DSP matériel (`TASCAM Settings Panel`)** : gestion directe de la fréquence d'échantillonnage, de la taille de buffer ASIO, des 16 entrées physiques (8 Micros XLR + 8 Lignes TRS) avec inversion de phase, couplage stéréo (`LINK`), égaliseur paramétrique 4 bandes et compresseur par tranche.
2. **La station de mixage et d'effets (`Reaper`)** : chaînes d'effets **FX par piste et par groupe** (EQ 4 bandes intégré, Compresseur dynamique avec courbe et réduction de gain, et **hébergement de plugins VST3** tiers), 8 groupes/bus stéréo + Master, traitement Mono/Stéréo intelligent, et contrôle **MIDI Learn** complet.
3. **La matrice de routage système & inter-applications (`VB-Audio Matrix / Voicemeeter`)** : capture directe du son de n'importe quelle application Windows (Discord, navigateur, jeux, Spotify) par arbre de processus WASAPI sans boucle, pilotage transparent de **VB-Matrix** en arrière-plan (VAIO 1..8, VASIO), pont d'horloge adaptatif (`ClockBridge`) entre ASIO et périphériques Windows (VB-Cable, casques USB, HDMI), et **plugin natif OBS Studio** par mémoire partagée.

---

## 📸 Aperçu de l'interface

### 🎛️ Page CONSOLE — Mixeur 16 Voies, 8 Groupes & Chaînes FX / VST3
![Aperçu de la Console Diligence](docs/capture-mixeur.png)

### 🔀 Page MATRICE — Routage par Groupes & Grille Universelle
![Aperçu de la Matrice Diligence](docs/capture-routage.png)

---

## ✨ Fonctionnalités Principales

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

## 🚀 Installation

### Option A : Utiliser l'installateur Windows clé en main (Recommandé)

1. Rendez-vous dans la section [**Releases GitHub**](https://github.com/TakDai/Diligence/releases/latest) et téléchargez **`Diligence-Setup-0.15.3.exe`**.
2. Exécutez **`Diligence-Setup-0.15.3.exe`** :
   - **Application autonome** : installe `Diligence.exe` (le runtime C++ est lié statiquement, aucun paquet Microsoft Visual C++ Redistributable n'est requis) et crée les raccourcis Menu Démarrer / Bureau.
   - **VB-Cable automatique** : si le pilote virtuel **VB-Cable** n'est pas détecté sur votre machine, l'installateur propose de le télécharger directement depuis `vb-audio.com` et de l'installer silencieusement (un redémarrage Windows sera conseillé pour activer le pilote audio).
   - **Plugin OBS automatique** : si **OBS Studio (64 bits)** est détecté sur votre PC, le plugin `diligence-obs.dll` est automatiquement installé dans le répertoire des plugins OBS.
   - **Vérification ASIO TASCAM** : vérifie la présence du pilote ASIO TASCAM US-16x08 dans le registre Windows et propose d'ouvrir la page officielle de téléchargement TASCAM s'il est absent.

> **Configuration minimale requise :** Windows 10 version 2004 (build 19041 — requis pour la capture audio WASAPI par processus) ou Windows 11 (64 bits).

---

## 📖 Tutoriel & Guide d'utilisation pas à pas

### Étape 1 : Préparer l'interface audio (TASCAM US-16x08 ou autre interface ASIO)
1. *(Spécifique TASCAM US-16x08)* Ouvrez une dernière fois le *Settings Panel* d'origine de la TASCAM et mettez son DSP interne à plat (désactivez ses EQ/compresseurs internes ou routez directement les sorties ordinateur) afin de laisser Diligence gérer 100 % du traitement.
2. Lancez **Diligence**.
3. Dans la barre supérieure, vérifiez les pastilles d'état :
   - **`INTERFACE`** doit afficher un point vert avec `ASIO US-16x08` (ou votre interface). Sinon, ouvrez **`PARAMÈTRES` → `Interface audio`** ou cliquez sur *« Rechercher la TASCAM »*.
   - Cliquez directement sur les pastilles **`FRÉQUENCE ▾`** (44,1 / 48 / 88,2 / 96 kHz) et **`BUFFER ▾`** (ex. 64 ou 128 échantillons) en haut de la fenêtre pour ajuster votre latence à la volée. Si votre pilote verrouille la taille de buffer, cliquez sur *« Panneau du pilote »* : Diligence s'adapte automatiquement au changement.

---

### Étape 2 : Mixer vos entrées et ajouter des effets (Page `CONSOLE`)
1. **Organisation des tranches** : la console affiche vos entrées **MICROS (1–8)**, **LIGNES (9–16)**, vos **GROUPES (1–8)** et la tranche **MASTER** à droite.
   - Pour alléger l'écran, faites un **clic droit** sur une voie inutilisée pour la masquer, ou utilisez le bouton **`Affichage`** en haut à gauche de la console.
   - Pour coupler deux tranches en stéréo (ex. synthétiseur ou retour sur Lignes 9–10), cliquez sur **`LNK`** sur la tranche impaire.
2. **Ajouter des effets (EQ, Compresseur, Plugins VST3)** :
   - Chaque tranche et chaque groupe possède des emplacements d'effets (**`FX`**).
   - Cliquez sur **`+`** dans la zone FX d'une piste pour insérer :
     - L'**Égaliseur 4 bandes** intégré (avec courbe interactive en haut de la console).
     - Le **Compresseur** intégré (avec barre jaune de réduction de gain).
     - N'importe quel **Plugin VST3** (préalablement scanné dans *`PARAMÈTRES` → `Plugins VST3`*).
   - Cliquez sur un effet pour ouvrir son éditeur, glissez-le pour changer son ordre dans la chaîne, ou cliquez sur son bouton d'activation pour le mettre en **Bypass**.
3. **Traitement Mono / Stéréo** :
   - Si vous utilisez un microphone mono (ex. Mic 1) avec un plugin VST3 de réduction de bruit qui ne traite qu'un canal, activez le bouton **`MONO`** sur la tranche : Diligence garantit un traitement mono symétrique tout en conservant le panoramique stéréo en sortie.

---

### Étape 3 : Router le son des applications, des micros et des sorties (Page `MATRICE`)

La page **`MATRICE`** propose deux vues complémentaires en haut à gauche : **`GROUPES`** (vue simplifiée par cartes) et **`GRILLE`** (matrice complète).

#### A. En mode `GROUPES` (Recommandé au quotidien)
Chaque carte représente un bus (le **MASTER**, puis vos groupes **Casque**, **Stream**, **Discord**, etc. — double-cliquez sur le titre d'une carte pour la renommer, ou cliquez sur *`+ Nouveau groupe`*) :
1. **Section `REÇOIT` (Entrées du groupe)** — Cliquez sur **`+ Ajouter une source`** :
   - **Voies de la console** : ajoutez `Mic 1`, `Line 9-10`, etc.
   - **Applications Windows** : choisissez directement `Discord.exe`, `firefox.exe`, `Spotify.exe`… Diligence capture le son de l'application (et de tous ses sous-processus) directement.
   - **Applis par défaut + sons Windows** : capture tout le reste du son de Windows (jeux, alertes système) sans créer de boucle audio.
   - **Sur chaque ligne reçue**, vous disposez de boutons rapides :
     - **`FX` / `SANS`** (ou **`BRUT` / `FX`** pour une entrée brute `IN n`) : choisit si le son arrive dans ce groupe *avec* ou *sans* les effets de sa tranche ! *(Exemple : envoyer votre micro **avec effets** dans le groupe Stream/Discord, mais l'écouter **sans latence d'effets** ou avec un autre réglage dans votre retour casque).*
     - **`ST` / `MONO`** : bascule l'envoi en stéréo ou en somme mono `(G+D)/2`.
     - **Glisser verticalement sur le niveau en dB** : ajuste le volume d'envoi de cette source dans ce groupe.
2. **Section `VOLUME`** : ajoutez des effets globaux au groupe (ex. un limiteur VST3 sur le groupe Stream), réglez son fader général et son bouton `MUTE`.
3. **Section `ENVOIE VERS` (Destinations du groupe)** — Cliquez sur **`+ Ajouter une destination`** :
   - Choisissez une paire de sorties physiques de l'interface (`Out 1-2` pour le casque/monitoring, `Out 3-4`…), un micro virtuel (`CABLE Input` pour Discord), ou un haut-parleur Windows.

#### B. En mode `GRILLE` (Matrice avancée 66 × 40)
- **Connecter / Déconnecter** : cliquez sur une case à l'intersection d'une ligne (source) et d'une colonne (destination) pour router à `0 dB`.
- **Régler le gain** : cliquez sur un point actif et glissez vers le haut ou le bas (`-60 dB` à `+12 dB`). Double-cliquez pour remettre à `0 dB`.
- **Menu avancé (Clic droit sur un point)** :
  - Appliquer un gain précis (`0 dB`, `-3 dB`, `-6 dB`, `-12 dB`…).
  - Activer/désactiver **« Avec les effets de la voie »** (repéré par un coin orange sur les entrées brutes) ou **« Sans les effets »**.
  - Basculer le point en **Stéréo** ou **Mono** (repéré par un point noir).
- **Bandeau `APPLIS WINDOWS` (en bas de la grille)** : permet de choisir sur quel périphérique Windows ou slot `VBMatrix In 1..8` chaque application ouverte envoie son flux audio.

---

### Étape 4 : Configurer Discord (Micro Virtuel) & OBS Studio (Pistes Multipistes)

#### 💬 Envoyer un groupe vers Discord / Zoom / Jeux
1. Sur la tranche ou la carte de votre groupe (ex. groupe *« Micro Discord »*), cliquez sur **`ENVOI ▾`** (ou *`+ Ajouter une destination`*) et cochez **`CABLE Input (VB-Audio Virtual Cable)`** (ou un slot `VBMatrix`).
2. Dans les paramètres Voix & Vidéo de **Discord**, choisissez **`CABLE Output (VB-Audio Virtual Cable)`** comme périphérique d'entrée (Microphone).

#### 🎥 Enregistrer ou streamer en multipiste dans OBS Studio
1. L'installateur de Diligence a automatiquement installé le plugin **`diligence-obs.dll`**.
2. Ouvrez **OBS Studio (v28+)** pendant que Diligence tourne.
3. Dans le panneau **Sources** d'OBS, cliquez sur **`+`** ➔ **`Diligence (bus audio)`**.
4. Nommez la source (ex. *Bus Micro*, *Bus Jeux*, *Bus Discord*, *Bus Musique*) et sélectionnez le bus Diligence correspondant dans la liste déroulante.
5. Ouvrez les **Propriétés audio avancées** d'OBS pour répartir chaque source sur les pistes d'enregistrement/VOD 1 à 6 : le son est transmis directement en mémoire partagée post-fader, sans utiliser de périphérique Windows !

---

### Étape 5 : Assigner un contrôleur MIDI (`MIDI Learn`) et sauvegarder des Configurations
1. **MIDI Learn** :
   - Branchez votre contrôleur MIDI USB (il est détecté et ouvert automatiquement à chaud).
   - Faites un **clic droit** sur n'importe quel fader, potard ou bouton de Diligence ➔ **`MIDI Learn`**.
   - Actionnez le fader, l'encodeur ou le bouton physique de votre contrôleur : l'assignation est immédiate.
   - Gérez la liste de tous vos raccourcis et le comportement des boutons (Momentané / Toggle) dans **`PARAMÈTRES` → `Contrôleurs MIDI`**.
2. **Configurations (Presets de session)** :
   - Votre session courante est sauvegardée automatiquement à chaque modification dans `%APPDATA%\Diligence\session.json`.
   - Pour créer des profils distincts (ex. *« Config Streaming »*, *« Config Musique »*, *« Config Podcast »*), cliquez sur la pastille **`CONFIG ▾`** dans la barre supérieure (ou allez dans **`PARAMÈTRES` → `Session`**) et cliquez sur **`Nouvelle...`**.
   - Basculez d'une configuration à l'autre en un clic depuis la barre du haut sans aucune coupure du moteur ASIO.

---

## 🏗️ Architecture du Projet

```text
Diligence/
├── CMakeLists.txt                  # Configuration CMake (JUCE 8.0.4, ASIO, VST3 Host, Tests)
├── Resources/
│   └── icon.png                    # Icône principale de l'application
├── Source/
│   ├── Main.cpp                    # Point d'entrée, fenêtre sans bordure, écran de démarrage, sauvegarde auto
│   ├── Audio/
│   │   └── AudioEngine.*           # Callback audio ASIO temps réel (zéro allocation, zéro verrou / lock-free)
│   ├── Bridge/
│   │   ├── AppCapture*             # Capture audio par arbre de processus Windows (WASAPI Process Loopback)
│   │   ├── BusShare.h              # Partage mémoire inter-processus (IPC) temps réel des bus vers OBS Studio
│   │   ├── ClockBridge.h           # Pont entre horloges asynchrones (FIFO lock-free + resampler adaptatif)
│   │   ├── ExternalDevice.*        # Gestion des entrées/sorties Windows externes (WASAPI partagé & loopback)
│   │   ├── MatrixEngine.*          # Pilotage, synchronisation d'horloge et patch VBAN-TEXT de VB-Matrix
│   │   └── MatrixModel.*           # Modèle complet de la grille VB-Matrix (VAIO 1..8, VASIO-8..512)
│   ├── Core/
│   │   ├── Activity.h              # Détecteur de blocage d'interface (watchdog) et journalisation horodatée
│   │   ├── AppCore.*               # Cœur applicatif : moteur, matrice, FX, sessions, configurations, alignement Windows
│   │   ├── Parameter.h             # Paramètres atomiques partagés sans verrou entre UI, MIDI et thread ASIO
│   │   └── Text.h                  # Utilitaires d'encodage UTF-8 et formatage
│   ├── Devices/
│   │   ├── DeviceProfile.h         # Abstraction matérielle d'une interface audio multipiste
│   │   ├── TascamUS16x08.cpp       # Profil dédié TASCAM US-16x08 (16 entrées, 8 sorties, groupes et couleurs)
│   │   └── DriverProbe.*           # Outil d'inspection et diagnostic des DLL/IOCTL du pilote ASIO
│   ├── Dsp/
│   │   ├── Biquad.h                # Filtres numériques RBJ Biquad (Low/High Shelf, Peaking EQ)
│   │   ├── ChannelStrip.*          # Tranche DSP : Trim → Phase → EQ 4 bandes → Compresseur → Mute → Fader
│   │   ├── Compressor.h            # Compresseur dynamique avec détection RMS/Peak et calcul de réduction de gain
│   │   ├── FxUnit.h / FxUnits.cpp  # Architecture modulaire des chaînes d'effets par voie et par groupe
│   │   └── PluginUnit.*            # Hébergeur de plugins VST3 (scan, chargement, éditeur graphique, état)
│   ├── Midi/
│   │   └── MidiMapper.*            # Moteur MIDI Learn générique (CC absolus/relatifs, Notes, Pitch Bend)
│   ├── Routing/
│   │   └── RoutingMatrix.h         # Matrice de routage 66 × 40 à gains atomiques, options Dry/FX et Mono/Stéréo
│   └── UI/
│       ├── MainComponent.*         # Barre supérieure dynamique, navigation, zoom vectoriel, barre Info
│       ├── MixerView.*             # Page CONSOLE : tranches, groupes, vu-mètres LED, faders et chaîne FX
│       ├── RoutingView.*           # Page MATRICE : bascule Vue Groupes / Vue Grille + volet Applis Windows
│       ├── FlowView.*              # Vue GROUPES par cartes de flux interactives (Reçoit → Volume → Envoie vers)
│       ├── AppsView.*              # Mélangeur de routage des applications Windows et grille VB-Matrix
│       ├── FxView.*                # Éditeur de chaîne d'effets, courbe d'EQ interactive et fenêtres VST3
│       ├── SettingsView.*          # Page PARAMÈTRES (Audio, E/S Windows, MIDI, VST3, Session, Affichage, TASCAM)
│       ├── Configs.h               # Menu rapide et gestionnaire de configurations nommées
│       ├── Controls.*              # Thème graphique console, potards rotatifs, faders, vu-mètres et animations
│       ├── Splash.h                # Écran de démarrage avec progression de l'initialisation audio
│       └── Tray.*                  # Icône de la zone de notification Windows (System Tray) et démarrage auto
├── obs-plugin/
│   ├── CMakeLists.txt              # Build CMake du module OBS Studio (diligence-obs.dll)
│   ├── diligence-obs.cpp           # Source audio OBS lisant les bus Diligence en mémoire partagée
│   └── test/                       # Simulateur OBS et tests automatisés du plugin mémoire partagée
├── Tests/
│   ├── DspTests.cpp                # Suite de tests unitaires (EQ, Compresseur, Matrice, MIDI Learn, AudioEngine)
│   └── PluginHost/                 # Plugin VST3 de test et banc d'essai automatisé de l'hôte VST3
├── installer/
│   ├── Construire-installateur.bat # Construction automatisée en 1 clic (Outils + ASIO + Build + Tests + Setup)
│   ├── build.ps1                   # Script PowerShell complet d'orchestration du build et du packaging
│   └── Diligence.iss               # Script Inno Setup 6 (Diligence + installation auto VB-Cable + plugin OBS)
└── docs/
    ├── TASCAM-US16x08.md           # Documentation technique détaillée sur l'architecture TASCAM US-16x08
    ├── capture-mixeur.png          # Capture d'écran de la page Console
    └── capture-routage.png         # Capture d'écran de la page Matrice
```

---

## 🛠️ Compilation & Développement

### 1. Fabriquer l'installateur complet en un clic (Windows)

Le dépôt inclut une chaîne de construction entièrement automatisée dans [`installer/Construire-installateur.bat`](installer/Construire-installateur.bat) (qui exécute [`installer/build.ps1`](installer/build.ps1)) :

```bat
installer\Construire-installateur.bat
```

Ce script s'occupe de tout de A à Z :
1. Vérifie et installe automatiquement les outils manquants via `winget` : **Visual Studio 2022 Build Tools (C++)**, **CMake**, **Git** et **Inno Setup 6**.
2. Télécharge le **SDK ASIO de Steinberg** dans `installer/deps` (après acceptation de la licence Steinberg) — *utilisé uniquement à la compilation, jamais redistribué*.
3. Compile **Diligence** en mode `Release` (x64, runtime C++ statique) dans `C:\DiligenceBuild` (hors du dossier source pour éviter toute synchronisation inutile avec OneDrive) et exécute la suite de tests automatisés **`DiligenceTests.exe`** (`TOUS LES TESTS PASSENT`).
4. Détecte si **OBS Studio** est installé sur la machine et compile le plugin **`diligence-obs.dll`**.
5. Génère l'installateur final **`dist\Diligence-Setup-0.15.3.exe`** avec Inno Setup.

### 2. Compilation manuelle avec CMake

Depuis un terminal *« x64 Native Tools Command Prompt for VS 2022 »* :

```bat
cmake -B build -G "Visual Studio 17 2022" -A x64 -DASIO_SDK_DIR=C:/chemin/vers/asiosdk
cmake --build build --config Release --parallel
```

- **Exécutable de l'application** : `build\Diligence_artefacts\Release\Diligence.exe`
- **Exécutable des tests unitaires** : `build\DiligenceTests_artefacts\Release\DiligenceTests.exe`

### 3. Exécuter les tests automatiques

La suite de tests [`Tests/DspTests.cpp`](Tests/DspTests.cpp) vérifie hors-ligne (sans matériel audio requis) :
- La réponse fréquentielle exacte des 4 bandes de l'égaliseur Biquad.
- L'enveloppe, le ratio et la réduction de gain du compresseur.
- La matrice de routage, les envois pré/post-FX, la sommation mono et les protections anti-boucle.
- Le moteur MIDI Learn (CC absolus, encodeurs relatifs, notes toggle/momentary).
- Le pipeline complet de `AudioEngine` (trim, inversion de phase, link stéréo, solo-in-place, mute, bus et master).

```bat
build\DiligenceTests_artefacts\Release\DiligenceTests.exe
```

---

## 📚 Documentation Complémentaire

- 📄 [**Dossier technique TASCAM US-16x08 (`docs/TASCAM-US16x08.md`)**](docs/TASCAM-US16x08.md) : comparatif entre traitement DSP logiciel et matériel, table de correspondance avec le *Settings Panel* d'origine et résultats d'analyse des pilotes ASIO/USB Windows.
- 📁 **Emplacement des fichiers utilisateur sous Windows** :
  - Session active : `%APPDATA%\Diligence\session.json`
  - Configurations sauvegardées : `%APPDATA%\Diligence\Configurations\*.json`
  - Journaux d'exécution : `%APPDATA%\Diligence\diligence.log` et `diligence-precedent.log`

---

## ⚖️ Licence

Diligence est un logiciel libre distribué sous licence **GNU Affero General Public License v3.0** ([`LICENSE`](LICENSE)) : vous pouvez l'utiliser, l'étudier, le modifier et le redistribuer gratuitement, à condition de publier vos modifications sous la même licence.

Diligence s'appuie sur des composants tiers (JUCE, SDK ASIO et VST3 de Steinberg, OBS Studio, pilotes VB-Audio) dont les licences et conditions sont détaillées dans [`THIRD-PARTY-NOTICES.md`](THIRD-PARTY-NOTICES.md).
