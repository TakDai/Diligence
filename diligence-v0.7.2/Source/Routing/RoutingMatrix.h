#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <atomic>

namespace diligence
{

/**
    Matrice de routage sources → destinations (comme VB-Audio Matrix).

    Chaque point de croisement porte un gain linéaire (0 = non connecté).
    Taille maximale fixe pour que le thread audio n'ait jamais à réallouer ;
    les dimensions actives sont fixées par le moteur au démarrage du périphérique.
*/
class RoutingMatrix
{
public:
    static constexpr int maxSources = 128;
    static constexpr int maxDestinations = 128;

    RoutingMatrix() { clear(); }

    void clear() noexcept
    {
        for (auto& g : gains)
            g.store (0.0f, std::memory_order_relaxed);
    }

    float getGain (int src, int dst) const noexcept
    {
        return isValid (src, dst) ? gains[(size_t) index (src, dst)].load (std::memory_order_relaxed) : 0.0f;
    }

    void setGain (int src, int dst, float g) noexcept
    {
        if (isValid (src, dst))
            gains[(size_t) index (src, dst)].store (juce::jmax (0.0f, g), std::memory_order_relaxed);
    }

    bool isConnected (int src, int dst) const noexcept { return getGain (src, dst) > 0.0f; }

    void toggle (int src, int dst) noexcept { setGain (src, dst, isConnected (src, dst) ? 0.0f : 1.0f); }

    /**
        Mixe `sources[0..numSources)` dans `dests[0..numDests)` (les destinations sont écrasées).
        Les pointeurs source peuvent être nuls (source silencieuse).
    */
    void process (const float* const* sources, int numSources, float* const* dests, int numDests, int numSamples) const noexcept
    {
        numSources = juce::jmin (numSources, maxSources);
        numDests = juce::jmin (numDests, maxDestinations);

        for (int d = 0; d < numDests; ++d)
        {
            float* out = dests[d];
            if (out == nullptr)
                continue;

            juce::FloatVectorOperations::clear (out, numSamples);

            for (int s = 0; s < numSources; ++s)
            {
                const float g = gains[(size_t) index (s, d)].load (std::memory_order_relaxed);
                if (g > 0.0f && sources[s] != nullptr)
                    juce::FloatVectorOperations::addWithMultiply (out, sources[s], g, numSamples);
            }
        }
    }

    juce::var toVar() const
    {
        juce::Array<juce::var> list;
        for (int s = 0; s < maxSources; ++s)
            for (int d = 0; d < maxDestinations; ++d)
                if (const float g = getGain (s, d); g > 0.0f)
                {
                    auto* o = new juce::DynamicObject();
                    o->setProperty ("src", s);
                    o->setProperty ("dst", d);
                    o->setProperty ("gain", g);
                    list.add (juce::var (o));
                }
        return list;
    }

    void fromVar (const juce::var& v)
    {
        if (! v.isArray())
            return;
        clear();
        for (auto& item : *v.getArray())
            setGain ((int) item["src"], (int) item["dst"], (float) item["gain"]);
    }

private:
    static bool isValid (int s, int d) noexcept { return s >= 0 && s < maxSources && d >= 0 && d < maxDestinations; }
    static int index (int s, int d) noexcept    { return s * maxDestinations + d; }

    std::array<std::atomic<float>, (size_t) (maxSources * maxDestinations)> gains;
};

} // namespace diligence
