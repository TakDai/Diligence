# Diligence — Notes projet

## But
Console de mixage ASIO, matrice de routage et hôte VST3 pour Windows. Plugin VST3 + plug-in OBS + pilote ASIO virtuel.

## État (27/12/2026)
- **v1.0.1-beta.8 publiée** (prerelease GitHub) : installable + archive portable, CI Windows verte.
- Correctifs inclus depuis beta.6 :
  - JUCE 8.0.4 → 8.0.15 ; ASIO via les en-têtes embarqués JUCE (le SDK Steinberg 2.3.5, qui redefine ASIOInt32 en int32_t, casse JUCE < 8.0.11).
  - JUCE 8 a supprimé `Font::getStringWidthFloat`/`getStringWidth` → remplacés par `GlyphArrangement::getStringWidth` (Controls.cpp, RoutingView.cpp).
  - `createEditor()` → `createEditorIfNeeded()` dans les tests (JUCE ≥ 8.0.13).
  - CI : plus de téléchargement du SDK ASIO externe.
- Icône de l'application incluse (depuis 23e2b10).

## Décisions
- Ne jamais injecter le SDK ASIO externe dans la CI : JUCE ≥ 8.0.11 embarque ses propres en-têtes ASIO cohérents.
- Pour mesurer du texte : `juce::GlyphArrangement::getStringWidth(font, text)` (plus de membres Font::getStringWidth*).
- Vérifier la compilation contre les en-têtes JUCE avant de pousser (build local `-fsyntax-only`), chaque aller-retour CI coûtant ~4 min.

## Prochaine étape
- **Pousser main vers GitHub** : bloqué par la policy de session non supervisée (push branche par défaut). Local main = `4f3ecb6` (+ commit NOTES.md), distant = `23e2b10`. À faire dès accord : `git push origin main`.