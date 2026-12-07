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
    static constexpr int maxSources = 256;
    static constexpr int maxDestinations = 256;

    RoutingMatrix() { clear(); }

    void clear() noexcept
    {
        for (auto& g : gains)
            g.store (0.0f, std::memory_order_relaxed);
        for (auto& d : dryFlags)
            d.store (false, std::memory_order_relaxed);
        for (auto& m : monoFlags)
            m.store (false, std::memory_order_relaxed);
        for (auto& f : fxFlags)
            f.store (false, std::memory_order_relaxed);
    }

    /** Entrée brute « avec les effets de sa voie » : le point prend le son de la voie après ses effets, avant son fader
        (on applique l'effet directement dans le patch, ex. IN 1 → Out 1). */
    bool isFx (int src, int dst) const noexcept
    {
        return isValid (src, dst) && fxFlags[(size_t) index (src, dst)].load (std::memory_order_relaxed);
    }

    void setFx (int src, int dst, bool fx) noexcept
    {
        if (isValid (src, dst))
            fxFlags[(size_t) index (src, dst)].store (fx, std::memory_order_relaxed);
    }

    /** Envoi en mono : la gauche et la droite de la source sont mélangées ((G+D)/2) avant de partir. */
    bool isMono (int src, int dst) const noexcept
    {
        return isValid (src, dst) && monoFlags[(size_t) index (src, dst)].load (std::memory_order_relaxed);
    }

    void setMono (int src, int dst, bool mono) noexcept
    {
        if (isValid (src, dst))
            monoFlags[(size_t) index (src, dst)].store (mono, std::memory_order_relaxed);
    }

    /** Envoi « sans effets » : le point prend le son de la source avant sa chaîne d'effets (après trim et fader). */
    bool isDry (int src, int dst) const noexcept
    {
        return isValid (src, dst) && dryFlags[(size_t) index (src, dst)].load (std::memory_order_relaxed);
    }

    void setDry (int src, int dst, bool dry) noexcept
    {
        if (isValid (src, dst))
            dryFlags[(size_t) index (src, dst)].store (dry, std::memory_order_relaxed);
    }

    /** Variantes d'une source pour process() : `dry` = avant effets, `wetR` / `dryR` = côté droit d'une voie mono
        rendue stéréo par ses effets (utilisé pour les destinations de droite : indices impairs). Pointeurs nuls = la
        variante n'existe pas, on prend la source normale. */
    struct Variants
    {
        const float* const* dry = nullptr;
        const float* const* wetR = nullptr;
        const float* const* dryR = nullptr;
        const float* const* monoWet = nullptr;   // (G+D)/2 de la source, pour les points en mono
        const float* const* monoDry = nullptr;   // idem, sans effets
        const float* const* fx = nullptr;        // entrée brute : le son de sa voie après effets (avant fader)
        const float* const* fxR = nullptr;       // … côté droit si les effets l'ont rendue stéréo
        const float* const* monoFx = nullptr;    // … (G+D)/2
    };

    float getGain (int src, int dst) const noexcept
    {
        return isValid (src, dst) ? gains[(size_t) index (src, dst)].load (std::memory_order_relaxed) : 0.0f;
    }

    void setGain (int src, int dst, float g) noexcept
    {
        if (isValid (src, dst))
            gains[(size_t) index (src, dst)].store (juce::jmax (0.0f, g), std::memory_order_relaxed);
        if (isValid (src, dst) && g <= 0.0f)
        {
            dryFlags[(size_t) index (src, dst)].store (false, std::memory_order_relaxed);   // point retiré : il redevient « avec effets »
            monoFlags[(size_t) index (src, dst)].store (false, std::memory_order_relaxed);  // … et stéréo
            fxFlags[(size_t) index (src, dst)].store (false, std::memory_order_relaxed);    // … et brut
        }
    }

    bool isConnected (int src, int dst) const noexcept { return getGain (src, dst) > 0.0f; }

    void toggle (int src, int dst) noexcept { setGain (src, dst, isConnected (src, dst) ? 0.0f : 1.0f); }

    /**
        Mixe `sources[0..numSources)` dans `dests[0..numDests)` (les destinations sont écrasées).
        Les pointeurs source peuvent être nuls (source silencieuse).
    */
    void process (const float* const* sources, int numSources, float* const* dests, int numDests, int numSamples) const noexcept
    {
        process (sources, numSources, dests, numDests, numSamples, Variants());
    }

    void process (const float* const* sources, int numSources, float* const* dests, int numDests, int numSamples,
                  const Variants& variants) const noexcept
    {
        numSources = juce::jmin (numSources, maxSources);
        numDests = juce::jmin (numDests, maxDestinations);

        for (int d = 0; d < numDests; ++d)
        {
            float* out = dests[d];
            if (out == nullptr)
                continue;

            juce::FloatVectorOperations::clear (out, numSamples);

            const bool right = (d & 1) != 0;   // destinations par paires : L = pair, R = impair
            for (int s = 0; s < numSources; ++s)
            {
                const float g = gains[(size_t) index (s, d)].load (std::memory_order_relaxed);
                if (g <= 0.0f)
                    continue;
                const float* src = sources[s];
                const auto pt = (size_t) index (s, d);
                const bool dry = dryFlags[pt].load (std::memory_order_relaxed) && variants.dry != nullptr && variants.dry[s] != nullptr;
                const bool mono = monoFlags[pt].load (std::memory_order_relaxed);
                const bool fx = fxFlags[pt].load (std::memory_order_relaxed) && variants.fx != nullptr && variants.fx[s] != nullptr;
                if (fx)
                {
                    src = variants.fx[s];
                    if (mono && variants.monoFx != nullptr && variants.monoFx[s] != nullptr)
                        src = variants.monoFx[s];
                    else if (! mono && right && variants.fxR != nullptr && variants.fxR[s] != nullptr)
                        src = variants.fxR[s];
                }
                else if (dry)
                {
                    src = variants.dry[s];
                    if (mono && variants.monoDry != nullptr && variants.monoDry[s] != nullptr)
                        src = variants.monoDry[s];
                    else if (! mono && right && variants.dryR != nullptr && variants.dryR[s] != nullptr)
                        src = variants.dryR[s];
                }
                else if (mono && variants.monoWet != nullptr && variants.monoWet[s] != nullptr)
                    src = variants.monoWet[s];
                else if (! mono && right && variants.wetR != nullptr && variants.wetR[s] != nullptr)
                    src = variants.wetR[s];
                if (src != nullptr)
                    juce::FloatVectorOperations::addWithMultiply (out, src, g, numSamples);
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
                    if (isDry (s, d))
                        o->setProperty ("dry", true);   // envoi sans effets
                    if (isMono (s, d))
                        o->setProperty ("mono", true);  // envoi en mono
                    if (isFx (s, d))
                        o->setProperty ("fx", true);    // entrée brute avec les effets de sa voie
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
        {
            setGain ((int) item["src"], (int) item["dst"], (float) item["gain"]);
            setDry ((int) item["src"], (int) item["dst"], (bool) item.getProperty ("dry", false));
            setMono ((int) item["src"], (int) item["dst"], (bool) item.getProperty ("mono", false));
            setFx ((int) item["src"], (int) item["dst"], (bool) item.getProperty ("fx", false));
        }
    }

private:
    static bool isValid (int s, int d) noexcept { return s >= 0 && s < maxSources && d >= 0 && d < maxDestinations; }
    static int index (int s, int d) noexcept    { return s * maxDestinations + d; }

    std::array<std::atomic<float>, (size_t) (maxSources * maxDestinations)> gains;
    std::array<std::atomic<bool>, (size_t) (maxSources * maxDestinations)> dryFlags, monoFlags, fxFlags;
};

} // namespace diligence
