## Nouveautés de Diligence v1.1.0-beta.2

### Routage sélectif vers OBS Studio (fin de l'attribution automatique)
- **Choix explicite des pistes envoyées à OBS** : plus aucun groupe n'est attribué automatiquement à OBS. Vous décidez exactement quels groupes (Micro, Jeu, Discord, Musique…) partent vers OBS Studio.
- **Dans *Matrice → Groupes*** : le bouton **`+ Envoyer vers…`** propose désormais une section **OBS STUDIO (plugin Diligence)** cliquable ; une ligne **`OBS Studio`** (avec son numéro de piste et un bouton **`×`** pour la retirer) n'apparaît dans la carte et dans le **Schéma de câblage** que pour les groupes activés.
- **Dans *Console*** : le bouton **`ENVOI ▾`** de chaque groupe permet d'activer ou couper l'envoi vers OBS Studio en un clic.
- **Plugin OBS (`diligence-obs.dll`) & MegaDock OBS** : les groupes non envoyés vers OBS restent muets côté OBS, les pistes actives vers OBS apparaissent en tête de liste (`[actif OBS]`), le MegaDock affiche par défaut uniquement le Master et les groupes envoyés vers OBS, et la sélection est sauvegardée dans la session.

### Inclut toutes les nouveautés de `v1.1.0-beta.1`
- Monitoring très basse latence (`MON` par voie + panneau **`RETOUR`** avec `PRÉ-FX` / `POST-FX`, `DIM`, `MUTE`, volume dédié et latence temps réel).
- Refonte complète **Seeworld & `diligence.seeworld.fr`** (police **Glacial Indifference**, thème **Nuit / Jour** en direct, logo géométrique officiel, MegaDock OBS).
- Organisation communautaire GitHub & Forge auto-hébergée par branches (`develop`, `feat/*`).
