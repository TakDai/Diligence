## Nouveautés de Diligence v0.20.4

- **Correctif sorties ASIO (casque / sorties 3-8) & entrées** : au démarrage, Diligence active désormais explicitement **toutes** les entrées et sorties disponibles de l'interface ASIO (au lieu des valeurs par défaut JUCE limitées à 0 entrée / 2 sorties qui pouvaient laisser le casque ou les sorties `Out 3-8` muettes).
- **Contrôle complet de VB-Matrix par Diligence** : Diligence impose désormais sa configuration complète (`VBANCommandIn` port `6980` / flux `Command1`, VBAN global actif, slots `VAIO` / `VASIO` en ligne ou hors ligne et grille de routage) dans `VBAudioMatrixCoconut_Default.xml` même si VB-Matrix tournait déjà, et réapplique automatiquement les changements faits dans **Paramètres → VB-Matrix / VASIO**.
- **Bouton « Bug » vers GitHub** : nouveau bouton **Bug** dans le coin supérieur droit pour signaler un problème directement sur GitHub Issues avec la version, la configuration audio et les dernières lignes de `diligence.log` pré-remplies.
- **Mise à jour automatique à l'ouverture & démarrage accéléré** (introduits en v0.20.3).




