## Diligence v1.0.0-beta.1 : première bêta de la V1

Cette version est une **pré-version** destinée aux testeurs. Elle n'est proposée par la mise à jour automatique qu'aux utilisateurs qui ont choisi le canal **Bêta** (Paramètres → Session). Si vous cherchez une version stable, restez sur la v0.20.6.

### Nouveautés

- **Assistant de premier lancement** et page **Paramètres → Modules** : chaque setup (streaming et jeu, home studio, console simple…) n'affiche que ce dont il a besoin. Rien n'est supprimé, tout se réactive à tout moment.
- **Interface en anglais** : choix de la langue dans Paramètres → Affichage (automatique, français ou anglais).
- **Console jusqu'à 32 voies** selon le nombre d'entrées de l'interface détectée.
- **Profils d'interfaces audio** en JSON (dossier `profiles/`) et export du profil actif depuis Paramètres → Diagnostic matériel, pour proposer le profil de votre carte son.
- **Mises à jour vérifiées** : téléchargement limité aux releases GitHub du projet et contrôle de l'empreinte SHA-256. Canal Stable ou Bêta au choix.
- **Version portable** : décompressez le .zip, tout reste dans le dossier `data` à côté de l'exe.
- **Installateur bilingue** avec choix des composants.
- Page **À propos** (version, licence, liens) et bouton **Soutenir**, qui n'apparaîtra qu'une fois la page Patreon créée.

### Correctifs

- Changement de fréquence d'échantillonnage VBAN sans réallocation dans le fil audio.
- Libération des effets retirés hors du fil audio, sans le bloquer.
- Verrou autour du chargement des plugins VST3.
- Démarrage automatique avec Windows réparé dans l'installateur.

### Projet

- Licence **AGPLv3** et mentions des composants tiers.
- Guide de contribution, code de conduite, politique de sécurité, modèles de tickets.
- Tests automatiques (Linux, avec ASan et UBSan) à chaque pull request.

### Téléchargements

- `Diligence-Setup-….exe` : installateur Windows (recommandé).
- `Diligence-Portable-….zip` : version portable, sans installation.
- `SHA256SUMS` : empreintes pour vérifier les fichiers.

Windows peut afficher un avertissement SmartScreen car l'exécutable n'est pas encore signé : « Informations complémentaires » puis « Exécuter quand même ».

Un souci ? Ouvrez un ticket avec le bouton **Bug** de l'application ou sur [GitHub](https://github.com/TakDai/Diligence/issues), en joignant le journal (Paramètres → Journal).
