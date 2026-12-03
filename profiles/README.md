# Profils d'interfaces audio

Chaque fichier `.json` décrit une carte son : le nom de ses prises, la paire de sorties du Master, les fréquences et tailles de buffer conseillées et des notes affichées dans **Paramètres → Interface audio**.

Diligence fonctionne avec **toute** interface ASIO même sans profil (profil générique : noms donnés par le pilote). Un profil rend simplement l'interface plus claire.

## Où Diligence lit les profils

1. Les profils intégrés à l'application.
2. `profiles/` à côté de `Diligence.exe` (installés avec Diligence, ce dossier du dépôt).
3. `%APPDATA%\Diligence\profiles\` : vos profils personnels, sans rien recompiler.

Un profil qui reprend l'`id` d'un autre le remplace. Le dernier chargé gagne.

## Proposer le profil de votre interface

1. Copiez [`_template/profile.json`](_template/profile.json) dans `%APPDATA%\Diligence\profiles\` et renommez-le.
2. Remplissez-le (voir le tableau ci-dessous) et relancez Diligence : **Paramètres → Interface audio** doit afficher votre profil. En cas d'erreur, le journal (`Paramètres → Journal`) dit quelle ligne pose problème.
3. Ouvrez une pull request qui ajoute le fichier dans `profiles/<marque>/<modele>.json`, ou joignez-le à un ticket « Nouvelle interface audio ».

Les tests automatiques de la CI vérifient chaque profil du dossier.

| Champ | Obligatoire | Description |
| --- | --- | --- |
| `schema` | oui | Toujours `1`. |
| `id` | oui | Minuscules, chiffres et tirets : `marque-modele`. Unique. |
| `name` | oui | Nom affiché. |
| `match.asio` | oui | Un ou plusieurs fragments du nom du pilote ASIO, tel qu'affiché dans Paramètres. |
| `inputs`, `outputs` | oui | Une entrée par prise : `name`, `connector` (XLR, TRS, combo, Hi-Z…), `phantom` (entrées). |
| `masterOutput` | non | Index (à partir de 0) de la sortie gauche de la paire Master. 0 par défaut. |
| `sampleRates`, `bufferSizes` | non | Valeurs proposées dans Diligence. |
| `midiPort` | non | Fragment du nom du port MIDI de l'interface. |
| `status` | non | `community` (testé par vous) ou `verified` (testé par un mainteneur). |
| `notes` | non | Conseils affichés à l'utilisateur. |

Le schéma complet est dans [`_schema/profile.schema.json`](_schema/profile.schema.json). Pour que VS Code complète et vérifie votre fichier, ajoutez en tête : `"$schema": "https://raw.githubusercontent.com/TakDai/Diligence/main/profiles/_schema/profile.schema.json"`.

**Nombre d'entrées** : la console affiche jusqu'à 32 voies. Quand Diligence détecte une interface qui a plus de 16 entrées, il propose de redémarrer et la console s'élargit (le routage enregistré est recalé automatiquement). Au-delà de 32 entrées, seules les 32 premières sont affichées.
