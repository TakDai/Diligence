#pragma once

#include "Controls.h"

namespace diligence
{

/**
    Modules de l'interface : chaque setup n'affiche que ce dont il a besoin.
    Un module masqué ne coupe rien dans le moteur audio : il retire seulement ses pages et ses boutons
    (Paramètres, bandeau APPLIS WINDOWS, pastille MIDI). Réglage propre à ce PC (interface.settings).
    Par défaut tout est affiché, comme avant ; l'assistant du premier lancement propose un choix par usage.
*/
namespace Modules
{
    enum Id { vbMatrix = 0, vban, windowsApps, obs, daw, midi, hardwareDiag, numModules };

    inline const char* key (Id m)
    {
        static const char* const keys[] = { "vbmatrix", "vban", "applis", "obs", "daw", "midi", "diagnostic" };
        return keys[m];
    }

    inline juce::String name (Id m)
    {
        switch (m)
        {
            case vbMatrix:     return fr ("VB-Matrix (VAIO, VASIO)");
            case vban:         return fr ("VBAN réseau");
            case windowsApps:  return fr ("Applis Windows (sortie de chaque appli)");
            case obs:          return fr ("OBS Studio (bus audio + MegaDock)");
            case daw:          return fr ("Ableton / DAW (Diligence ASIO, VASIO)");
            case midi:         return fr ("Contrôleurs MIDI");
            case hardwareDiag: return fr ("Diagnostic matériel");
            case numModules:
            default:           return {};
        }
    }

    inline juce::String description (Id m)
    {
        switch (m)
        {
            case vbMatrix:     return fr ("Haut-parleurs et micros virtuels de VB-Audio Matrix, lancés et patchés par Diligence.");
            case vban:         return fr ("Recevoir et envoyer de l'audio sur le réseau local (autre PC, téléphone, Voicemeeter).");
            case windowsApps:  return fr ("Choisir sur quelle sortie joue chaque appli, comme le mélangeur de volume de Windows.");
            case obs:          return fr ("Envoi direct des groupes vers OBS Studio et panneau de contrôle OBS MegaDock.");
            case daw:          return fr ("Entrées / sorties vers Ableton Live, Reaper, FL Studio via Diligence ASIO ou VASIO.");
            case midi:         return fr ("Piloter Diligence avec un clavier ou un contrôleur MIDI (MIDI Learn).");
            case hardwareDiag: return fr ("Profil de l'interface, export du profil et diagnostic du pilote ASIO.");
            case numModules:
            default:           return {};
        }
    }

    inline std::atomic<int>& cache()
    {
        static std::atomic<int> mask { -1 };
        return mask;
    }

    inline int mask()
    {
        auto& c = cache();
        if (c.load() < 0)
        {
            int m = 0;
            const auto stored = juce::StringArray::fromTokens (UiPrefs::props().getValue ("modules", "*"), ",", "");
            for (int i = 0; i < numModules; ++i)
                if (stored.contains ("*") || stored.contains (key ((Id) i)))
                    m |= 1 << i;
            c.store (m);
        }
        return c.load();
    }

    inline bool isEnabled (Id m) { return (mask() & (1 << m)) != 0; }

    inline void setMask (int m)
    {
        juce::StringArray keys;
        for (int i = 0; i < numModules; ++i)
            if (m & (1 << i))
                keys.add (key ((Id) i));
        UiPrefs::props().setValue ("modules", keys.joinIntoString (","));
        UiPrefs::props().saveIfNeeded();
        cache().store (m);
        UiPrefs::changes().sendChangeMessage();
    }

    inline void setEnabled (Id m, bool on) { setMask (on ? (mask() | (1 << m)) : (mask() & ~(1 << m))); }

    /** Usages proposés par l'assistant : nom, description et modules affichés. */
    struct Preset { const char* name; const char* description; int mask; };

    inline const std::array<Preset, 4>& presets()
    {
        static const std::array<Preset, 4> p {{
            { TRN ("Streaming et jeu"),
              TRN ("Discord, OBS, son du jeu et des applis séparés. Applis Windows, OBS, VB-Matrix et MIDI affichés."),
              (1 << windowsApps) | (1 << vbMatrix) | (1 << obs) | (1 << midi) },
            { TRN ("Home studio"),
              TRN ("Micros et instruments, effets VST3, Ableton ou autre DAW. DAW, MIDI et diagnostic de l'interface affichés."),
              (1 << daw) | (1 << midi) | (1 << hardwareDiag) },
            { TRN ("Console simple"),
              TRN ("Juste la console, les effets et les groupes. Tout le reste est masqué (réactivable à tout moment)."),
              0 },
            { TRN ("Tout afficher"),
              TRN ("Toutes les fonctions de Diligence, pour les setups complets."),
              (1 << numModules) - 1 },
        }};
        return p;
    }

    /** Marque d'un premier lancement déjà fait (assistant affiché ou utilisateur existant). */
    inline bool welcomeDone()           { return UiPrefs::props().getBoolValue ("assistantFait", false); }
    inline void setWelcomeDone (bool d) { UiPrefs::props().setValue ("assistantFait", d); UiPrefs::props().saveIfNeeded(); }
}

} // namespace diligence
