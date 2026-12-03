<div align="center">

<img src="Resources/icon.png" alt="Logo de Diligence" width="96" />

# Diligence

**La console de mixage et de routage audio tout-en-un pour Windows.**<br>
Remplace votre DAW de routage, votre matrice virtuelle et le panneau de votre carte son, en une seule application gratuite.

[![Dernière version](https://img.shields.io/github/v/release/TakDai/Diligence?label=version&color=ff8c00)](https://github.com/TakDai/Diligence/releases/latest)
[![Windows 10/11](https://img.shields.io/badge/Windows-10%20%2F%2011%20x64-0078D6?logo=windows)](https://github.com/TakDai/Diligence/releases/latest)
[![Compilation](https://img.shields.io/github/actions/workflow/status/TakDai/Diligence/build-windows.yml?branch=main&label=compilation)](https://github.com/TakDai/Diligence/actions)
[![Licence AGPLv3](https://img.shields.io/badge/licence-AGPLv3-blue)](LICENSE)

**[Télécharger](https://github.com/TakDai/Diligence/releases/latest)** · [Guide de démarrage](docs/GUIDE.md) · [Fonctionnalités](docs/FONCTIONNALITES.md) · [Interfaces audio](profiles/README.md) · [Contribuer](CONTRIBUTING.md)

![Console de Diligence](docs/capture-mixeur.png)

</div>

## Pourquoi Diligence

- **Un seul logiciel** : mixage, effets, routage entre applications et pilotage de votre interface, sans Reaper, VB-Matrix ni panneau du fabricant ouverts à côté.
- **Basse latence** : traitement en temps réel sur le pilote ASIO de votre carte son.
- **Gratuit et libre** : aucune fonction payante, code ouvert sous licence AGPLv3.

## Ce que fait Diligence

| | |
| --- | --- |
| **Console** | Voies d'entrée, 8 groupes stéréo et Master, mute, solo, pan, liaison stéréo, vu-mètres. |
| **Effets** | EQ 4 bandes et compresseur intégrés, plugins VST3, chaînes par voie et par groupe. |
| **Routage** | Vue Groupes (cartes « reçoit → volume → envoie vers ») et grille complète façon matrice. |
| **Applications Windows** | Capte le son de Discord, du navigateur, d'un jeu… sans câble virtuel, et choisit où chaque appli sort. |
| **Streaming** | Plugin OBS (une source audio par groupe), micro virtuel pour Discord, VBAN réseau. |
| **Contrôle** | MIDI Learn sur n'importe quel contrôleur, configurations nommées rappelables en un clic. |

Le détail est dans [Fonctionnalités](docs/FONCTIONNALITES.md).

## Installer en 3 étapes

1. Téléchargez **`Diligence-Setup-<version>.exe`** depuis la [dernière version](https://github.com/TakDai/Diligence/releases/latest).
2. Lancez l'installateur et gardez l'installation **Standard**.
3. Ouvrez Diligence : votre interface ASIO est détectée, suivez le [guide de démarrage](docs/GUIDE.md).

Windows 10 version 2004 ou plus récent, ou Windows 11, 64 bits. Les mises à jour sont proposées dans l'application et vérifiées avant installation (canal Stable, ou Bêta pour tester les nouveautés en avant-première).

Autres façons d'installer :
- **Version portable** : `Diligence-Portable-<version>.zip`, à décompresser n'importe où (clé USB…). Rien n'est écrit dans le registre ni dans `%APPDATA%`.
- **winget** (dès la V1) : `winget install TakDai.Diligence`.

## Interfaces audio

Diligence fonctionne avec **toute interface ASIO**. Les interfaces qui ont un profil affichent en plus le nom de leurs prises et des réglages conseillés.

| Interface | Statut |
| --- | --- |
| TASCAM US-16x08 | Vérifié |
| Toute autre interface ASIO | Générique (noms donnés par le pilote) |

Votre carte son n'est pas listée ? Exportez son profil depuis **Paramètres** et [proposez-le](profiles/README.md) : c'est un simple fichier JSON.

## Documentation

- [Guide d'utilisation](docs/GUIDE.md) : installation, premier son, routage, Discord et OBS, MIDI.
- [Fonctionnalités](docs/FONCTIONNALITES.md) : tout ce que fait chaque page.
- [Profils d'interfaces](profiles/README.md) : ajouter ou corriger le profil d'une carte son.
- [TASCAM US-16x08](docs/TASCAM-US16x08.md) : notes techniques sur l'interface d'origine du projet.
- [Développement](docs/DEVELOPPEMENT.md) : architecture du code, compilation, tests.
- [Publier une version](docs/PUBLIER.md) : versions stables et bêta, version portable, winget.
- [Traduire](docs/TRADUIRE.md) : ajouter ou corriger une langue de l'interface.

Un problème ? Le bouton **Bug** de Diligence ouvre un ticket pré-rempli, ou [ouvrez-en un ici](https://github.com/TakDai/Diligence/issues/new/choose).

## Contribuer

Profil de carte son, setup partagé, traduction ou code : toutes les contributions sont les bienvenues. Commencez par [CONTRIBUTING.md](CONTRIBUTING.md) et les tickets [`bon-premier-ticket`](https://github.com/TakDai/Diligence/labels/bon-premier-ticket).

## Soutenir Diligence

Diligence est développé bénévolement et restera gratuit, sans fonction payante. Si l'application vous rend service, vous pourrez bientôt soutenir son développement sur Patreon (bouton **Soutenir** dans l'application et page **Paramètres → À propos**). Les dons servent à acheter du matériel de test pour prendre en charge de nouvelles interfaces audio.

## Licence et remerciements

Diligence est distribué sous licence [GNU AGPL v3.0](LICENSE). Il s'appuie sur [JUCE](https://juce.com/), les SDK ASIO et VST3 de Steinberg, [OBS Studio](https://obsproject.com/) et les pilotes de [VB-Audio](https://vb-audio.com/) : voir [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md).
