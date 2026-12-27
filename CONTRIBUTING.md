# Contribuer à Diligence

Merci de vouloir aider ! Diligence est un projet libre (licence [AGPLv3](LICENSE)) : toute contribution est publiée sous cette même licence.

## Par où commencer

| Vous voulez… | Ce qu'il faut faire |
| --- | --- |
| Signaler un bug | Bouton **Bug** dans Diligence (Paramètres → Journal), ou [ouvrir un ticket « Bug »](https://github.com/TakDai/Diligence/issues/new/choose). Joignez le journal `%APPDATA%\Diligence\diligence.log`. |
| Faire prendre en charge votre carte son | Ticket « Nouvelle interface audio » avec le nom du pilote ASIO et la liste des entrées/sorties. Les profils au format JSON arrivent dans la phase 2 du plan V1 : vous pourrez alors les proposer sans compiler. |
| Partager votre setup (stream, podcast, studio…) | Ticket « Partager un setup » avec une capture et votre configuration exportée (Paramètres → Session). |
| Proposer une idée | Ticket « Idée ». Décrivez le besoin avant la solution. |
| Corriger ou ajouter du code | Ouvrez d'abord un ticket pour en discuter, puis une pull request liée à ce ticket. |

Les tickets marqués `bon-premier-ticket` sont faits pour une première contribution.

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

- **C++20, style JUCE** : 4 espaces, accolades sur leur propre ligne, espace avant les parenthèses d'appel (`foo (x)`), comme le reste du code.
- **Thread audio** : dans `processBlock` et tout ce qu'il appelle, aucune allocation mémoire, aucun verrou bloquant, aucun journal, aucun appel Windows ou COM. Passez par des valeurs atomiques ou des files sans verrou.
- **Thread de l'interface** : aucune énumération lente (WASAPI, COM, registre) en boucle ; faites-la en tâche de fond et lisez le résultat.
- **Textes accentués** : passez par `fr ("…")` (`Source/Core/Text.h`) pour que l'UTF-8 soit correct sous MSVC.
- **Tests** : toute logique du moteur (DSP, routage, MIDI, sessions) vient avec un test dans `Tests/`. La CI compile et lance les tests sur Windows à chaque pull request.
- **Interfaces audio** : aucun code spécifique à une marque en dehors de `Source/Devices/`.
- **Version** : seul `project(Diligence VERSION x.y.z)` dans `CMakeLists.txt` fait foi ; ne la changez pas dans une pull request, le mainteneur s'en charge à la publication.

## Pull requests

1. Une pull request = un sujet. Gardez-la petite si possible.
2. Liez le ticket concerné (`Corrige #12`).
3. Décrivez ce que vous avez testé, et sur quelle interface audio.
4. La CI doit être verte (compilation Windows + tests).
5. Messages de commit : `fix(zone): …`, `feat(zone): …`, `docs: …`, en français ou en anglais.

## Ce qui ne sera pas accepté

- Des pilotes non signés ou qui demandent le mode test de Windows.
- La redistribution de logiciels VB-Audio payants (Matrix, Coconut, Cable A+B…) ou de tout logiciel sans droit de redistribution.
- Du code copié sous une licence incompatible avec l'AGPLv3.
- Une fonction réservée aux donateurs : Diligence reste entièrement gratuit.

## Comportement

Ce projet suit un [code de conduite](CODE_OF_CONDUCT.md). Pour une faille de sécurité, suivez [SECURITY.md](SECURITY.md) plutôt qu'un ticket public.
