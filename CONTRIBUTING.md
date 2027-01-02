# Contribuer à Diligence

Merci de vouloir aider ! Diligence est un projet libre (licence [AGPLv3](LICENSE)) de l'écosystème [Seeworld](https://diligence.seeworld.fr/) : toute contribution est publiée sous cette même licence.

## Par où commencer

| Vous voulez… | Ce qu'il faut faire |
| --- | --- |
| Signaler un bug | Bouton **Bug** dans Diligence, ou [ouvrir un ticket « Bug »](https://github.com/TakDai/Diligence/issues/new/choose). Joignez le journal `%APPDATA%\Diligence\diligence.log`. |
| Faire prendre en charge votre carte son | Exportez votre profil JSON depuis **Paramètres → Interface / Diagnostic** et ouvrez une PR `feat/device-<modele>` (voir [profiles/README.md](profiles/README.md)). |
| Partager votre setup (stream, podcast, studio…) | Ticket « Partager un setup » avec une capture et votre configuration exportée (Paramètres → Session). |
| Proposer une idée | Ticket « Idée ». Décrivez le besoin avant la solution. |
| Corriger ou ajouter du code | Ouvrez un ticket (ou prenez un ticket [`bon-premier-ticket`](https://github.com/TakDai/Diligence/labels/bon-premier-ticket)), créez une branche dédiée depuis `develop`, puis ouvrez une pull request vers `develop`. |

## Catégorisation par branches (GitHub & Forge auto-hébergée)

Toutes les contributions suivent une convention de nommage unique afin que la communauté identifie immédiatement le domaine de chaque chantier :

| Branche / Préfixe | Cible PR | Domaine couvert | Label associé |
| --- | --- | --- | --- |
| `main` | — | Code stable prêt à publier (tags `vX.Y.Z`) | — |
| `develop` | `main` | Branche d'intégration continue (bêtas `vX.Y.Z-beta.N`) | — |
| `feat/audio-<nom>` | `develop` | DSP, monitoring très basse latence, ASIO, multi-interface | `area:audio` |
| `feat/ui-<nom>` | `develop` | Interface graphique, DA Seeworld, thèmes, ergonomie, traductions | `area:ui` |
| `feat/routing-<nom>` | `develop` | Matrice, groupes, VB-Matrix, capture Applis Windows | `area:routing` |
| `feat/obs-<nom>` | `develop` | Plugin OBS Studio et serveur OBS MegaDock | `area:obs` |
| `feat/network-<nom>` | `develop` | VBAN réseau, filtrage Whitelist/Blacklist, contrôle distant | `area:network` |
| `feat/device-<nom>` | `develop` | Profils JSON d'interfaces audio et diagnostics pilotes | `area:device` |
| `fix/<zone>-<nom>` | `develop` | Correctif de bug ciblé | `bug` |
| `docs/<nom>` | `develop` | Documentation, guides, captures | `documentation` |
| `ci/<nom>` | `develop` | Workflows GitHub Actions / Forgejo Actions, packaging | — |
| `release/vX.Y.Z` | `main` | Préparation de publication (version, changelog, notes) | — |

Exemples : `feat/audio-monitoring`, `feat/ui-seeworld-da`, `feat/device-focusrite-2i2`, `fix/routing-vaio-sync`.

Pour la configuration du miroir sur une forge auto-hébergée (Forgejo / Gitea), voir [docs/FORGE-AUTOHEBERGEE.md](docs/FORGE-AUTOHEBERGEE.md).

## Compiler Diligence

**Le plus simple (Windows)** : `installer\Construire-installateur.bat` installe les outils manquants (Visual Studio Build Tools, CMake, Git, Inno Setup), récupère le SDK ASIO, compile, lance les tests et produit l'installateur.

**À la main** (terminal « x64 Native Tools Command Prompt for VS 2022 ») :

```bat
cmake -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --parallel
build\DiligenceTests_artefacts\Release\DiligenceTests.exe
```

- JUCE 8.0.15 est téléchargé automatiquement par CMake.
- ASIO est activé par défaut : JUCE embarque ses propres en-têtes ASIO (depuis 8.0.11), le SDK Steinberg n'est plus nécessaire pour compiler l'application.
- `-DDILIGENCE_BUILD_PLUGIN_TEST=ON` compile aussi le test d'hébergement VST3.
- Le code compile aussi sous Linux pour les tests du moteur (sans ASIO ni capture Windows).

Si votre dossier source est dans OneDrive, compilez ailleurs (par exemple `C:\DiligenceBuild`) pour éviter les synchronisations pendant la compilation.

## Règles du code

- **C++20, style JUCE** : 4 espaces, accolades sur leur propre ligne, espace avant les parenthèses d'appel (`foo (x)`).
- **Thread audio** : dans `processBlock` / `processChunk` et tout ce qu'il appelle, **aucune allocation mémoire, aucun verrou bloquant, aucun journal, aucun appel Windows ou COM**. Passez par des valeurs atomiques ou des files sans verrou.
- **Thread de l'interface** : aucune énumération lente (WASAPI, COM, registre) en boucle ; faites-la en tâche de fond.
- **Textes accentués** : passez par `fr ("…")` (`Source/Core/Text.h`) pour la compatibilité UTF-8 MSVC et la traduction.
- **Tests** : toute logique du moteur (DSP, routage, monitoring, MIDI, sessions, VBAN) vient avec un test dans `Tests/`. La CI compile et lance les tests sous Windows et Linux (ASan/UBSan) à chaque PR.
- **Interfaces audio** : aucun code spécifique à une marque en dehors de `Source/Devices/` et `profiles/`.
- **Version** : seul `project(Diligence VERSION x.y.z)` dans `CMakeLists.txt` fait foi ; ne la modifiez pas dans une PR de feature.

## Pull requests

1. Partez de `develop` avec une branche nommée selon la convention ci-dessus.
2. Une pull request = un sujet. Liez le ticket concerné (`Corrige #12`).
3. Décrivez ce que vous avez testé (et sur quelle interface audio / quel thème).
4. La CI doit être verte (Windows Release + Linux sanitizers).
5. Messages de commit : `feat(zone): …`, `fix(zone): …`, `docs: …`, `ci: …`.

## Ce qui ne sera pas accepté

- Des pilotes non signés ou qui demandent le mode test de Windows.
- La redistribution de logiciels VB-Audio payants ou sans droit de redistribution.
- Du code incompatible avec la licence AGPLv3.
- Une fonction réservée aux donateurs : Diligence reste entièrement gratuit.

## Comportement

Ce projet suit un [code de conduite](CODE_OF_CONDUCT.md). Pour une faille de sécurité, suivez [SECURITY.md](SECURITY.md).
