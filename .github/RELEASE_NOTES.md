## Nouveautés de Diligence v0.20.3

- **Mise à jour automatique proposée à l'ouverture** :
  - À l'ouverture de Diligence, une vérification silencieuse en arrière-plan interroge GitHub Releases (sans jamais ralentir le démarrage ni l'audio).
  - Si une version plus récente est disponible, une boîte de dialogue propose directement : **Installer la mise à jour** (téléchargement avec barre de progression, lancement automatique de l'installateur et fermeture propre de Diligence), **Plus tard**, ou **Ignorer cette version**.
  - Option dédiée et bouton **Vérifier les mises à jour** ajoutés dans **Paramètres → Session**.
- **Démarrage nettement plus rapide** :
  - Suppression des ré-initialisations complètes redondantes du gestionnaire audio (WASAPI + tous les pilotes) lors de la détection ASIO au démarrage.
  - Bascule directe par type de pilote (`setCurrentAudioDeviceType(..., false)` + `setAudioDeviceSetup`) avec mesure du temps d'ouverture dans `diligence.log`.
- **Inclut tous les correctifs audio de la v0.20.2** (maintien en ligne des `VAIO` VB-Matrix, repli sur sortie audio physique, timer 1 ms pour `Diligence ASIO`).


