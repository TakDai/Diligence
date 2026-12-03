# Journal des modifications

Toutes les versions publiées de Diligence, la plus récente en premier.
Format inspiré de [Keep a Changelog](https://keepachangelog.com/fr/1.1.0/). Le détail de chaque version est sur la page [Releases](https://github.com/TakDai/Diligence/releases).

## [1.0.0-beta.1] - 2026-12-03

Première bêta de la V1, à tester avant la version stable.

- Licence AGPLv3 et mentions des composants tiers.
- Fichiers pour les contributeurs : guide de contribution, code de conduite, politique de sécurité, modèles de tickets et de pull requests.
- Correctifs temps réel : changement de fréquence VBAN sans réallocation, libération des effets sans bloquer, verrou des plugins VST3.
- Mises à jour vérifiées (origine GitHub et empreinte SHA-256) et canal Bêta au choix dans Paramètres → Session.
- Profils d'interfaces audio en JSON (dossier `profiles/`), export du profil actif.
- Console jusqu'à 32 voies selon l'interface détectée.
- Interface en anglais, choix de la langue dans Paramètres → Affichage.
- Page Modules : chaque setup n'affiche que ce dont il a besoin ; assistant de premier lancement.
- Page À propos et bouton Soutenir (Patreon, dès que la page existe).
- Installateur bilingue à composants, version portable (.zip) et préparation de winget.

## [0.20.6] - 2026-12-02

- Plusieurs interfaces audio utilisées en même temps.
- Réparation en un clic du service audio Windows (erreur 0x800706CC).
- Prévention du conflit entre la sortie WDM et le pilote ASIO d'une même carte son.

## [0.20.5] - 2026-12-02

- Désactivation réelle des slots VB-Matrix non utilisés.
- Onglet Journal dans Paramètres.

## [0.20.4] - 2026-12-02

- Activation complète des sorties ASIO, contrôle forcé de VB-Matrix par Diligence.
- Bouton « Bug » qui ouvre un ticket GitHub pré-rempli.

## [0.20.3] - 2026-12-02

- Mise à jour automatique proposée à l'ouverture, démarrage plus rapide.

## [0.20.2] - 2026-12-02

- Corrige plusieurs causes d'absence de son (VB-Matrix VAIO, repli audio physique, minuterie DawBridge).

## [0.20.1] - 2026-12-01

- Corrige un blocage ou plantage au démarrage.

## [0.20.0] - 2026-12-01

- Pilote virtuel « Diligence ASIO » pour Ableton Live et les autres DAW.
- Grille limitée aux slots VB-Matrix actifs, VBAN dans la vue Groupes.

## [0.19.0] - 2026-12-01

- VBAN natif : réception et émission audio sur le réseau.

## [0.18.0] - 2026-12-01

- Composants optionnels dans l'installateur (VB-Audio, plugins VST). En 0.18.1 : voies masquées selon les entrées de l'interface.

## [0.17.0] - 2026-12-01

- Profil adaptatif à toute interface audio, VB-Cable devient optionnel.

## [0.16.0] - 2026-12-01

- Réglages VB-Matrix et VASIO dans Paramètres.

## [0.15.0] - 2026-11-29

- Première version publiée sur GitHub, avec CI Windows et installateur. Correctifs en 0.15.1 à 0.15.3 (grille VB-Matrix, images de l'installateur, en-têtes de grille).
