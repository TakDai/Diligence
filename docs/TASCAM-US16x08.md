# TASCAM US-16x08 : ce qui est reproduit, et comment

Ce document fait le point sur la prise en charge de la US-16x08 et sur la question du
DSP interne. Les points marqués **[HYPOTHÈSE]** viennent de la documentation publique
et de ma connaissance du produit, pas d'un essai sur votre appareil : à vérifier.

## 1. Deux façons de « refaire » le logiciel TASCAM

La US-16x08 contient un DSP (EQ, compresseur, mixeur, routage des sorties) piloté par le
*Settings Panel* TASCAM. Ce panneau parle au boîtier par des **requêtes USB propriétaires**
envoyées via le pilote TASCAM. TASCAM ne publie ni ce protocole ni d'API.

| | A. Traitement logiciel (choisi) | B. Piloter le DSP matériel |
|---|---|---|
| Principe | Diligence reçoit les 16 entrées en ASIO, fait EQ / comp / mix / routage dans le PC, renvoie vers les 8 sorties | Diligence envoie au boîtier les mêmes commandes que le Settings Panel |
| Latence | Latence ASIO aller-retour (≈ 3 à 8 ms selon le buffer) | ≈ 0 ms (monitoring direct dans le boîtier) |
| Limites | Rien, au-delà de ce que le CPU permet : plus de bandes d'EQ, des plugins VST, des bus en plus, un routage libre | Limité exactement à ce que le DSP TASCAM sait faire |
| Faisabilité sous Windows | ✅ Fait | ⚠️ Difficile : le pilote TASCAM possède le périphérique USB, on ne peut pas lui envoyer de requêtes sans passer par lui, et il n'a pas d'API publique |
| Risque | Aucun | Mauvaise commande = comportement imprévu ; à refaire à chaque mise à jour de firmware |

**Choix de cette base : A.** C'est ce qui permet de remplacer *aussi* VB-Matrix et Reaper,
puisque tout le signal passe déjà par Diligence. Les paramètres ont été calqués sur ceux de
la console TASCAM pour que vous retrouviez vos repères.

**Pour B plus tard :** le pilote Linux `snd-usb-audio` contient un module
`mixer_us16x08.c` (contribution communautaire) qui documente par rétro-ingénierie les
commandes du DSP (EQ, compresseur, routage, meters). Sous Windows, il faudrait soit que le
pilote TASCAM accepte ces requêtes depuis une autre application **[HYPOTHÈSE non vérifiée]**,
soit capturer le trafic USB du Settings Panel (USBPcap + Wireshark) pour le rejouer. C'est un
chantier de recherche séparé ; je ne le recommande que si la latence de A vous gêne en
pratique pour le retour casque.

## 2. Correspondance avec le Settings Panel TASCAM

| Settings Panel / DSP Mixer TASCAM | Dans Diligence | Remarque |
|---|---|---|
| Fréquence d'échantillonnage | *PARAMÈTRES → Interface audio* (ou pastille FRÉQUENCE en haut) | 44,1 / 48 / 88,2 / 96 kHz |
| Taille de buffer | Carte *Interface audio* ou pastille BUFFER en haut | Réglée par Diligence via ASIO. **[HYPOTHÈSE]** Si le pilote n'accepte qu'une taille, bouton *Panneau du pilote* (ouvert depuis Diligence, qui suit le changement tout seul) |
| Phase (Ø) par canal | Bouton `Ø` | |
| EQ Low (shelf) : gain, fréquence | Potards *Low / Freq* | ±12 dB, 32 Hz – 1,6 kHz **[HYPOTHÈSE sur les bornes]** |
| EQ Low-Mid (peak) : gain, fréquence, Q | *Lo-Mid / Freq / Q* | ±12 dB, 32 Hz – 16 kHz, Q 0,25 – 16 **[HYPOTHÈSE]** |
| EQ High-Mid (peak) : gain, fréquence, Q | *Hi-Mid / Freq / Q* | idem |
| EQ High (shelf) : gain, fréquence | *High / Freq* | ±12 dB, 1,7 – 18 kHz **[HYPOTHÈSE]** |
| EQ On/Off | Bouton `EQ` | |
| Compresseur : threshold, ratio, attack, release, gain | Potards du panneau Compresseur | -32 – 0 dB, 1:1 – 20:1, 2 – 200 ms, 10 – 1000 ms, 0 – +20 dB **[HYPOTHÈSE]** |
| Compresseur On/Off | Bouton `CMP` | |
| Meter de réduction de gain | Barre jaune à droite du compresseur | |
| Pan | Potard de pan | Loi à puissance constante (-3 dB au centre) |
| Fader canal, Mute, Solo | Fader, `M`, `S` | Solo = solo-in-place sur le Master |
| Link stéréo (paires 1-2, 3-4…) | Bouton `LNK` sur les canaux impairs | Le canal pair suit les réglages du canal impair ; le pan devient une balance |
| Fader Master | Tranche MASTER | |
| Routage des sorties ligne (Master ou retours ordinateur) | Onglet *Routage* | Bien plus libre : n'importe quelle source vers n'importe quelle sortie, avec gain |
| Meters entrées / sorties | Vu-mètres des tranches, du Master, et en haut des colonnes du routage | |
| Gain des préamplis, fantôme 48 V | — | Réglages physiques en façade, non pilotables (ni par TASCAM ni par nous) |

En plus du logiciel TASCAM : un **trim numérique** ±24 dB par canal, la **courbe d'EQ**,
le **MIDI Learn** sur tous les paramètres, et la **sauvegarde de session**.

## 3. Matériel (profil `TascamUS16x08.cpp`)

- 8 entrées micro XLR (1-8), 8 entrées ligne TRS (9-16) ; 9-10 compatibles instrument **[HYPOTHÈSE]**.
- 8 sorties ligne TRS ; le casque reprend les sorties 1-2 **[HYPOTHÈSE]**.
- MIDI IN/OUT DIN : apparaît comme un port MIDI Windows, donc utilisable dans le MIDI Learn.
- Détection du pilote : nom ASIO contenant `US-16x08` ou `TASCAM` **[HYPOTHÈSE : à confirmer]**.

## 4. Se passer complètement du Settings Panel, de VB-Matrix et de Reaper

| Besoin | Où c'est fait | Dépendance restante |
|---|---|---|
| EQ, compresseur, mixage, routage des sorties | Diligence | Aucune |
| Fréquence d'échantillonnage | Diligence (PARAMÈTRES → Interface audio) | Aucune |
| Taille de buffer | Diligence (liste fournie par le pilote) | **[HYPOTHÈSE]** Si le pilote l'impose : son panneau, ouvert depuis Diligence |
| DSP Mixer interne de la Tascam | Doit rester neutre | À l'étude : voir section 6 |
| Routage entre sources et sorties (rôle de Reaper) | Matrice + 8 bus | Aucune |
| Matrice VB-Matrix (entrées / sorties Windows) | 8 entrées et 8 sorties externes dans la matrice | Aucune appli VB-Audio |
| Son des applis Windows vers la matrice | Capture par processus WASAPI | Windows 10 2004+ ; aucun pilote |
| Mix vers une appli (micro Discord/OBS) | Sortie externe 1 = VB-Cable | Pilote VB-Cable (gratuit, sans appli) |
| Firmware de la Tascam | — | Outil TASCAM (rare) |

Le pilote TASCAM reste indispensable : c'est lui qui fournit l'ASIO à Windows.

## 5. Ce qui reste à faire

- Plugins VST3 par tranche et par bus (si utile).
- Retour MIDI vers le contrôleur (LED des boutons, faders motorisés du contrôleur DIY).
- Scènes / snapshots de routage.
- Éventuellement : pilote virtuel maison pour remplacer VB-Cable (plusieurs mois + certificat de signature).

## 6. Piloter / remettre à plat le DSP Mixer depuis Diligence : faisabilité

**Ce qu'on sait (pilote Linux `mixer_us16x08.c`).** Le DSP se commande par des requêtes USB
« vendor » sur le point de contrôle 0 : chaque commande est un petit paquet d'octets
(EQ, compresseur, mute, fader, routage des sorties, lecture des meters). Le protocole est
donc connu ; une remise à plat = envoyer « EQ off, comp off, faders à 0 dB, routage
ordinateur → sorties ».

**Le vrai obstacle est Windows.** Le pilote TASCAM possède l'USB : une autre application
ne peut pas envoyer de requêtes au boîtier sans passer par lui. Trois cas possibles :

| Cas | Comment le savoir | Résultat pour Diligence |
|---|---|---|
| A. Le pilote fournit une DLL avec une fonction de requête « vendor » (les pilotes USB audio du marché, comme ceux de Thesycon, en ont une) | Bouton *Diagnostic du pilote* : les fonctions trouvées sont entre crochets | ✅ Pilotage complet du DSP : quelques jours de travail, sans risque pour le matériel |
| B. Le Settings Panel parle au pilote par des commandes internes (IOCTL) non publiées | Capture avec *API Monitor* pendant qu'on bouge un réglage du Settings Panel | ⚠️ Faisable en rejouant les commandes capturées, plus long (1 à 2 semaines), à revérifier à chaque mise à jour du pilote |
| C. Aucune porte d'entrée | Ni A ni B | ❌ Il faudrait remplacer le pilote TASCAM lui-même (des mois, signature Microsoft) : non recommandé |

**[HYPOTHÈSE]** Le DSP Mixer garde peut-être ses réglages dans le boîtier : une fois remis à plat
une seule fois, il n'y aurait plus jamais besoin du Settings Panel, même sans pilotage.

**Résultat sur le PC de Tom (29/11/2026, diagnostic v0.4).**
- Fréquences 44,1 / 48 / 88,2 / 96 kHz ; **un seul buffer proposé (128)** : le pilote impose la taille,
  elle se change dans le panneau du pilote (bouton *Panneau du pilote* de Diligence), Diligence suit.
- `us_asio.dll` n'exporte que les points d'entrée COM (DllGetClassObject…) : pilote ASIO pur.
  Aucune DLL du pilote n'exporte de requête « vendor » : **le cas A est exclu**.
- La conclusion « probablement faisable » de la v0.4 était un faux positif (méthodes Qt `addSpacing`
  du Settings Panel). Corrigé en v0.4.1 : bibliothèques tierces ignorées, mots entiers, noms C++ décorés exclus.
- Reste à départager B et C : le diagnostic v0.4.1 lit aussi les **imports** de `US-16x08_SettingsPanel.exe`.
  S'il importe `DeviceIoControl`, le panneau parle au pilote `us-16x08.sys` par IOCTL (cas B).

Étape suivante : lancer *Diagnostic du pilote* sur le PC et envoyer le rapport
(il est copié dans le presse-papiers et enregistré dans `%APPDATA%\Diligence\diagnostic-pilote.txt`).
