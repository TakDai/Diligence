#pragma once

#include "ChannelStrip.h"
#include <memory>
#include <vector>
#include <algorithm>

namespace diligence
{

/**
    Un effet de la chaîne FX d'une piste (voie ou groupe), comme le bouton FX de Reaper.

    Fil audio : process() seulement (aucune allocation, aucun verrou).
    Fil message : tout le reste. prepare() n'est appelé que lorsque l'effet n'est pas en train de
    jouer (avant sa publication dans le moteur, ou pendant un redémarrage de l'interface audio).

    Toujours préparé pour 2 canaux : une voie seule passe 1 canal, une paire liée ou un groupe en passe 2.
*/
class FxUnit
{
public:
    enum class Kind { Eq, Comp, Plugin, Missing };

    virtual ~FxUnit() = default;

    virtual Kind getKind() const noexcept = 0;
    virtual juce::String getName() const = 0;

    virtual void prepare (double sampleRate, int maxBlockSize) = 0;
    virtual void process (float* const* channels, int numChannels, int numSamples) noexcept = 0;

    /** Contourné (bypass) : le son passe sans traitement. */
    virtual bool isBypassed() const noexcept = 0;
    virtual void setBypassed (bool shouldBypass) = 0;

    /** Latence ajoutée (échantillons), pour information. */
    virtual int getLatencySamples() const noexcept { return 0; }
};

/** Certains plugins (réducteurs de bruit…) acceptent la stéréo mais ne traitent que la gauche : la droite ressort
    telle quelle, ou muette. Pour un son mono (entrées G et D identiques), on recopie alors la gauche traitée à droite.
    Renvoie true si la correction a été appliquée. Fil audio, sans allocation. */
inline bool fixIgnoredRight (const float* inL, const float* inR, float* outL, float* outR, int n) noexcept
{
    bool monoIn = true, leftTouched = false, rightRaw = true, rightSilent = true, inputSilent = true;
    for (int i = 0; i < n; ++i)
    {
        monoIn      = monoIn && inL[i] == inR[i];
        leftTouched = leftTouched || outL[i] != inL[i];
        rightRaw    = rightRaw && outR[i] == inR[i];
        rightSilent = rightSilent && outR[i] == 0.0f;
        inputSilent = inputSilent && inR[i] == 0.0f;
    }
    if (! monoIn || ! leftTouched || ! (rightRaw || (rightSilent && ! inputSilent)))
        return false;
    std::copy (outL, outL + n, outR);
    return true;
}

using FxList = std::vector<std::shared_ptr<FxUnit>>;

/** Instantané immuable d'une chaîne, publié dans le moteur (le fil audio ne touche pas aux compteurs des shared_ptr). */
struct FxRack
{
    FxList units;
    bool hasPlugin = false;   // un plugin peut rendre stéréo une voie mono (réverbe, élargisseur…)

    void process (float* const* channels, int numChannels, int numSamples) const noexcept
    {
        for (auto& u : units)
            if (! u->isBypassed())
                u->process (channels, numChannels, numSamples);
    }
};

//==============================================================================
/** Égaliseur 4 bandes intégré (celui de la console TASCAM). Bypass = paramètre « EQ On » de la piste. */
class EqUnit : public FxUnit
{
public:
    explicit EqUnit (const ChannelParams& p) : params (p) {}

    Kind getKind() const noexcept override         { return Kind::Eq; }
    juce::String getName() const override;
    void prepare (double sampleRate, int maxBlockSize) override;
    void process (float* const* channels, int numChannels, int numSamples) noexcept override;
    bool isBypassed() const noexcept override      { return ! params.eqOn->isOn(); }
    void setBypassed (bool b) override             { params.eqOn->set (b ? 0.0f : 1.0f); }

    const ChannelParams& getParams() const noexcept { return params; }

    /** Réponse (dB) à une fréquence, pour la courbe. Fil message. */
    static double responseDb (const ChannelParams& p, double freq, double sampleRate);

private:
    void updateIfNeeded() noexcept;

    const ChannelParams& params;
    double sampleRate = 48000.0;
    Biquad filters[2][4];
    float cache[10] {};
    bool cacheValid = false;
};

//==============================================================================
/** Compresseur intégré. En stéréo, détection liée (même réduction sur les deux canaux). Bypass = « Comp On ». */
class CompUnit : public FxUnit
{
public:
    explicit CompUnit (const ChannelParams& p) : params (p) {}

    Kind getKind() const noexcept override         { return Kind::Comp; }
    juce::String getName() const override;
    void prepare (double sampleRate, int maxBlockSize) override;
    void process (float* const* channels, int numChannels, int numSamples) noexcept override;
    bool isBypassed() const noexcept override      { return ! params.compOn->isOn(); }
    void setBypassed (bool b) override             { params.compOn->set (b ? 0.0f : 1.0f); }

    const ChannelParams& getParams() const noexcept { return params; }
    /** Réduction de gain courante (dB, <= 0), pour le vu-mètre. */
    float getReductionDb() const noexcept          { return isBypassed() ? 0.0f : reduction.load (std::memory_order_relaxed); }

private:
    const ChannelParams& params;
    Compressor comp;
    Compressor::Settings cache;
    bool cacheValid = false;
    std::atomic<float> reduction { 0.0f };
};

//==============================================================================
/** Plugin introuvable au chargement de la session : laisse passer le son et garde l'état pour plus tard. */
class MissingUnit : public FxUnit
{
public:
    MissingUnit (juce::String displayName, juce::var savedState) : name (std::move (displayName)), state (std::move (savedState)) {}

    Kind getKind() const noexcept override         { return Kind::Missing; }
    juce::String getName() const override          { return name; }
    void prepare (double, int) override            {}
    void process (float* const*, int, int) noexcept override {}
    bool isBypassed() const noexcept override      { return true; }
    void setBypassed (bool) override               {}

    const juce::var& getSavedState() const noexcept { return state; }

private:
    juce::String name;
    juce::var state;
};

} // namespace diligence
