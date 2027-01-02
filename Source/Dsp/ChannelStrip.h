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

    Parameter* fxMono = nullptr;    // sortie des effets en mono ((G+D)/2) au lieu de stéréo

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
    Parameter* monitor = nullptr;       // retour casque très basse latence (Direct Monitor)
    Parameter* monitorLevel = nullptr;  // volume individuel de la voie dans le retour casque (dB)

    /** Préfixe d'identifiant : "ch01", "ch02"… */
    static juce::String prefixFor (int channelIndex) { return "ch" + juce::String (channelIndex + 1).paddedLeft ('0', 2); }

    /** Crée les paramètres du canal dans le store. Plages d'après le DSP Mixer TASCAM [HYPOTHÈSE sur les bornes exactes]. */
    static ChannelParams create (ParameterStore& store, int channelIndex, const juce::String& displayName);

    /** Seulement l'EQ et le compresseur (utilisé pour les bus) : identifiants « <prefix>.eq.* » et « <prefix>.comp.* ». */
    static void createEqComp (ParameterStore& store, const juce::String& prefix, const juce::String& displayName, ChannelParams& p);
};

/**
    Tranche de console mono, en deux temps autour de la chaîne d'effets (FX) :
        processPre  : entrée → trim → phase
        (chaîne d'effets de la voie : EQ, compresseur, VST3… voir FxUnit.h)
        processPost : mute → fader
    Le pan est appliqué par le moteur lors de la sommation dans le bus Master.
*/
class ChannelStrip
{
public:
    void prepare (double sampleRate, int maxBlockSize);
    void reset();

    /** Entrée → trim / phase vers `output`. `p` : paramètres de la voie (ou de la voie maître en cas de link). */
    void processPre (const float* input, float* output, int numSamples, const ChannelParams& p) noexcept;

    /** Mute / fader en place. `soloMuted` : vrai si un autre canal est en solo et pas celui-ci. */
    void processPost (float* buffer, int numSamples, const ChannelParams& p, bool soloMuted) noexcept
    {
        float* bufs[1] = { buffer };
        processPost (bufs, 1, numSamples, p, soloMuted);
    }
    /** Même mute / fader (même rampe) sur plusieurs tampons : la voie (bufs[0]), son côté droit si ses effets
        la rendent stéréo, sa copie « sans effets ». Le vu-mètre suit bufs[0]. Les tampons nuls sont ignorés. */
    void processPost (float* const* bufs, int numBufs, int numSamples, const ChannelParams& p, bool soloMuted) noexcept;

    /** Crête depuis la dernière lecture (remise à zéro) — appelé par l'UI. */
    float takeInputPeak() noexcept            { return inputPeak.exchange (0.0f, std::memory_order_relaxed); }
    float takeOutputPeak() noexcept           { return outputPeak.exchange (0.0f, std::memory_order_relaxed); }

private:
    float currentGain = 0.0f;   // gain linéaire lissé (fader * mute)
    std::atomic<float> inputPeak { 0.0f }, outputPeak { 0.0f };
};

} // namespace diligence
