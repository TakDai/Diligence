# Mentions des composants tiers

Diligence est distribué sous licence **GNU AGPL v3.0** (voir [`LICENSE`](LICENSE)).
Ce fichier liste les composants tiers que Diligence utilise, leur licence, et la façon dont ils sont intégrés.
Les noms de produits cités sont des marques de leurs propriétaires respectifs ; Diligence n'est affilié à aucun d'eux.

| Composant | Utilisation dans Diligence | Licence | Fourni dans ce dépôt ? |
| --- | --- | --- | --- |
| [JUCE](https://juce.com/) 8.0.15 | Cadre de l'application (audio, interface, hôte de plugins) | AGPLv3 ou licence commerciale JUCE ; Diligence l'utilise sous **AGPLv3** | Non : téléchargé par CMake à la compilation |
| [SDK VST3 de Steinberg](https://github.com/steinbergmedia/vst3sdk) | Hébergement des plugins VST3 (fourni avec JUCE) | MIT depuis la version 3.8 ; GPLv3 ou propriétaire pour les versions antérieures | Non : inclus dans JUCE |
| [SDK ASIO de Steinberg](https://www.steinberg.net/developers/) | Accès basse latence aux interfaces audio et pilote virtuel « Diligence ASIO » | GPLv3 ou licence propriétaire Steinberg ; Diligence l'utilise sous **GPLv3** | Partiellement : JUCE embarque les en-têtes ASIO (depuis 8.0.11) ; le SDK complet reste téléchargé à la compilation pour le pilote virtuel |
| [OBS Studio](https://github.com/obsproject/obs-studio) (en-têtes libobs) | Plugin OBS `diligence-obs.dll` | GPLv2 ou ultérieure | Non : récupéré à la compilation |

## Compatibilité des licences

La GPLv3 (section 13) autorise explicitement la combinaison avec du code sous AGPLv3.
Le code sous « GPLv2 ou ultérieure » (libobs) peut être utilisé sous GPLv3, et la licence MIT (VST3 3.8+) est compatible avec l'AGPLv3.

## Logiciels VB-Audio

Diligence n'inclut et ne redistribue **aucun** logiciel VB-Audio.

- **VB-CABLE** : l'installateur peut, si l'utilisateur coche l'option, télécharger le pilote depuis le site officiel vb-audio.com puis l'installer.
  VB-CABLE est un donationware, toutes les participations sont bienvenues : [www.vb-cable.com](https://www.vb-cable.com).
- **VB-Audio Matrix / Matrix Coconut, Voicemeeter** : logiciels propriétaires de VB-Audio, à obtenir et installer par l'utilisateur.
  Diligence se contente de les piloter via leurs commandes documentées (VBAN-TEXT, fichier de configuration).
- **VBAN** est un protocole de VB-Audio ; Diligence en propose une implémentation indépendante.

## Outils de compilation (non inclus dans le programme)

- [Inno Setup](https://jrsoftware.org/isinfo.php) : génération de l'installateur Windows, sous sa propre licence.
- [CMake](https://cmake.org/) et Microsoft Visual C++ : compilation.

## Marques

ASIO et VST sont des marques de Steinberg Media Technologies GmbH.
TASCAM et US-16x08 sont des marques de TEAC Corporation.
OBS Studio est une marque de l'OBS Project.
VB-Audio, VB-CABLE, Voicemeeter et VBAN sont des marques de VB-Audio Software.
Windows est une marque de Microsoft Corporation.
