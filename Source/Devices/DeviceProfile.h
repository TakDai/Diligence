#pragma once

#include "../Core/Text.h"

namespace diligence
{

/** Description d'une entrée physique de l'interface. */
struct InputInfo
{
    juce::String name;        // nom affiché par défaut ("Mic 1", "Line 9"…)
    juce::String connector;   // "XLR", "TRS", "XLR/TRS combo", "Hi-Z"…
    bool hasPhantom = false;  // alimentation fantôme (réglée sur l'appareil)
};

/** Description d'une sortie physique. */
struct OutputInfo
{
    juce::String name;
    juce::String connector;
};

/**
    Profil d'interface audio.

    Le reste de l'application ne dépend que de ce profil : pour ajouter une autre
    interface, il suffit d'écrire un nouveau profil (voir TascamUS16x08.cpp).
*/
struct DeviceProfile
{
    juce::String id;
    juce::String displayName;
    juce::StringArray asioNameHints;     // fragments recherchés dans le nom du pilote ASIO

    juce::Array<InputInfo>  inputs;
    juce::Array<OutputInfo> outputs;

    juce::Array<double> supportedSampleRates;
    juce::Array<int>    suggestedBufferSizes;

    bool hasMidiPorts = false;
    juce::String midiPortNameHint;       // nom du port MIDI DIN de l'interface

    /** Couples de sorties (index de la sortie gauche) proposés par défaut pour le bus Master. */
    int defaultMasterOutputLeft = 0;

    /** Notes / hypothèses affichées dans l'onglet "Interface". */
    juce::StringArray notes;

    /** "verified" (testé par un mainteneur), "community" (testé par un utilisateur) ou "generic" (détection automatique). */
    juce::String status { "verified" };

    int numInputs() const noexcept  { return inputs.size(); }
    int numOutputs() const noexcept { return outputs.size(); }

    /** Vrai si le nom du périphérique ASIO correspond à ce profil. */
    bool matchesDeviceName (const juce::String& deviceName) const
    {
        for (auto& hint : asioNameHints)
            if (deviceName.containsIgnoreCase (hint))
                return true;
        return false;
    }
};

/** Profil TASCAM US-16x08. */
const DeviceProfile& getTascamUS16x08Profile();

/** Profil générique utilisé quand l'interface détectée est inconnue. */
DeviceProfile makeGenericProfile (int numIns, int numOuts);

} // namespace diligence
