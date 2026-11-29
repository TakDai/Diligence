#pragma once

#include <cmath>

namespace diligence
{

/**
    Filtre biquad (formules RBJ "Audio EQ Cookbook"), Direct Form I transposée.
    Aucune allocation : utilisable sur le thread audio.
*/
class Biquad
{
public:
    enum class Type { Peak, LowShelf, HighShelf, HighPass, LowPass };

    void reset() noexcept { z1 = z2 = 0.0; }

    void setBypass() noexcept
    {
        b0 = 1.0; b1 = b2 = a1 = a2 = 0.0;
    }

    void design (Type type, double sampleRate, double freq, double q, double gainDb) noexcept
    {
        constexpr double pi = 3.14159265358979323846;
        freq = std::fmin (std::fmax (freq, 10.0), sampleRate * 0.49);
        q = std::fmax (q, 0.05);

        const double A     = std::pow (10.0, gainDb / 40.0);
        const double w0    = 2.0 * pi * freq / sampleRate;
        const double cosw  = std::cos (w0);
        const double sinw  = std::sin (w0);
        const double alpha = sinw / (2.0 * q);

        double nb0 = 1, nb1 = 0, nb2 = 0, na0 = 1, na1 = 0, na2 = 0;

        switch (type)
        {
            case Type::Peak:
                nb0 = 1 + alpha * A;  nb1 = -2 * cosw;  nb2 = 1 - alpha * A;
                na0 = 1 + alpha / A;  na1 = -2 * cosw;  na2 = 1 - alpha / A;
                break;

            case Type::LowShelf:
            {
                const double s = 2 * std::sqrt (A) * alpha;
                nb0 =      A * ((A + 1) - (A - 1) * cosw + s);
                nb1=  2 * A * ((A - 1) - (A + 1) * cosw);
                nb2 =      A * ((A + 1) - (A - 1) * cosw - s);
                na0 =           (A + 1) + (A - 1) * cosw + s;
                na1 =     -2 * ((A - 1) + (A + 1) * cosw);
                na2 =           (A + 1) + (A - 1) * cosw - s;
                break;
            }

            case Type::HighShelf:
            {
                const double s = 2 * std::sqrt (A) * alpha;
                nb0 =      A * ((A + 1) + (A - 1) * cosw + s);
                nb1 = -2 * A * ((A - 1) + (A + 1) * cosw);
                nb2 =      A * ((A + 1) + (A - 1) * cosw - s);
                na0 =           (A + 1) - (A - 1) * cosw + s;
                na1 =      2 * ((A - 1) - (A + 1) * cosw);
                na2 =           (A + 1) - (A - 1) * cosw - s;
                break;
            }

            case Type::HighPass:
                nb0 = (1 + cosw) / 2; nb1 = -(1 + cosw); nb2 = (1 + cosw) / 2;
                na0 = 1 + alpha;      na1 = -2 * cosw;   na2 = 1 - alpha;
                break;

            case Type::LowPass:
                nb0 = (1 - cosw) / 2; nb1 = 1 - cosw;    nb2 = (1 - cosw) / 2;
                na0 = 1 + alpha;      na1 = -2 * cosw;   na2 = 1 - alpha;
                break;
        }

        b0 = nb0 / na0; b1 = nb1 / na0; b2 = nb2 / na0;
        a1 = na1 / na0; a2 = na2 / na0;
    }

    inline float process (float x) noexcept
    {
        const double in = x;
        const double y = b0 * in + z1;
        z1 = b1 * in - a1 * y + z2;
        z2 = b2 * in - a2 * y;
        return (float) y;
    }

    /** Gain (linéaire) du filtre à une fréquence donnée — utilisé pour la courbe d'EQ et les tests. */
    double magnitudeAt (double freq, double sampleRate) const noexcept
    {
        constexpr double pi = 3.14159265358979323846;
        const double w = 2.0 * pi * freq / sampleRate;
        const double c1 = std::cos (w), s1 = std::sin (w);
        const double c2 = std::cos (2 * w), s2 = std::sin (2 * w);

        const double nr = b0 + b1 * c1 + b2 * c2, ni = -(b1 * s1 + b2 * s2);
        const double dr = 1 + a1 * c1 + a2 * c2,  di = -(a1 * s1 + a2 * s2);
        return std::sqrt ((nr * nr + ni * ni) / (dr * dr + di * di));
    }

private:
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    double z1 = 0, z2 = 0;
};

} // namespace diligence
