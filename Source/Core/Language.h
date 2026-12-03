#pragma once

#include <juce_core/juce_core.h>

namespace diligence::Language
{

/** Choix enregistré dans les préférences de l'interface : "auto", "fr" ou "en". */
juce::StringArray availableCodes();

/** Langue réellement utilisée pour un choix : "auto" suit la langue de Windows (français, sinon anglais). */
juce::String resolve (const juce::String& choice);

/**
    Active la langue (à appeler une seule fois, au démarrage, avant de créer l'interface).
    Le français est la langue du code : aucune table de traduction n'est alors chargée.
*/
void apply (const juce::String& choice);

} // namespace diligence::Language
