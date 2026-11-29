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

    /** Fonctions importées par un exécutable ou une DLL, sous la forme « kernel32.dll!DeviceIoControl ».
        Sert à voir comment le Settings Panel parle au pilote (IOCTL, WinUSB, propriétés KS…). */
    static juce::StringArray readPeImports (const juce::File& file);

    /** Résumé lisible des moyens de communication avec le pilote trouvés dans une liste d'imports. */
    static juce::StringArray describeDriverChannels (const juce::StringArray& imports);

    /** Fichiers du pilote trouvés dans les dossiers habituels (Program Files, System32…). */
    static juce::Array<juce::File> findDriverFiles (const juce::StringArray& nameHints);

    /** Rapport complet : périphérique ASIO, tailles de buffer proposées, fichiers et exports. */
    static juce::String buildReport (juce::AudioIODevice* device, const juce::String& deviceType,
                                     const juce::StringArray& nameHints);

    /** Vrai si un nom d'export ressemble à une requête USB « vendor » (pilotage possible du DSP).
        Comparaison sensible à la casse et sur des mots entiers : « addSpacing » ne doit pas passer pour « DSP ».
        Les noms C++ décorés (?xxx@@, _Zxxx) sont ignorés : ce sont des classes de bibliothèques, pas une API pilote. */
    static bool looksLikeVendorRequest (const juce::String& exportName);

    /** Vrai pour les DLL de bibliothèques tierces livrées avec le Settings Panel (Qt, OpenSSL, runtime gcc / MSVC…) :
        leurs exports ne disent rien du pilote, on ne les analyse pas. */
    static bool isThirdPartyLibrary (const juce::File& file);

    /** Vrai si la DLL n'exporte que les points d'entrée COM standard (cas d'un pilote ASIO pur). */
    static bool exportsOnlyCom (const juce::StringArray& exports);
};

} // namespace diligence
