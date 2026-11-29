## 🎛️ Diligence v0.15.0 — Première Release Officielle (Windows x64)

**Diligence** est une console de mixage logicielle basse latence, une matrice de routage universelle et un hôte de plugins VST3 pour Windows (C++20 / JUCE 8 / ASIO), conçue pour remplacer **Reaper + VB-Audio Matrix Coconut + le Settings Panel TASCAM US-16x08** dans une seule application autonome.

---

### 📥 Téléchargement & Installation

Téléchargez et lancez **`Diligence-Setup-0.15.0.exe`** ci-dessous. L'installateur configure automatiquement :
- **Diligence (`Diligence.exe`)** : exécutable 64 bits autonome (runtime C++ lié statiquement, aucun paquet Visual C++ Redistributable requis) avec raccourcis Menu Démarrer et Bureau.
- **VB-Cable (optionnel, coché par défaut si absent)** : téléchargé et installé automatiquement pour disposer d'un microphone virtuel prêt à l'emploi dans Discord / Zoom / Jeux.
- **Plugin OBS Studio (`diligence-obs.dll`)** : installé automatiquement si OBS Studio (v28+) est présent sur le PC, exposant chaque groupe/bus de Diligence comme source audio indépendante en mémoire partagée.
- **Vérification du pilote ASIO TASCAM US-16x08**.

> **Système requis :** Windows 10 version 2004 (build 19041) ou plus récent / Windows 11 (64 bits).

---

### ✨ Nouveautés & Fonctionnalités clés de la v0.15.0

- **Effets appliqués dans le patch (`v0.15.0`)** : une entrée brute (`IN n`) peut désormais être routée **avec les effets de sa voie, avant fader** (clic droit *« Avec les effets de la voie »* dans la `GRILLE` repéré par un coin orange, ou bouton **`BRUT / FX`** dans la vue `GROUPES`).
- **Gestion Mono / Stéréo complète (`v0.13.0` – `v0.14.0`)** :
  - Bouton **`ST / MONO`** sur chaque envoi dans `GROUPES` et au clic droit dans la `GRILLE` (point noir).
  - Bouton **`MONO`** sur chaque tranche et chaque groupe pour traiter la chaîne d'effets en mono (corrige automatiquement les plugins VST3 qui ne traitent que le canal gauche sur un micro mono).
  - Une voie mono avec un plugin stéréo conserve son image gauche/droite (pan = balance).
  - Choix **`FX / SANS`** individuel sur chaque envoi de voie ou de groupe.
- **Configurations nommées (`v0.12.0`)** : enregistrer, charger, renommer, supprimer, exporter et importer des configurations complètes depuis *Paramètres → Session* ou en un clic via la pastille **`CONFIG ▾`** de la barre supérieure sans interrompre l'interface audio ASIO.
- **Interface & Ergonomie (`v0.11.0`)** : écran de démarrage animé pendant l'initialisation audio, transitions fluides, zoom d'affichage vectoriel (`Ctrl +` / `Ctrl -` / `Ctrl 0`), mémorisation de la géométrie de fenêtre et icône dans la zone de notification Windows (System Tray).
- **Console 16 voies + 8 Groupes + Master & Hôte VST3** :
  - 16 tranches (Micros 1–8, Lignes 9–16) avec Trim, Phase (`Ø`), Link stéréo (`LNK`), Pan, Fader, Solo, Mute et chaîne FX par piste/groupe (EQ 4 bandes RBJ avec courbe, Compresseur avec réduction de gain, et plugins **VST3**).
- **Double vue de routage (`GROUPES` par cartes de flux & `GRILLE` 66 × 40)** :
  - Capture directe du son des applications Windows par arbre de processus WASAPI (ex. Discord, navigateur) sans boucle.
  - Capture *« Applis par défaut + sons Windows »* et panneau *« APPLIS WINDOWS »* intégré.
  - Pilotage automatique et transparent de **VB-Matrix** en arrière-plan (VAIO 1..8, VASIO-8..512, synchronisation d'horloge et restauration automatique des noms Windows VAIO).
  - Pont d'horloge adaptatif (`ClockBridge`) sur les 16 entrées et 16 sorties externes Windows.
- **Contrôle MIDI Learn universel** : assignation par clic droit sur tous les contrôles, branchement à chaud et reconnexion automatique.
