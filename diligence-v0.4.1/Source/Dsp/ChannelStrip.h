#pragma once

#include "../Core/Parameter.h"
#include "Biquad.h"
#include "Compressor.h"

namespace diligence
{

/** Pointeurs vers les paramètres d'une tranche (enregistrés dans le ParameterStore). */
struct ChannelParams
{
    Parameter* trim = nullptr;      // gain numérique d'entrée (dB)
    Parameter* phase = nullptr;     // inversion de polarité
    Parameter* link = nullptr;      // link stéréo avec le canal suivant (canaux impairs)

    Parameter* eqOn = nullptr;
    Parameter* lowGain = nullptr;   Parameter* lowFreq = nullptr;
    Parameter* lmGain = nullptr;    Parameter* lmFreq = nullptr;    Parameter* lmQ = nullptr;
    Parameter* hmGain = nullptr;    Parameter* hmFreq = nullptr;    Parameter* hmQ = nullptr;
    Parameter* highGain = nullptr;  Parameter* highFreq = nullptr;

    Parameter* compOn = nullptr;
    Parameter* compThreshold = nullptr;
    Parameter* compRatio = nullptr;
    Parameter* compAttack = nullptr;
    Parameter* compRelease = nullptr;
    Parameter* compGain = nullptr;

    Parameter* pan = nullptr;       // -1 (G) .. +1 (D)
    Parameter* fader = nullptr;     // dB
    Parameter* mute = nullptr;
    Parameter* solo = nullptr;

    /** Préfixe d'identifiant : "ch01", "ch02"… */
    static juce::String prefixFor (int channelIndex) { return "ch" + juce::String (channelIndex + 1).paddedLeft ('0', 2); }

    /** Crée les paramètres du canal dans le store. Plages d'après le DSP Mixer TASCAM [HYPOTHÈSE sur les bornes exactes]. */
    static ChannelParams create (ParameterStore& store, int channelIndex, const juce::String& displayName);
};

/**
    Tranche de console mono : trim → phase → EQ 4 bandes → compresseur → mute → fader.
    Le pan est appliqué par le moteur lors de la sommation dans le bus Master.
*/
class ChannelStrip
{
public:
    void prepare (double sampleRate, int maxBlockSize);
    void reset();

    /**
        Traite numSamples échantillons de `input` vers `output` (peuvent être identiques).
        `p` : paramètres à utiliser (ceux du canal, ou ceux du canal maître en cas de link).
        `soloMuted` : vrai si un autre canal est en solo et pas celui-ci.
    */
    void process (const float* input, float* output, int numSamples, const ChannelParams& p, bool soloMuted) noexcept;

    /** Crête depuis la dernière lecture (remise à zéro) — appelé par l'UI. */
    float takeInputPeak() noexcept            { return inputPeak.exchange (0.0f, std::memory_order_relaxed); }
    float takeOutputPeak() noexcept           { return outputPeak.exchange (0.0f, std::memory_order_relaxed); }
    float getGainReductionDb() const noexcept { return gainReduction.load (std::memory_order_relaxed); }

    /** Réponse de l'EQ (dB) à une fréquence — pour l'affichage de la courbe. Thread message uniquement. */
    static double eqResponseDb (const ChannelParams& p, double freq, double sampleRate);

private:
    struct EqCache
    {
        float lowG = -999, lowF = -999, lmG = -999, lmF = -999, lmQ = -999,
              hmG = -999, hmF = -999, hmQ = -999, highG = -999, highF = -999;
    };

    void updateEqIfNeeded (const ChannelParams& p) noexcept;
    void updateCompIfNeeded (const ChannelParams& p) noexcept;

    double sampleRate = 48000.0;
    Biquad low, lowMid, highMid, high;
    Compressor comp;
    EqCache eqCache;
    Compressor::Settings compCache;
    bool compCacheValid = false;

    float currentGain = 0.0f;   // gain linéaire lissé (fader * mute)

    std::atomic<float> inputPeak { 0.0f }, outputPeak { 0.0f }, gainReduction { 0.0f };
};

} // namespace diligence
