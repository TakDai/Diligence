#include "FxUnit.h"
#include "../Core/Text.h"

namespace diligence
{

//==============================================================================
juce::String EqUnit::getName() const { return fr ("Égaliseur 4 bandes"); }

void EqUnit::prepare (double sr, int)
{
    sampleRate = sr;
    cacheValid = false;
    for (auto& ch : filters)
        for (auto& f : ch)
            f.reset();
}

void EqUnit::updateIfNeeded() noexcept
{
    const auto& p = params;
    const float v[10] = { p.lowGain->get(), p.lowFreq->get(), p.lmGain->get(), p.lmFreq->get(), p.lmQ->get(),
                          p.hmGain->get(), p.hmFreq->get(), p.hmQ->get(), p.highGain->get(), p.highFreq->get() };
    if (cacheValid && std::equal (std::begin (v), std::end (v), std::begin (cache)))
        return;

    for (auto& ch : filters)
    {
        ch[0].design (Biquad::Type::LowShelf,  sampleRate, v[1], 0.707, v[0]);
        ch[1].design (Biquad::Type::Peak,      sampleRate, v[3], v[4],  v[2]);
        ch[2].design (Biquad::Type::Peak,      sampleRate, v[6], v[7],  v[5]);
        ch[3].design (Biquad::Type::HighShelf, sampleRate, v[9], 0.707, v[8]);
    }
    std::copy (std::begin (v), std::end (v), std::begin (cache));
    cacheValid = true;
}

void EqUnit::process (float* const* channels, int numChannels, int numSamples) noexcept
{
    updateIfNeeded();
    for (int c = 0; c < juce::jmin (2, numChannels); ++c)
    {
        auto& f = filters[c];
        float* d = channels[c];
        for (int i = 0; i < numSamples; ++i)
            d[i] = f[3].process (f[2].process (f[1].process (f[0].process (d[i]))));
    }
}

double EqUnit::responseDb (const ChannelParams& p, double freq, double sr)
{
    Biquad b;
    double mag = 1.0;
    b.design (Biquad::Type::LowShelf,  sr, p.lowFreq->get(),  0.707,        p.lowGain->get());  mag *= b.magnitudeAt (freq, sr);
    b.design (Biquad::Type::Peak,      sr, p.lmFreq->get(),   p.lmQ->get(), p.lmGain->get());   mag *= b.magnitudeAt (freq, sr);
    b.design (Biquad::Type::Peak,      sr, p.hmFreq->get(),   p.hmQ->get(), p.hmGain->get());   mag *= b.magnitudeAt (freq, sr);
    b.design (Biquad::Type::HighShelf, sr, p.highFreq->get(), 0.707,        p.highGain->get()); mag *= b.magnitudeAt (freq, sr);
    return 20.0 * std::log10 (juce::jmax (1.0e-9, mag));
}

//==============================================================================
juce::String CompUnit::getName() const { return fr ("Compresseur"); }

void CompUnit::prepare (double sr, int)
{
    comp.prepare (sr);
    cacheValid = false;
}

void CompUnit::process (float* const* channels, int numChannels, int numSamples) noexcept
{
    Compressor::Settings s;
    s.thresholdDb = params.compThreshold->get();
    s.ratio       = params.compRatio->get();
    s.attackMs    = params.compAttack->get();
    s.releaseMs   = params.compRelease->get();
    s.makeupDb    = params.compGain->get();

    if (! cacheValid || ! juce::exactlyEqual (s.thresholdDb, cache.thresholdDb) || ! juce::exactlyEqual (s.ratio, cache.ratio)
        || ! juce::exactlyEqual (s.attackMs, cache.attackMs) || ! juce::exactlyEqual (s.releaseMs, cache.releaseMs)
        || ! juce::exactlyEqual (s.makeupDb, cache.makeupDb))
    {
        comp.update (s);
        cache = s;
        cacheValid = true;
    }

    float* l = channels[0];
    float* r = numChannels > 1 ? channels[1] : nullptr;
    for (int i = 0; i < numSamples; ++i)
    {
        const float level = r != nullptr ? juce::jmax (std::abs (l[i]), std::abs (r[i])) : std::abs (l[i]);
        const float g = comp.processGain (level);
        l[i] *= g;
        if (r != nullptr)
            r[i] *= g;
    }
    reduction.store (comp.getReductionDb(), std::memory_order_relaxed);
}

} // namespace diligence
