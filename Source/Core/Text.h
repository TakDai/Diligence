#pragma once

#include <juce_core/juce_core.h>

namespace diligence
{

/**
    Texte de l'interface, écrit en français (UTF-8) dans le code.
    - juce::String ("é") interprète l'octet comme ASCII (et déclenche une assertion en Debug),
      donc tous les littéraux accentués passent par fr(). Les sources sont en UTF-8 (/utf-8 sous MSVC).
    - Si une autre langue est active (Language::apply, au démarrage), le texte est traduit
      d'après Resources/lang/<langue>.txt ; un texte absent du fichier reste en français.
    - Les fichiers de traduction sont tenus à jour par tools/i18n/extract_strings.py.
*/
inline juce::String fr (const char* utf8)
{
    auto text = juce::String::fromUTF8 (utf8);
    if (auto* mappings = juce::LocalisedStrings::getCurrentMappings())   // posé une seule fois, avant l'interface
        return mappings->translate (text);
    return text;
}

/** Marque un texte à traduire qui sera passé plus tard à fr() (tableaux, structures). Ne fait rien. */
#define TRN(text) text

} // namespace diligence
