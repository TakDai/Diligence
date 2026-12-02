## Nouveautés de Diligence v0.20.5

- **Désactivation réelle des blocs VB-Matrix (`ASIO128`, `ASIO64A`, `VASIO*`, `VAIO*`…)** :
  - Correction du bug où décocher un slot dans **Paramètres → VB-Matrix / VASIO** le réactivait automatiquement s'il restait d'anciens points sur ce slot. Décocher un slot supprime désormais ses points et le laisse désactivé.
  - Nettoyage de la liste : les balises internes XML (`VBANStreamIn`, `VBANCommandIn`, `VBANDataIn`…) n'apparaissent plus comme de faux blocs.
- **Nouvel onglet « Journal (logs) » dans Paramètres** :
  - Affiche directement `diligence.log` (et le journal précédent) dans l'application, avec boutons **Actualiser**, **Copier le journal** et **Ouvrir le fichier**.
- **Inclut les améliorations v0.20.4** (activation complète des sorties ASIO, contrôle VB-Matrix par Diligence, bouton **Bug** vers GitHub, mise à jour automatique à l'ouverture).





