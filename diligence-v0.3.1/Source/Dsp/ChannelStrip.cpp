#include "ChannelStrip.h"

namespace diligence
{

ChannelParams ChannelParams::create (ParameterStore& s, int idx, const juce::String& displayName)
{
    const auto pre = prefixFor (idx);
    const auto n = displayName + " ";
    ChannelParams p;

    p.trim  = &s.add (pre + ".trim",  n + "Trim",  { -24.0f, 24.0f, 0.1f }, 0.0f, ParamKind::Continuous, "dB");
    p.phase = &s.add (pre + ".phase", n + "Phase", toggleRange(), 0.0f, ParamKind::Toggle);
    p.link  = &s.add (pre + ".link",  n + "Link",  toggleRange(), 0.0f, ParamKind::Toggle);

    p.eqOn     = &s.add (pre + ".eq.on",       n + "EQ On",         toggleRange(), 0.0f, ParamKind::Toggle);
    p.lowGain  = &s.add (pre + ".eq.low.gain", n + "EQ Low Gain",   { -12.0f, 12.0f, 0.1f }, 0.0f, ParamKind::Continuous, "dB");
    p.lowFreq  = &s.add (pre + ".eq.low.freq", n + "EQ Low Freq",   logRange (32.0f, 1600.0f), 100.0f, ParamKind::Continuous, "Hz");
    p.lmGain   = &s.add (pre + ".eq.lm.gain",  n + "EQ LoMid Gain", { -12.0f, 12.0f, 0.1f }, 0.0f, ParamKind::Continuous, "dB");
    p.lmFreq   = &s.add (pre + ".eq.lm.freq",  n + "EQ LoMid Freq", logRange (32.0f, 16000.0f), 400.0f, ParamKind::Continuous, "Hz");
    p.lmQ      = &s.add (pre + ".eq.lm.q",     n + "EQ LoMid Q",    logRange (0.25f, 16.0f), 1.0f, ParamKind::Continuous);
    p.hmGain   = &s.add (pre + ".eq.hm.gain",  n + "EQ HiMid Gain", { -12.0f, 12.0f, 0.1f }, 0.0f, ParamKind::Continuous, "dB");
    p.hmFreq   = &s.add (pre + ".eq.hm.freq",  n + "EQ HiMid Freq", logRange (32.0f, 16000.0f), 2000.0f, ParamKind::Continuous, "Hz");
    p.hmQ      = &s.add (pre + ".eq.hm.q",     n + "EQ HiMid Q",    logRange (0.25f, 16.0f), 1.0f, ParamKind::Continuous);
    p.highGain = &s.add (pre + ".eq.high.gain",n + "EQ High Gain",  { -12.0f, 12.0f, 0.1f }, 0.0f, ParamKind::Continuous, "dB");
    p.highFreq = &s.add (pre + ".eq.high.freq",n + "EQ High Freq",  logRange (1700.0f, 18000.0f), 8000.0f, ParamKind::Continuous, "Hz");

    p.compOn        = &s.add (pre + ".comp.on",        n + "Comp On",        toggleRange(), 0.0f, ParamKind::Toggle);
    p.compThreshold = &s.add (pre + ".comp.threshold", n + "Comp Threshold", { -32.0f, 0.0f, 0.1f }, 0.0f, ParamKind::Continuous, "dB");
    p.compRatio     = &s.add (pre + ".comp.ratio",     n + "Comp Ratio",     logRange (1.0f, 20.0f), 1.0f, ParamKind::Continuous, ":1");
    p.compAttack    = &s.add (pre + ".comp.attack",    n + "Comp Attack",    logRange (2.0f, 200.0f), 2.0f, ParamKind::Continuous, "ms");
    p.compRelease   = &s.add (pre + ".comp.release",   n + "Comp Release",   logRange (10.0f, 1000.0f), 100.0f, ParamKind::Continuous, "ms");
    p.compGain      = &s.add (pre + ".comp.gain",      n + "Comp Gain",      { 0.0f, 20.0f, 0.1f }, 0.0f, ParamKind::Continuous, "dB");

    p.pan   = &s.add (pre + ".pan",   n + "Pan",   { -1.0f, 1.0f, 0.01f }, 0.0f, ParamKind::Continuous);
    p.fader = &s.add (pre + ".fader", n + "Fader", faderRange(), 0.0f, ParamKind::Continuous, "dB");
    p.mute  = &s.add (pre + ".mute",  n + "Mute",  toggleRange(), 0.0f, ParamKind::Toggle);
    p.solo  = &s.add (pre + ".solo",  n + "Solo",  toggleRange(), 0.0f, ParamKind::Toggle);
    return p;
}

static inline float dbToGain (float db) noexcept { return db <= -95.9f ? 0.0f : std::pow (10.0f, db / 20.0f); }

void ChannelStrip::prepare (double newSampleRate, int)
{
    sampleRate = newSampleRate;
    eqCache = {};
    compCacheValid = false;
    comp.prepare (sampleRate);
    reset();
}

void ChannelStrip::reset()
{
    low.reset(); lowMid.reset(); highMid.reset(); high.reset();
    comp.reset();
    currentGain = 0.0f;
}

void ChannelStrip::updateEqIfNeeded (const ChannelParams& p) noexcept
{
    auto& c = eqCache;
    const float lg = p.lowGain->get(), lf = p.lowFreq->get();
    const float mg = p.lmGain->get(),  mf = p.lmFreq->get(),  mq = p.lmQ->get();
    const float hg = p.hmGain->get(),  hf = p.hmFreq->get(),  hq = p.hmQ->get();
    const float tg = p.highGain->get(),tf = p.highFreq->get();

    if (! juce::exactlyEqual (lg, c.lowG) || ! juce::exactlyEqual (lf, c.lowF))           { low.design     (Biquad::Type::LowShelf,  sampleRate, lf, 0.707, lg); c.lowG = lg; c.lowF = lf; }
    if (! juce::exactlyEqual (mg, c.lmG) || ! juce::exactlyEqual (mf, c.lmF) || ! juce::exactlyEqual (mq, c.lmQ)) { lowMid.design (Biquad::Type::Peak,    sampleRate, mf, mq, mg);    c.lmG = mg; c.lmF = mf; c.lmQ = mq; }
    if (! juce::exactlyEqual (hg, c.hmG) || ! juce::exactlyEqual (hf, c.hmF) || ! juce::exactlyEqual (hq, c.hmQ)) { highMid.design (Biquad::Type::Peak,   sampleRate, hf, hq, hg);    c.hmG = hg; c.hmF = hf; c.hmQ = hq; }
    if (! juce::exactlyEqual (tg, c.highG) || ! juce::exactlyEqual (tf, c.highF))         { high.design    (Biquad::Type::HighShelf, sampleRate, tf, 0.707, tg); c.highG = tg; c.highF = tf; }
}

void ChannelStrip::updateCompIfNeeded (const ChannelParams& p) noexcept
{
    Compressor::Settings s;
    s.thresholdDb = p.compThreshold->get();
    s.ratio       = p.compRatio->get();
    s.attackMs    = p.compAttack->get();
    s.releaseMs   = p.compRelease->get();
    s.makeupDb    = p.compGain->get();

    if (! compCacheValid || ! juce::exactlyEqual (s.thresholdDb, compCache.thresholdDb) || ! juce::exactlyEqual (s.ratio, compCache.ratio)
        || ! juce::exactlyEqual (s.attackMs, compCache.attackMs) || ! juce::exactlyEqual (s.releaseMs, compCache.releaseMs) || ! juce::exactlyEqual (s.makeupDb, compCache.makeupDb))
    {
        comp.update (s);
        compCache = s;
        compCacheValid = true;
    }
}

void ChannelStrip::process (const float* input, float* output, int numSamples, const ChannelParams& p, bool soloMuted) noexcept
{
    const float trimGain = dbToGain (p.trim->get()) * (p.phase->isOn() ? -1.0f : 1.0f);
    const bool eqOn = p.eqOn->isOn();
    const bool compOn = p.compOn->isOn();

    if (eqOn)   updateEqIfNeeded (p);
    if (compOn) updateCompIfNeeded (p);

    const bool muted = p.mute->isOn() || soloMuted;
    const float targetGain = muted ? 0.0f : dbToGain (p.fader->get());
    const float gainStep = (targetGain - currentGain) / (float) juce::jmax (1, numSamples);

    float inPk = 0.0f, outPk = 0.0f;

    for (int i = 0; i < numSamples; ++i)
    {
        float x = input != nullptr ? input[i] : 0.0f;
        inPk = juce::jmax (inPk, std::abs (x));

        x *= trimGain;

        if (eqOn)
        {
            x = low.process (x);
            x = lowMid.process (x);
            x = highMid.process (x);
            x = high.process (x);
        }

        if (compOn)
            x = comp.process (x);

        currentGain += gainStep;
        x *= currentGain;

        outPk = juce::jmax (outPk, std::abs (x));
        output[i] = x;
    }

    currentGain = targetGain;

    // décroissance des vu-mètres gérée côté UI : ici on garde le max du bloc
    inputPeak.store (juce::jmax (inPk, inputPeak.load (std::memory_order_relaxed)), std::memory_order_relaxed);
    outputPeak.store (juce::jmax (outPk, outputPeak.load (std::memory_order_relaxed)), std::memory_order_relaxed);
    gainReduction.store (compOn ? comp.getReductionDb() : 0.0f, std::memory_order_relaxed);
}

double ChannelStrip::eqResponseDb (const ChannelParams& p, double freq, double sr)
{
    if (! p.eqOn->isOn())
        return 0.0;

    Biquad b;
    double mag = 1.0;
    b.design (Biquad::Type::LowShelf,  sr, p.lowFreq->get(),  0.707,          p.lowGain->get());  mag *= b.magnitudeAt (freq, sr);
    b.design (Biquad::Type::Peak,      sr, p.lmFreq->get(),   p.lmQ->get(),   p.lmGain->get());   mag *= b.magnitudeAt (freq, sr);
    b.design (Biquad::Type::Peak,      sr, p.hmFreq->get(),   p.hmQ->get(),   p.hmGain->get());   mag *= b.magnitudeAt (freq, sr);
    b.design (Biquad::Type::HighShelf, sr, p.highFreq->get(), 0.707,          p.highGain->get()); mag *= b.magnitudeAt (freq, sr);
    return 20.0 * std::log10 (juce::jmax (1.0e-9, mag));
}

} // namespace diligence
