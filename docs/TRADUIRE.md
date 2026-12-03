# Traduire Diligence

Diligence est écrit en français, et l'anglais est fourni. Toute autre langue est la bienvenue.

## Comment ça marche

- Dans le code, chaque texte affiché passe par `fr ("…")` (`Source/Core/Text.h`).
- Les traductions sont dans `Resources/lang/<langue>.txt`, une ligne par texte :
  ```
  "Ajouter un effet" = "Add an effect"
  ```
- La langue se choisit dans **Paramètres → Affichage → Langue** (Automatique suit la langue de Windows) et s'applique au prochain démarrage.
- Un texte sans traduction reste en français : une traduction incomplète ne casse rien.

## Ajouter une langue

1. Copier `Resources/lang/en.txt` en `Resources/lang/<code>.txt` (`de.txt`, `es.txt`…), changer les lignes `language:` et `countries:`.
2. Remplacer chaque traduction anglaise par la vôtre.
3. Ajouter le code de langue dans `Language::availableCodes()` (`Source/Core/Language.cpp`) et son nom dans la liste de **Paramètres → Affichage**.
4. Ouvrir une pull request.

## Règles

- Gardez les espaces de début et de fin, les `\n` (retours à la ligne) et les `\"` : beaucoup de textes sont assemblés par morceaux. Les tests le vérifient.
- Les espaces de la typographie française (avant `:` et dans `« »`) n'ont pas à être gardées.
- Après avoir ajouté ou modifié des textes dans le code, lancez `python3 tools/i18n/extract_strings.py` : le fichier est mis à jour (nouveaux textes ajoutés vides, textes disparus retirés).
- `python3 tools/i18n/extract_strings.py --check` liste ce qui reste à traduire.
- Le journal (`diligence.log`) reste en français : il sert au support.
