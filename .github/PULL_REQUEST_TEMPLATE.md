## Ce que fait cette pull request

<!-- Une ou deux phrases claires. Liez le ticket : « Corrige #12 ». -->

## Catégorie de la branche

- [ ] `feat/audio-*` (Moteur DSP, monitoring basse latence, ASIO, multi-interface)
- [ ] `feat/ui-*` (Interface, DA Seeworld, ergonomie, traductions)
- [ ] `feat/routing-*` (Matrice, groupes, VB-Matrix, Applis Windows)
- [ ] `feat/obs-*` (Plugin OBS Studio, MegaDock)
- [ ] `feat/network-*` (VBAN réseau, filtrage)
- [ ] `feat/device-*` (Profil d'interface JSON)
- [ ] `fix/*` · `docs/*` · `ci/*`

## Comment l'avez-vous testée ?

<!-- Interface audio, pilote, fréquence et buffer ; captures d'écran si modification visuelle. -->

## Vérifications

- [ ] Branche créée depuis `develop` et PR ciblant `develop` (sauf `release/*` vers `main`)
- [ ] La CI est verte (compilation Windows Release + tests Linux ASan/UBSan)
- [ ] Aucune allocation, verrou ou journal ajouté dans le thread audio
- [ ] Un test couvre la logique ajoutée au moteur (si applicable)
- [ ] Aucun code propre à une marque d'interface hors de `Source/Devices/`
- [ ] J'accepte que ma contribution soit publiée sous licence AGPLv3
