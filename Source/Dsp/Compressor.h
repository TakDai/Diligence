#pragma once

#include <cmath>
#include <algorithm>

namespace diligence
{

/**
    Compresseur feed-forward mono, détection crête dans le domaine log, genou doux.
    Paramètres calqués sur le compresseur du DSP Mixer TASCAM US-16x08 :
    seuil, ratio, attaque, release, gain de sortie.
*/
class Compressor
{
public:
    struct Settings
    {
        float thresholdDb = 0.0f;
        float ratio       = 1.0f;   // 1 = pas de compression, >= 20 ≈ limiteur
        float attackMs    = 2.0f;
        float releaseMs   = 100.0f;
        float makeupDb    = 0.0f;
        float kneeDb      = 6.0f;
    };

    void prepare (double newSampleRate) noexcept
    {
        sampleRate = newSampleRate;
        reset();
        update (current);
    }

    void reset() noexcept { envelopeDb = 0.0f; lastReductionDb = 0.0f; }

    void update (const Settings& s) noexcept
    {
        current = s;
        attackCoeff  = timeToCoeff (s.attackMs);
        releaseCoeff = timeToCoeff (s.releaseMs);
        makeupGain   = std::pow (10.0f, s.makeupDb / 20.0f);
        slope        = 1.0f - 1.0f / std::max (1.0f, s.ratio);
    }

    /** Courbe statique : réduction de gain (dB, <= 0) pour un niveau d'entrée en dB. */
    float computeReductionDb (float inputDb) const noexcept
    {
        const float over = inputDb - current.thresholdDb;
        const float halfKnee = current.kneeDb * 0.5f;

        if (current.kneeDb > 0.0f && std::abs (over) <= halfKnee)
        {
            const float x = over + halfKnee;
            return -slope * x * x / (2.0f * std::max (current.kneeDb, 1.0e-6f));   // garde : pas de division par zéro
        }

        return over > 0.0f ? -slope * over : 0.0f;
    }

    /** Avance le détecteur avec le niveau crête `level` (linéaire) et renvoie le gain linéaire à appliquer
        (makeup compris). En stéréo lié : appeler une fois par échantillon avec max(|L|, |R|). */
    inline float processGain (float level) noexcept
    {
        const float inDb = level > 1.0e-6f ? 20.0f * std::log10 (level) : -120.0f;
        const float target = computeReductionDb (inDb);   // valeur négative

        // attaque quand la réduction augmente, release quand elle diminue
        const float coeff = target < envelopeDb ? attackCoeff : releaseCoeff;
        envelopeDb = target + coeff * (envelopeDb - target);

        lastReductionDb = envelopeDb;
        return std::pow (10.0f, envelopeDb / 20.0f) * makeupGain;
    }

    inline float process (float x) noexcept { return x * processGain (std::abs (x)); }

    /** Réduction de gain courante (dB, <= 0) pour le vu-mètre. */
    float getReductionDb() const noexcept { return lastReductionDb; }

private:
    float timeToCoeff (float ms) const noexcept
    {
        const double t = std::max (0.01, (double) ms) * 0.001;
        return (float) std::exp (-1.0 / (t * sampleRate));
    }

    double sampleRate = 48000.0;
    Settings current;
    float attackCoeff = 0.0f, releaseCoeff = 0.0f, makeupGain = 1.0f, slope = 0.0f;
    float envelopeDb = 0.0f, lastReductionDb = 0.0f;
};

} // namespace diligence
