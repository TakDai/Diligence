# Diligence

Console de mixage logicielle basse latence pour Windows (C++ / JUCE / ASIO), pensée pour
remplacer à terme **Reaper + VB-Audio Matrix Coconut + le Settings Panel TASCAM US-16x08**
dans une seule application.

Cette première version pose la base :

| Fonction | État |
|---|---|
| Ouverture de l'ASIO de la TASCAM US-16x08 (détection automatique du pilote) | ✅ |
| 16 tranches (Mic 1-8, Line 9-16) : trim, phase, EQ 4 bandes, compresseur, pan, fader, mute, solo | ✅ |
| Nouveau design de console (couleurs par groupe Mic / Line / Bus / Master, faders et vu-mètres à LED) | ✅ v0.3 |
| Link stéréo par paire (1-2, 3-4…) comme sur la console TASCAM | ✅ |
| Bus Master stéréo + fader | ✅ |
| Matrice de routage façon VB-Matrix intégrée : 66 sources × 40 destinations, groupes repliables, gain par point réglable à la souris (-60 à +12 dB) | ✅ v0.3 |
| 8 bus de routage stéréo nommés avec fader et mute (remplace le routage de Reaper) | ✅ v0.3 (4 avant) |
| 8 entrées externes stéréo : son de n'importe quelle appli Windows **ou** de n'importe quel périphérique d'entrée Windows | ✅ à tester sur Windows |
| 8 sorties externes stéréo : VB-Cable (branché automatiquement) ou n'importe quel périphérique de sortie Windows, avec compensation de dérive d'horloge | ✅ à tester sur Windows |
| MIDI Learn générique (CC, notes, pitch bend, encodeurs relatifs) pour n'importe quel contrôleur | ✅ |
| Vu-mètres, réduction de gain, courbe d'EQ | ✅ |
| Session sauvegardée automatiquement (paramètres, routage, liens MIDI, réglages ASIO) | ✅ |
| Enregistrement multipiste / lecture (rôle de Reaper) | ⏳ étape suivante |
| Plugins VST3 par tranche | ⏳ étape suivante |
| Retour MIDI vers le contrôleur (LED, faders motorisés) | ⏳ étape suivante |
| Fréquence et buffer réglés dans Diligence (pastilles du haut), panneau du pilote ouvert depuis Diligence en secours | ✅ v0.3.1 |
| Diagnostic du pilote (le DSP Mixer TASCAM est-il pilotable ?) | ✅ v0.3.1, à lancer sur Windows |

![Console](docs/capture-mixeur.png)
![Matrice](docs/capture-routage.png)

---

## 1. Compiler sous Windows

### Ce qu'il faut installer (une seule fois)

1. **Visual Studio 2022 Community** (gratuit) avec la charge de travail
   *« Développement Desktop en C++ »*. Elle inclut CMake et le compilateur.
2. **Git pour Windows** : https://git-scm.com (CMake s'en sert pour télécharger JUCE).
3. **SDK ASIO de Steinberg** (gratuit, non redistribuable donc pas inclus) :
   https://www.steinberg.net/developers/ → *ASIO SDK*. Dézippez-le par exemple dans
   `C:\dev\asiosdk` (ce dossier doit contenir `common\iasiodrv.h`).
4. Le **pilote TASCAM US-16x08** à jour (site TASCAM) : il fournit l'ASIO.
5. **VB-Cable** (gratuit, https://vb-audio.com/Cable/) : seulement le pilote, aucune appli VB
   à ouvrir. Il sert à envoyer un bus de Diligence comme micro dans Discord / OBS.
   Windows 10 version 2004 ou plus récent est requis pour capter le son des applis.

### Compilation

Ouvrez *« x64 Native Tools Command Prompt for VS 2022 »* (menu Démarrer), puis :

```bat
cd C:\dev\diligence
cmake -B build -G "Visual Studio 17 2022" -A x64 -DASIO_SDK_DIR=C:/dev/asiosdk
cmake --build build --config Release
```

La première configuration télécharge JUCE 8 (≈ 2 minutes). Le message
`ASIO activé (C:/dev/asiosdk)` doit apparaître ; sinon l'application ne proposera que WASAPI.

Résultat :

- `build\Diligence_artefacts\Release\Diligence.exe` : l'application
- `build\DiligenceTests_artefacts\Release\DiligenceTests.exe` : les tests automatiques

> Vous pouvez aussi ouvrir `build\Diligence.sln` dans Visual Studio et lancer avec F5
> (configuration *Debug* pour déboguer, *Release* pour mesurer la latence et le CPU).

---

## 2. Tester

### Tests automatiques (sans interface audio)

```bat
build\DiligenceTests_artefacts\Release\DiligenceTests.exe
```

Doit afficher `TOUS LES TESTS PASSENT`. Ils vérifient l'EQ (réponse en fréquence),
le compresseur (courbe et temps), la matrice, le MIDI Learn et le moteur complet
(pan, mute/solo, phase, link, routage direct, master) sur le profil US-16x08.

### Tests avec la TASCAM

1. **Avant** : dans le *Settings Panel* TASCAM, désactivez le DSP Mixer (ou mettez tout à plat)
   pour ne pas traiter le son deux fois, et notez votre taille de buffer.
2. Lancez `Diligence.exe`. La barre du bas doit indiquer
   `ASIO | US-16x08 … | 48.0 kHz | 128 éch. | latence ≈ … ms`.
   Si elle indique *« TASCAM US-16x08 non détectée »*, choisissez le pilote dans l'onglet
   **Interface & MIDI** et dites-moi le nom exact affiché (hypothèse à confirmer).
3. **Signal** : parlez dans Mic 1 → le vu-mètre de la tranche bouge, puis le Master,
   et vous l'entendez sur Out 1-2 / casque.
4. **Traitement** : sélectionnez la tranche (clic sur son fond), activez `EQ` et `CMP`,
   jouez avec les potards du panneau du bas. La courbe d'EQ et la réduction de gain suivent.
5. **Matrice** : page **MATRICE**, dépliez *Entrées directes* (clic sur l'en-tête du groupe),
   cliquez `In 3 (direct)` × `Out 5` → l'entrée 3 sort brute sur la sortie 5, indépendamment
   du Master. Cliquez sur le point et glissez vers le bas : le gain baisse (affiché dans le
   point). Double-clic = 0 dB, clic simple = déconnecter, clic droit = gains prédéfinis.
6. **MIDI (Oxygen 49)** : clic droit sur le fader de Mic 1 → *MIDI Learn* → bougez un fader
   de l'Oxygen. Le lien apparaît dans **Interface & MIDI**. Pour un bouton, faites pareil
   sur `M` ou `S`.
7. **Latence** : cliquez sur la pastille **BUFFER** en haut (ou page **Interface & MIDI**) et
   baissez à 64 voire 32 échantillons ; vérifiez qu'il n'y a pas de craquements (CPU affiché
   en haut). Si la liste ne propose qu'une taille, le pilote l'impose : *Panneau du pilote*
   l'ouvre depuis Diligence, qui suit le changement tout seul. Dites-moi lequel des deux cas
   vous avez.
   Puis cliquez **Diagnostic du pilote** et collez-moi le rapport : il dit si Diligence pourra
   piloter le DSP Mixer interne de la TASCAM (voir `docs/TASCAM-US16x08.md`, section 6).
8. **Bus** : renommez un bus (double-clic sur son nom dans la console), routez `Mic 1 (tranche)`
   vers ses colonnes `→ Bus L/R`, puis la ligne du bus vers `Out 3-4`.
9. **Applis** : lancez une vidéo dans le navigateur, page **MATRICE**, panneau *Entrées
   externes* à droite, *Actualiser* puis choisissez le navigateur dans `IN 1`. Les lignes
   `IN 1` prennent son nom ; routez-les vers `Out 1-2`. À vérifier : si vous entendez l'appli
   en double (sortie Windows + Diligence), dites-le-moi.
10. **Périphérique d'entrée** : dans `IN 2`, choisissez un micro USB ou l'entrée de la carte
    son intégrée (section *Périphériques d'entrée*). Il apparaît comme une ligne de la matrice.
11. **VB-Cable** : `OUT 1` doit afficher *CABLE Input…* et *Actif* en vert (branché tout seul au
    premier lancement). Routez un bus vers ses colonnes, puis dans Discord/OBS choisissez le
    micro *CABLE Output*. `OUT 2` à `OUT 8` acceptent n'importe quelle sortie Windows
    (haut-parleurs du PC, HDMI…).
12. Fermez puis rouvrez : tout doit revenir tel quel
   (`%APPDATA%\Diligence\session.json`).

Si quelque chose ne marche pas, envoyez-moi une capture de la barre du bas et de l'onglet
**Interface & MIDI**.

---

## 3. Organisation du code

```
Source/
  Main.cpp                  application, fenêtre, sauvegarde auto
  Core/Parameter.h          paramètres atomiques (UI / MIDI / audio sans verrou)
  Core/AppCore.*            possède moteur, matrice, MIDI, périphérique, session
  Devices/DeviceProfile.h   description d'une interface (entrées, sorties, notes)
  Devices/TascamUS16x08.cpp profil TASCAM US-16x08
  Devices/DriverProbe.*     diagnostic du pilote (fichiers, fonctions exportées des DLL)
  Dsp/Biquad.h              filtres RBJ (EQ)
  Dsp/Compressor.h          compresseur
  Dsp/ChannelStrip.*        tranche : trim → phase → EQ → comp → mute → fader
  Routing/RoutingMatrix.h   matrice sources × sorties (gains atomiques)
  Audio/AudioEngine.*       callback ASIO temps réel (aucune allocation, aucun verrou)
  Midi/MidiMapper.*         MIDI Learn générique
  Bridge/ClockBridge.h      pont entre deux horloges audio (FIFO + rééchantillonnage adaptatif)
  Bridge/AppCaptureWin.cpp  capture du son d'une appli Windows (WASAPI process loopback)
  Bridge/ExternalDevice.*   n'importe quel périphérique Windows en entrée ou sortie (WASAPI partagé)
  UI/                       console, matrice façon VB-Matrix, réglages (thème dans UI/Controls.*)
Tests/DspTests.cpp          tests automatiques
docs/TASCAM-US16x08.md      ce qui est reproduit du logiciel TASCAM, et ce qui ne l'est pas
```

Pour ajouter une autre interface plus tard : un nouveau fichier dans `Source/Devices/`.
Pour le contrôleur DIY : rien à coder tant qu'il envoie du MIDI USB standard
(CC absolus pour les faders, CC relatifs pour les encodeurs, notes pour les boutons).
