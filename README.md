<div align="center">

<img src="Resources/icon.png" alt="Logo de Diligence" width="96" />

# Diligence

**La console de mixage et de routage audio tout-en-un pour Windows — projet [Seeworld](https://diligence.seeworld.fr/).**<br>
Remplace votre DAW de routage, votre matrice virtuelle et le panneau de votre carte son, en une seule application gratuite et libre.

[![Site officiel](https://img.shields.io/badge/site-diligence.seeworld.fr-ffb7b5?style=flat&labelColor=201313)](https://diligence.seeworld.fr/)
[![Dernière version](https://img.shields.io/github/v/release/TakDai/Diligence?include_prereleases&label=version&color=ffb7b5&labelColor=201313)](https://github.com/TakDai/Diligence/releases)
[![Windows 10/11](https://img.shields.io/badge/Windows-10%20%2F%2011%20x64-0e0e10?logo=windows)](https://github.com/TakDai/Diligence/releases)
[![Compilation](https://img.shields.io/github/actions/workflow/status/TakDai/Diligence/build-windows.yml?branch=main&label=build)](https://github.com/TakDai/Diligence/actions)
[![Licence AGPLv3](https://img.shields.io/badge/licence-AGPLv3-5fd08d?labelColor=14301f)](LICENSE)

**[Site officiel](https://diligence.seeworld.fr/)** · **[Télécharger](https://github.com/TakDai/Diligence/releases)** · [Guide de démarrage](docs/GUIDE.md) · [Fonctionnalités](docs/FONCTIONNALITES.md) · [Interfaces audio](profiles/README.md) · [Contribuer](CONTRIBUTING.md) · [Forge auto-hébergée](docs/FORGE-AUTOHEBERGEE.md)

![Console de Diligence](docs/capture-mixeur.png)

</div>

---

## Pourquoi Diligence

- **Un seul logiciel** : console de mixage, effets VST3, routage entre applications, retour casque très basse latence et intégration OBS dans une interface unifiée aux couleurs de **Seeworld**.
- **Très basse latence** : moteur temps réel C++20 sur le pilote ASIO de votre interface, avec chemin **Direct Monitor (Pré-FX)** pour le retour micro dans le casque.
- **Gratuit, libre et communautaire** : aucune fonction payante, code ouvert sous licence AGPLv3, développé par et pour la communauté.

## Ce que fait Diligence

| Domaine | Fonctionnalités principales |
| --- | --- |
| **Console & Monitoring** | Jusqu'à 32 voies d'entrée, **64 groupes stéréo dynamiques** (créables/supprimables, coût CPU nul sur les libres), Master, mute, solo, pan, liaison stéréo, **retour casque très basse latence (`MON` Pré-FX / Post-FX, DIM -15 dB)** et vu-mètres synchronisés. |
| **Effets (FX)** | EQ 4 bandes et compresseur intégrés, hôte **VST3**, chaînes par voie et par groupe, mode FX/Brut et Stéréo/Mono par envoi. |
| **Routage & Câblage** | Vue **Groupes** (cartes repliables + **schéma de câblage visuel en direct**) et vue **Grille** complète. |
| **Applications Windows** | Capture directe du son par application (Discord, navigateur, jeux…) sans câble virtuel, multi-interface audio simultané. |
| **Streaming & OBS** | Plugin OBS Studio optionnel à l'installation (32 bus audio) + panneau **OBS MegaDock** intégré (`http://127.0.0.1:17420/megadock`). |
| **Réseau & Contrôle** | **VBAN natif** avec **Whitelist / Blacklist**, **MIDI Learn** sur n'importe quel contrôleur, configurations nommées, et **Modules** activables à la carte. |

Le détail est dans [Fonctionnalités](docs/FONCTIONNALITES.md).

## Installer en 3 étapes

1. Téléchargez **`Diligence-Setup-<version>.exe`** depuis [diligence.seeworld.fr](https://diligence.seeworld.fr/) ou [GitHub Releases](https://github.com/TakDai/Diligence/releases).
2. Lancez l'installateur et choisissez vos composants (Diligence, pilote virtuel *Diligence ASIO*, plugin *OBS Studio*, profils d'interfaces).
3. Ouvrez Diligence : l'assistant de premier lancement adapte l'interface à votre usage (Streaming, Home studio, Console simple ou Complet).

- **Système requis** : Windows 10 (2004+) ou Windows 11, 64 bits.
- **Version portable** : `Diligence-Portable-<version>.zip` (aucune écriture dans le registre ni `%APPDATA%`).
- **winget** : `winget install TakDai.Diligence`.

## Organisation communautaire & branches par features

Pour faciliter les contributions sur **GitHub** et sur la **forge auto-hébergée** (Forgejo / Gitea), le dépôt suit une organisation stricte par branches de features :

| Branche / Préfixe | Rôle |
| --- | --- |
| `main` | Version stable publiée (tags `vX.Y.Z`) |
| `develop` | Intégration continue des nouvelles fonctionnalités (bêtas `vX.Y.Z-beta.N`) |
| `feat/audio-*` | Moteur DSP, monitoring basse latence, ASIO, multi-interface |
| `feat/ui-*` | Interface graphique, DA Seeworld, thèmes, ergonomie |
| `feat/routing-*` | Matrice, groupes, VB-Matrix, capture Applis Windows |
| `feat/obs-*` | Plugin OBS Studio et panneau OBS MegaDock |
| `feat/network-*` | VBAN réseau, filtrage, contrôle distant |
| `feat/device-*` | Profils JSON d'interfaces audio |
| `fix/*` · `docs/*` · `ci/*` | Correctifs ciblés, documentation, intégration continue |

Consultez [CONTRIBUTING.md](CONTRIBUTING.md) pour ouvrir une PR et [docs/FORGE-AUTOHEBERGEE.md](docs/FORGE-AUTOHEBERGEE.md) pour le miroir auto-hébergé.

## Documentation

- [Guide d'utilisation](docs/GUIDE.md) : installation, premier son, routage, Discord et OBS, MIDI.
- [Fonctionnalités](docs/FONCTIONNALITES.md) : tour complet de chaque page.
- [Profils d'interfaces](profiles/README.md) : ajouter ou corriger le profil JSON d'une carte son.
- [Développement](docs/DEVELOPPEMENT.md) : architecture du code, compilation, tests.
- [Forge auto-hébergée](docs/FORGE-AUTOHEBERGEE.md) : miroir Forgejo / Gitea, CI communautaire et protection de branches.
- [Publier une version](docs/PUBLIER.md) · [Traduire](docs/TRADUIRE.md) · [TASCAM US-16x08](docs/TASCAM-US16x08.md).

## Licence et remerciements

Diligence est distribué sous licence [GNU AGPL v3.0](LICENSE). Il s'appuie sur [JUCE](https://juce.com/), les SDK ASIO et VST3 de Steinberg, [OBS Studio](https://obsproject.com/), la police libre **Glacial Indifference** (OFL) et les pilotes de [VB-Audio](https://vb-audio.com/) : voir [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md).
