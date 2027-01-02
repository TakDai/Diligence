#pragma once

#include <juce_core/juce_core.h>

namespace diligence::AppInfo
{

/** Adresses publiques du projet (un seul endroit à modifier). */
inline constexpr const char* websiteUrl  = "https://diligence.seeworld.fr/";
inline constexpr const char* repoUrl     = "https://github.com/TakDai/Diligence";
inline constexpr const char* forgeUrl    = "";   // miroir auto-hébergé (Forgejo / Gitea), ex. "https://git.seeworld.fr/seeworld/Diligence"
inline constexpr const char* guideUrl    = "https://github.com/TakDai/Diligence/blob/main/docs/GUIDE.md";
inline constexpr const char* releasesUrl = "https://github.com/TakDai/Diligence/releases";
inline constexpr const char* licenseUrl  = "https://github.com/TakDai/Diligence/blob/main/LICENSE";

/**
    Page Patreon du projet, ex. "https://www.patreon.com/NomDeLaPage".
    Vide tant que la page n'existe pas : le bouton « Soutenir » est alors masqué.
    À garder identique à .github/FUNDING.yml.
*/
inline constexpr const char* patreonUrl  = "";

inline bool hasPatreon() { return juce::String (patreonUrl).startsWith ("https://"); }

/**
    Version affichée et comparée par la mise à jour, avec son suffixe éventuel (« 1.0.0-beta.2 »).
    DILIGENCE_VERSION vient de CMake (-DDILIGENCE_VERSION_LABEL=…, rempli par la CI depuis le tag).
*/
inline juce::String version()
{
   #if defined (DILIGENCE_VERSION)
    return DILIGENCE_VERSION;
   #elif defined (JUCE_APPLICATION_VERSION_STRING)
    return JUCE_APPLICATION_VERSION_STRING;
   #else
    return "0.0.0";
   #endif
}

/** Pré-version (tag avec un tiret) : la mise à jour propose alors aussi les autres pré-versions. */
inline bool isPrerelease() { return version().containsChar ('-'); }

/**
    Mode portable : un fichier « Diligence.portable » à côté de l'exécutable.
    Tout ce que Diligence écrit (session, configurations, journal, profils perso…) va alors dans le dossier
    « data » à côté de l'exe, rien dans %APPDATA% ni dans le registre.
*/
inline juce::File executableFolder()
{
    return juce::File::getSpecialLocation (juce::File::currentExecutableFile).getParentDirectory();
}

inline bool isPortable()
{
    static const bool portable = executableFolder().getChildFile ("Diligence.portable").existsAsFile();
    return portable;
}

/** Dossier des données de l'utilisateur : %APPDATA%\Diligence, ou <exe>\data en mode portable. */
inline juce::File dataFolder()
{
    if (isPortable())
        return executableFolder().getChildFile ("data");
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("Diligence");
}

} // namespace diligence::AppInfo
