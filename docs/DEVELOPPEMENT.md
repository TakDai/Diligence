[← Retour au README](../README.md) · [Guide](GUIDE.md) · [Fonctionnalités](FONCTIONNALITES.md) · [Développement](DEVELOPPEMENT.md)

# Développement

Pour contribuer, lisez d'abord [CONTRIBUTING.md](../CONTRIBUTING.md).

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
│   │   ├── AppCore.h / .cpp        # Cœur applicatif : assemblage, démarrage, effets (FX), réglages du pilote
│   │   ├── AppCoreSession.cpp      # Sessions et configurations : enregistrement, lecture, migrations
│   │   ├── AppCoreWindowsApps.cpp  # Capture des applis, sortie de chaque appli, alignement de Windows, entrées externes
│   │   ├── AppCoreVbMatrix.cpp     # Slots et patch VB-Matrix
│   │   ├── AppCoreDevices.cpp      # Envois vers les sorties, interfaces secondaires, service audio, MIDI, profil actif
│   │   ├── AppInfo.h               # Version, liens du projet (Patreon), mode portable et dossier des données
│   │   ├── AutoUpdater.*           # Mises à jour (canaux Stable / Bêta, origine et SHA-256 vérifiés)
│   │   ├── Language.*              # Langue de l'interface (Resources/lang)
│   │   ├── SessionMigration.h      # Recalage des sessions quand le nombre de voies change
│   │   ├── Parameter.h             # Paramètres atomiques partagés sans verrou entre UI, MIDI et thread ASIO
│   │   └── Text.h                  # fr() : texte de l'interface, traduit si une autre langue est active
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

Le dépôt inclut une chaîne de construction entièrement automatisée dans [`installer/Construire-installateur.bat`](../installer/Construire-installateur.bat) (qui exécute [`installer/build.ps1`](../installer/build.ps1)) :

```bat
installer\Construire-installateur.bat
```

Ce script s'occupe de tout de A à Z :
1. Vérifie et installe automatiquement les outils manquants via `winget` : **Visual Studio 2022 Build Tools (C++)**, **CMake**, **Git** et **Inno Setup 6**.
2. Télécharge le **SDK ASIO de Steinberg** dans `installer/deps` (après acceptation de la licence Steinberg) — *utilisé uniquement à la compilation, jamais redistribué*.
3. Compile **Diligence** en mode `Release` (x64, runtime C++ statique) dans `C:\DiligenceBuild` (hors du dossier source pour éviter toute synchronisation inutile avec OneDrive) et exécute la suite de tests automatisés **`DiligenceTests.exe`** (`TOUS LES TESTS PASSENT`).
4. Détecte si **OBS Studio** est installé sur la machine et compile le plugin **`diligence-obs.dll`**.
5. Génère l'installateur final **`dist\Diligence-Setup-<version>.exe`** avec Inno Setup.

### 2. Compilation manuelle avec CMake

Depuis un terminal *« x64 Native Tools Command Prompt for VS 2022 »* :

```bat
cmake -B build -G "Visual Studio 17 2022" -A x64 -DASIO_SDK_DIR=C:/chemin/vers/asiosdk
cmake --build build --config Release --parallel
```

- **Exécutable de l'application** : `build\Diligence_artefacts\Release\Diligence.exe`
- **Exécutable des tests unitaires** : `build\DiligenceTests_artefacts\Release\DiligenceTests.exe`

### 3. Exécuter les tests automatiques

La suite de tests [`Tests/DspTests.cpp`](../Tests/DspTests.cpp) vérifie hors-ligne (sans matériel audio requis) :
- La réponse fréquentielle exacte des 4 bandes de l'égaliseur Biquad.
- L'enveloppe, le ratio et la réduction de gain du compresseur.
- La matrice de routage, les envois pré/post-FX, la sommation mono et les protections anti-boucle.
- Le moteur MIDI Learn (CC absolus, encodeurs relatifs, notes toggle/momentary).
- Le pipeline complet de `AudioEngine` (trim, inversion de phase, link stéréo, solo-in-place, mute, bus et master).

```bat
build\DiligenceTests_artefacts\Release\DiligenceTests.exe
```

---
