#pragma once

#include <juce_audio_devices/juce_audio_devices.h>

namespace diligence
{

/**
    Diagnostic du pilote de l'interface (un clic dans « Interface & MIDI »).

    Sert à savoir, sans outil externe, si le pilote TASCAM offre un moyen d'envoyer
    des commandes au DSP interne depuis une autre application que le Settings Panel :
    on liste les fichiers du pilote et les fonctions exportées par ses DLL
    (une fonction du genre « VendorRequest » ouvrirait la porte au pilotage du DSP).
*/
struct DriverProbe
{
    /** Fonctions exportées par une DLL Windows (lecture directe du format PE, sans la charger). */
    static juce::StringArray readPeExports (const juce::File& dll);

    /** Fichiers du pilote trouvés dans les dossiers habituels (Program Files, System32…). */
    static juce::Array<juce::File> findDriverFiles (const juce::StringArray& nameHints);

    /** Rapport complet : périphérique ASIO, tailles de buffer proposées, fichiers et exports. */
    static juce::String buildReport (juce::AudioIODevice* device, const juce::String& deviceType,
                                     const juce::StringArray& nameHints);

    /** Vrai si un nom d'export ressemble à une requête USB « vendor » (pilotage possible du DSP). */
    static bool looksLikeVendorRequest (const juce::String& exportName);
};

} // namespace diligence
