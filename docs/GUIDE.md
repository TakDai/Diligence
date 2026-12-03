[← Retour au README](../README.md) · [Guide](GUIDE.md) · [Fonctionnalités](FONCTIONNALITES.md) · [Développement](DEVELOPPEMENT.md)

# Guide d'utilisation

## Installer Diligence

1. Téléchargez **`Diligence-Setup-<version>.exe`** depuis la [dernière version](https://github.com/TakDai/Diligence/releases/latest).
2. Lancez-le et choisissez **Standard** (recommandé) ou **Personnalisée** :
   - **Diligence** : l'application (aucun Visual C++ Redistributable à installer).
   - **Pilote « Diligence ASIO »** : pour envoyer le son de Diligence dans Ableton Live, Reaper, FL Studio…
   - **Plugin OBS** : proposé si OBS Studio (64 bits) est installé ; une source audio par groupe.
   - **Profils d'interfaces audio** : noms des prises et réglages conseillés de votre carte son.
   - Options : raccourci Bureau, lancement au démarrage de Windows, **VB-Cable** (micro virtuel pour Discord, décoché par défaut, téléchargé depuis vb-audio.com).
3. À la désinstallation, Diligence demande s'il faut garder vos sessions et réglages (`%APPDATA%\Diligence`).

> **Configuration minimale :** Windows 10 version 2004 (build 19041, nécessaire pour capter le son des applications) ou Windows 11, 64 bits.

## Tutoriel pas à pas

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

## Fichiers et documentation complémentaire

- 📄 [**Dossier technique TASCAM US-16x08 (`docs/TASCAM-US16x08.md`)**](TASCAM-US16x08.md) : comparatif entre traitement DSP logiciel et matériel, table de correspondance avec le *Settings Panel* d'origine et résultats d'analyse des pilotes ASIO/USB Windows.
- 📁 **Emplacement des fichiers utilisateur sous Windows** :
  - Session active : `%APPDATA%\Diligence\session.json`
  - Configurations sauvegardées : `%APPDATA%\Diligence\Configurations\*.json`
  - Journaux d'exécution : `%APPDATA%\Diligence\diligence.log` et `diligence-precedent.log`
