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
| Design inspiré des consoles (EQ / compresseur en haut, tranches étroites, afficheurs orange), fenêtre sans barre Windows | ✅ v0.4 |
| Page Paramètres complète, matrice en vue stéréo | ✅ v0.4 |
| Compilation hors du dossier source (C:\DiligenceBuild par défaut), diagnostic du pilote sans faux positifs + analyse du Settings Panel | ✅ v0.4.1 |
| Installateur Windows (Diligence + VB-Cable automatiques) | ✅ v0.4, à tester sur Windows |
| Bouton « Envoyer vers » sur chaque bus (sorties TASCAM, micros virtuels, autres sorties Windows) | ✅ v0.5 |
| Plugin OBS « Diligence » : chaque bus devient une source audio OBS (pistes séparées), installé par l'installateur | ✅ v0.5, testé avec une fausse OBS, à tester dans OBS |
| Vue « Groupes » du patch : une carte par groupe (reçoit → volume → envoie vers), grille gardée en onglet avancé | ✅ v0.6 |
| Micros virtuels (VBMatrix Out, CABLE Output) comme sources, haut-parleurs virtuels (VBMatrix In, CABLE Input) comme destinations | ✅ v0.6 |
| Console : sections Micros / Lignes / Groupes, voies et groupes masquables (clic droit ou « Affichage ») | ✅ v0.6 |
| Interface épurée, barre « INFO » au survol en option (Paramètres → Session) | ✅ v0.6 |
| Effets par piste façon Reaper : chaîne FX sur chaque voie et chaque groupe (ajouter, retirer, ordre, bypass), EQ et compresseur intégrés devenus des effets | ✅ v0.7 |
| Plugins VST3 sur n'importe quelle piste (recherche dans Paramètres → Plugins VST3, réglages sauvés dans la session) | ✅ v0.7, testé avec un plugin VST3 de test, à tester avec tes plugins |
| Choisir la sortie de chaque appli et des sons système (Matrice → APPLIS → SORTIES), comme le mélangeur de volume de Windows | ✅ v0.7.1, à tester sur ton PC |
| VB-Matrix lancé caché par Diligence, VBMatrix In n relié à Out n, fermé en quittant | ✅ v0.7.1, à tester sur ton PC |
| Entrées / sorties Windows fixes = VBMatrix 1..8 (renommables) et grille « ce In → cette Out » qui pilote VB-Matrix | ✅ v0.7.2, à tester sur ton PC |
| Icône dans la zone de notification (réduire / fermer vers l'icône, démarrer avec Windows) | ✅ v0.7.2 |
| Groupes = applis en entrée → destinations : « Ajouter une source » liste les applis, Diligence passe par un VBMatrix libre en coulisse | ✅ v0.7.4, à tester sur ton PC |
| Sons système : Diligence met leur VBMatrix In comme sortie par défaut de Windows (remise en quittant) ; contrôleur MIDI ouvert automatiquement, rebranchement à chaud, état « occupé », assignation par clic droit | ✅ v0.7.5, à tester sur ton PC |
| Groupe → groupe (sans boucle), 16 entrées / sorties Windows (8 VBMatrix fixes + 8 libres), applis ouvertes listées même sans son | ✅ v0.7.7 |
| VB-Matrix ne prend plus l'ASIO de l'interface (Diligence corrige sa config : interface retirée, horloge interne) | ✅ v0.7.8, à tester sur ton PC |
| Grille VB-Matrix complète : VAIO 1..8 et VASIO-8 … VASIO-512, slots dépliables canal par canal, mis en ligne tout seuls dès qu'on les patche | ✅ v0.7.9, à tester sur ton PC |
| Fluidité : listes Windows (applis, périphériques) lues en arrière-plan ou une seule fois, mètres et contrôles repeints seulement quand ils changent ; nouveau look plus net (surfaces unies, coins arrondis, onglets plats) | ✅ v0.8.0 |
| Patch VB-Matrix gardé par Diligence (session), écrit dans la config de VB-Matrix avant chaque lancement et renvoyé par VBAN-TEXT ; fermeture propre de VB-Matrix | ✅ v0.8.1, testé sur ton PC |
| Journal lisible : `%APPDATA%\Diligence\diligence.log` + `diligence-precedent.log` (VB-Matrix, audio, entrées / sorties Windows, MIDI) | ✅ v0.8.3 |
| Entrées / sorties Windows (VBMatrix…) ouvertes à leur fréquence native (48 kHz…) quel que soit le moteur (44,1 kHz…), conversion par le pont ; relance espacée sur toutes les pages | ✅ v0.8.4, à tester sur ton PC |
| Service audio Windows en panne détecté (0x800706CC…) : « redémarrez le PC » dans la barre du haut et le journal | ✅ v0.8.5 |
| Freezes : ouverture des périphériques Windows étalée (un par passage, essais limités), détecteur de blocage dans le journal (« Interface bloquée … pendant : … ») | ✅ v0.8.6, à tester sur ton PC |
| Windows suit Diligence : « Format par défaut » des VBMatrix et des périphériques utilisés réglé sur la fréquence de Diligence, VBMatrix à 100 % non muets (Paramètres → Session), en arrière-plan : ne bloque jamais le démarrage ni l'ASIO | ✅ v0.8.7, à tester sur ton PC |
| Démarrage plus fluide : les 16 entrées / sorties Windows s'ouvrent une par une après l'affichage, journal détaillé des étapes lentes | ✅ v0.8.8, à tester sur ton PC |
| Applis dans les groupes captées directement (sans passer par VB-Matrix), boucles VBMatrix Out → groupe → même VBMatrix In bloquées dans le menu | ✅ v0.8.9, à tester sur ton PC |
| VB-Matrix fait de nouveau passer le son : horloge interne réglée à la fréquence de Diligence (relance auto du moteur si besoin) ; applis captées en direct remises sur la sortie Windows par défaut, journal « Capture appli » | ✅ v0.9.0, à tester sur ton PC |
| Anciennes applis « (Out n) » des groupes passées automatiquement en capture directe, mêmes niveaux et destinations | ✅ v0.9.1, à tester sur ton PC |
| VB-Matrix cadencé par une vraie sortie Windows (WDM, ex. Haut-parleurs US-16x08) ; applis captées rangées sur un VBMatrix In que rien n'écoute (plus de double son dans le groupe Windows) ; applis à plusieurs processus (Discord) acceptées | ✅ v0.9.2, à tester sur ton PC |
| Capture d'appli sur tout l'arbre de processus (processus principal + enfants, ex. Discord), suit l'appli quand elle est relancée | ✅ v0.9.3, à tester sur ton PC |
| Groupe → + → « Applis par défaut + sons Windows » par VBMatrix In n : sortie par défaut de Windows sur ce VBMatrix, écoutée directement (loopback) ; « Écouter une sortie Windows » pour toute sortie | ✅ v0.9.4, à tester sur ton PC |
| Onglet VB-MATRIX / APPLIS fusionné dans GRILLE (bandeau repliable sous la grille) ; sortie écoutée par Diligence jamais ouverte en écriture (pas de boucle) ; journal et état « son reçu / silence / rien reçu » des écoutes | ✅ v0.9.5, à tester sur ton PC |
| « Applis par défaut + sons Windows » aussi par VB-Cable ou une vraie sortie (repli quand les VBMatrix ne rendent rien) | ✅ v0.9.6, à tester sur ton PC |
| VAIO dont Windows a perdu le nom retrouvés par leur référence de pilote, utilisés aussitôt, puis renommés « VBMatrix In/Out n » (une autorisation Windows, une seule fois) | ✅ v0.9.7, à tester sur ton PC |
| Écoutes, sorties des applis et sortie par défaut suivent un VAIO quand son nom Windows change (plus d'« introuvable », pas de boucle) | ✅ v0.9.8, à tester sur ton PC |
| Sortie par défaut de Windows réappliquée quand un VAIO change de nom (Monitoring) ; autorisation de renommage demandée une seule fois, puis bouton « Rendre leur nom aux VBMatrix » dans PARAMÈTRES | ✅ v0.9.9, à tester sur ton PC |
| Une seule grille : VBMatrix In (lignes) et VBMatrix Out (colonnes) dans la grille de Diligence, points VB-Matrix posés en coulisses ; « Applis par défaut » et écoutes d'un VBMatrix In passent par VB-Matrix (le loopback VAIO est muet) | ✅ v0.10.0, à tester sur ton PC |
| Interface : écran de démarrage pendant l'ouverture de l'audio, animations courtes (onglets, fondu de page, volet APPLIS WINDOWS), taille d'affichage (Paramètres → Affichage, Ctrl + / Ctrl - / Ctrl 0), fenêtre qui garde sa place et sa taille, « agrandir » sans cacher la barre des tâches, barre du haut qui s'adapte aux fenêtres étroites | ✅ v0.11.0, à tester sur ton PC |
| Le VBMatrix In qui reçoit les applis par défaut n'est plus écrit par Diligence (pas de boucle) ; journal des points VB-Matrix vers ce VBMatrix ; fenêtre masquée tout de suite à la fermeture | ✅ v0.11.1, à tester sur ton PC |
| Configurations nommées : enregistrer, charger, renommer, supprimer, exporter, importer (Paramètres → Session) ; rappel rapide par la pastille CONFIG en haut ; l'interface audio et les réglages du PC ne changent pas au chargement | ✅ v0.12.0, à tester sur ton PC |
| Effets : une voie mono avec un plugin stéréo garde sa gauche et sa droite (pan = balance) ; chaque envoi (voie ou groupe vers groupe, sortie, VBMatrix) se règle avec ou sans les effets de la source (bouton FX / SANS dans GROUPES, clic droit dans la GRILLE) | ✅ v0.13.0 |
| Mono / stéréo au choix : bouton ST / MONO sur chaque envoi (GROUPES), Stéréo / Mono au clic droit dans la GRILLE (point noir), bouton MONO sur chaque voie et chaque groupe (effets en mono). Un plugin qui ne traite que la gauche (réducteur de bruit…) est corrigé tout seul sur un son mono | ✅ v0.14.0 |
| Effet appliqué dans le patch : une entrée brute (IN n) peut partir avec les effets de sa voie, avant fader (clic droit « Avec les effets de la voie » dans la GRILLE, coin orange ; bouton BRUT / FX dans GROUPES) | ✅ v0.15.0, à tester sur ton PC |

![Console](docs/capture-mixeur.png)
![Matrice](docs/capture-routage.png)

---

## 1. Installer

**Pour utiliser Diligence** : lancez `Diligence-Setup-x.y.z.exe`. Il installe tout seul :

- Diligence (exe autonome, rien d'autre à installer côté Microsoft) + raccourcis menu Démarrer / Bureau ;
- **VB-Cable** s'il est absent (téléchargé depuis vb-audio.com et installé sans fenêtre ; un redémarrage
  est demandé ensuite, c'est normal pour un pilote audio) **[HYPOTHÈSE : options silencieuses du setup VB-Audio]** ;
- il vérifie la présence du pilote ASIO TASCAM et propose la page de téléchargement s'il manque
  (le pilote TASCAM ne peut pas être redistribué).

Windows 10 version 2004 ou plus récent, 64 bits.

### Fabriquer l'installateur (une seule commande)

Double-cliquez sur **`installer\Construire-installateur.bat`**. Le script :

1. installe ce qui manque via `winget` : Build Tools Visual Studio 2022 (C++), CMake, Git, Inno Setup ;
2. télécharge le **SDK ASIO** de Steinberg après vous avoir demandé d'accepter sa licence
   (il ne sert qu'à la compilation et n'est pas inclus dans l'installateur) ;
   **[HYPOTHÈSE]** si le téléchargement automatique échoue, déposez le zip du SDK dans `installer\deps` et relancez ;
3. compile Diligence en Release avec ASIO dans **`C:\DiligenceBuild`** (hors du dossier source, pour que
   OneDrive ne synchronise pas les fichiers de compilation), lance les tests (`TOUS LES TESTS PASSENT`) ;
4. produit **`dist\Diligence-Setup-0.15.0.exe`**.

Autre dossier : `Construire-installateur.bat -BuildDir D:\MonBuild` (et `-SetupDir` pour l'installateur).

La première fois compte 10 à 30 minutes (installation des outils + téléchargement de JUCE), ensuite 2 à 3 minutes.

### Pistes OBS séparées (plugin « Diligence »)

L'installateur ajoute le plugin à OBS Studio s'il est installé (sinon, relancez l'installateur après avoir installé OBS).
Dans OBS : **Sources → + → Diligence (bus audio)**, choisissez le bus (Casque, Stream…).
Répétez pour chaque bus, puis **Propriétés audio avancées** : cochez la piste 1 à 6 de chaque source.
Le son arrive après le fader du bus, sans pilote ni périphérique Windows (mémoire partagée).
OBS doit être 28 ou plus récent ; Diligence doit être ouvert (sinon la source reste muette).

### Micro virtuel pour Discord

Le bouton **ENVOI ▾** sous le nom d'un bus liste les micros virtuels installés (VB-Cable, VB-Matrix…).
Cochez-en un, puis dans Discord choisissez le micro correspondant (« CABLE Output » pour VB-Cable).
VB-Cable : www.vb-cable.com — donationware, toutes les participations sont bienvenues.

### Compiler à la main (développement)

Dans *« x64 Native Tools Command Prompt for VS 2022 »* :

```bat
cmake -B build -G "Visual Studio 17 2022" -A x64 -DASIO_SDK_DIR=C:/dev/asiosdk
cmake --build build --config Release
```

`build\Diligence_artefacts\Release\Diligence.exe` est l'application,
`build\DiligenceTests_artefacts\Release\DiligenceTests.exe` les tests.

---

## Prise en main (v0.4)

- **Trois pages** en haut : **CONSOLE** (les voies, comme la console TASCAM), **MATRICE** (qui va où,
  comme VB-Matrix) et **PARAMÈTRES** (interface audio, entrées / sorties Windows, MIDI, session, TASCAM).
  Une ligne d'aide sous les onglets rappelle ce que fait chaque page.
- La fenêtre n'a pas de barre Windows : on la **déplace** en tirant la barre du haut, **double-clic**
  pour l'agrandir, boutons `—  □  ✕` en haut à droite.
- **Console** : clic sur le nom d'une voie → son égaliseur et son compresseur s'affichent en haut.
  Clic droit sur n'importe quel bouton, potard ou fader → **MIDI Learn**. Double-clic → valeur par défaut.
- **Matrice** : vue **STÉRÉO** par défaut (une ligne par source stéréo, une colonne par paire de sorties :
  un clic patche L et R d'un coup) ; **MONO** pour les routages canal par canal. Clic = connecter,
  glisser sur un point = gain, clic droit = gains prédéfinis ou effacer toute la ligne / colonne.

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
2. Lancez Diligence. En haut, la case INTERFACE doit afficher `ASIO  US-16x08…` avec un point vert,
   et FRÉQUENCE / BUFFER / LATENCE des valeurs. Sinon, choisissez le pilote dans
   **PARAMÈTRES → Interface audio** et dites-moi le nom exact affiché (hypothèse à confirmer).
3. **Signal** : parlez dans Mic 1 → le vu-mètre de la tranche bouge, puis le Master,
   et vous l'entendez sur Out 1-2 / casque.
4. **Traitement** : cliquez sur le nom de la voie, activez `EQ` et `COMP`,
   jouez avec les potards du panneau du haut. La courbe d'EQ et la réduction de gain suivent.
5. **Matrice** : page **MATRICE**, dépliez *Entrées directes* (clic sur l'en-tête du groupe),
   cliquez `In 3 (direct)` × `Out 5` → l'entrée 3 sort brute sur la sortie 5, indépendamment
   du Master. Cliquez sur le point et glissez vers le bas : le gain baisse (affiché dans le
   point). Double-clic = 0 dB, clic simple = déconnecter, clic droit = gains prédéfinis.
6. **MIDI (Oxygen 49)** : clic droit sur le fader de Mic 1 → *MIDI Learn* → bougez un fader
   de l'Oxygen. Le lien apparaît dans **PARAMÈTRES → Contrôleurs MIDI**. Pour un bouton, faites pareil
   sur `M` ou `S`.
7. **Latence** : cliquez sur la pastille **BUFFER** en haut (ou **PARAMÈTRES → Interface audio**) et
   baissez à 64 voire 32 échantillons ; vérifiez qu'il n'y a pas de craquements (CPU affiché
   en haut). Si la liste ne propose qu'une taille, le pilote l'impose : *Panneau du pilote*
   l'ouvre depuis Diligence, qui suit le changement tout seul. Dites-moi lequel des deux cas
   vous avez.
   Puis **PARAMÈTRES → TASCAM US-16x08 → Diagnostic du pilote** et collez-moi le rapport : il dit si Diligence pourra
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
**PARAMÈTRES → Interface audio**.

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
