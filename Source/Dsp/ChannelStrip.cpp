#include "ChannelStrip.h"
#include <juce_audio_basics/juce_audio_basics.h>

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

    createEqComp (s, pre, displayName, p);

    p.pan     = &s.add (pre + ".pan",     n + "Pan",     { -1.0f, 1.0f, 0.01f }, 0.0f, ParamKind::Continuous);
    p.fader   = &s.add (pre + ".fader",   n + "Fader",   faderRange(), 0.0f, ParamKind::Continuous, "dB");
    p.mute    = &s.add (pre + ".mute",    n + "Mute",    toggleRange(), 0.0f, ParamKind::Toggle);
    p.solo    = &s.add (pre + ".solo",    n + "Solo",    toggleRange(), 0.0f, ParamKind::Toggle);
    p.monitor      = &s.add (pre + ".monitor",       n + "Monitor",       toggleRange(), 0.0f, ParamKind::Toggle);
    p.monitorLevel = &s.add (pre + ".monitor.level", n + "Monitor Level", faderRange(),  0.0f, ParamKind::Continuous, "dB");
    return p;
}

void ChannelParams::createEqComp (ParameterStore& s, const juce::String& prefix, const juce::String& displayName, ChannelParams& p)
{
    const auto n = displayName + " ";
    p.eqOn     = &s.add (prefix + ".eq.on",       n + "EQ On",         toggleRange(), 0.0f, ParamKind::Toggle);
    p.lowGain  = &s.add (prefix + ".eq.low.gain", n + "EQ Low Gain",   { -12.0f, 12.0f, 0.1f }, 0.0f, ParamKind::Continuous, "dB");
    p.lowFreq  = &s.add (prefix + ".eq.low.freq", n + "EQ Low Freq",   logRange (32.0f, 1600.0f), 100.0f, ParamKind::Continuous, "Hz");
    p.lmGain   = &s.add (prefix + ".eq.lm.gain",  n + "EQ LoMid Gain", { -12.0f, 12.0f, 0.1f }, 0.0f, ParamKind::Continuous, "dB");
    p.lmFreq   = &s.add (prefix + ".eq.lm.freq",  n + "EQ LoMid Freq", logRange (32.0f, 16000.0f), 400.0f, ParamKind::Continuous, "Hz");
    p.lmQ      = &s.add (prefix + ".eq.lm.q",     n + "EQ LoMid Q",    logRange (0.25f, 16.0f), 1.0f, ParamKind::Continuous);
    p.hmGain   = &s.add (prefix + ".eq.hm.gain",  n + "EQ HiMid Gain", { -12.0f, 12.0f, 0.1f }, 0.0f, ParamKind::Continuous, "dB");
    p.hmFreq   = &s.add (prefix + ".eq.hm.freq",  n + "EQ HiMid Freq", logRange (32.0f, 16000.0f), 2000.0f, ParamKind::Continuous, "Hz");
    p.hmQ      = &s.add (prefix + ".eq.hm.q",     n + "EQ HiMid Q",    logRange (0.25f, 16.0f), 1.0f, ParamKind::Continuous);
    p.highGain = &s.add (prefix + ".eq.high.gain",n + "EQ High Gain",  { -12.0f, 12.0f, 0.1f }, 0.0f, ParamKind::Continuous, "dB");
    p.highFreq = &s.add (prefix + ".eq.high.freq",n + "EQ High Freq",  logRange (1700.0f, 18000.0f), 8000.0f, ParamKind::Continuous, "Hz");

    p.fxMono   = &s.add (prefix + ".fx.mono",     n + "FX Mono",       toggleRange(), 0.0f, ParamKind::Toggle);

    p.compOn        = &s.add (prefix + ".comp.on",        n + "Comp On",        toggleRange(), 0.0f, ParamKind::Toggle);
    p.compThreshold = &s.add (prefix + ".comp.threshold", n + "Comp Threshold", { -32.0f, 0.0f, 0.1f }, 0.0f, ParamKind::Continuous, "dB");
    p.compRatio     = &s.add (prefix + ".comp.ratio",     n + "Comp Ratio",     logRange (1.0f, 20.0f), 1.0f, ParamKind::Continuous, ":1");
    p.compAttack    = &s.add (prefix + ".comp.attack",    n + "Comp Attack",    logRange (2.0f, 200.0f), 2.0f, ParamKind::Continuous, "ms");
    p.compRelease   = &s.add (prefix + ".comp.release",   n + "Comp Release",   logRange (10.0f, 1000.0f), 100.0f, ParamKind::Continuous, "ms");
    p.compGain      = &s.add (prefix + ".comp.gain",      n + "Comp Gain",      { 0.0f, 20.0f, 0.1f }, 0.0f, ParamKind::Continuous, "dB");
}

static inline float dbToGain (float db) noexcept { return db <= -95.9f ? 0.0f : std::pow (10.0f, db / 20.0f); }

void ChannelStrip::prepare (double, int)
{
    reset();
}

void ChannelStrip::reset()
{
    currentGain = 0.0f;
}

void ChannelStrip::processPre (const float* input, float* output, int numSamples, const ChannelParams& p) noexcept
{
    const float trimGain = dbToGain (p.trim->get()) * (p.phase->isOn() ? -1.0f : 1.0f);
    float inPk = 0.0f;

    if (input == nullptr)
        juce::FloatVectorOperations::clear (output, numSamples);
    else
    {
        const auto r = juce::FloatVectorOperations::findMinAndMax (input, numSamples);
        inPk = juce::jmax (r.getEnd(), -r.getStart());
        juce::FloatVectorOperations::multiply (output, input, trimGain, numSamples);
    }

    inputPeak.store (juce::jmax (inPk, inputPeak.load (std::memory_order_relaxed)), std::memory_order_relaxed);
}

void ChannelStrip::processPost (float* const* bufs, int numBufs, int numSamples, const ChannelParams& p, bool soloMuted) noexcept
{
    const bool muted = p.mute->isOn() || soloMuted;
    const float targetGain = muted ? 0.0f : dbToGain (p.fader->get());

    for (int b = 0; b < numBufs; ++b)
    {
        float* buffer = bufs[b];
        if (buffer == nullptr)
            continue;
        if (std::abs (targetGain - currentGain) < 1.0e-6f)
            juce::FloatVectorOperations::multiply (buffer, targetGain, numSamples);
        else
        {
            const float gainStep = (targetGain - currentGain) / (float) juce::jmax (1, numSamples);
            float g = currentGain;
            for (int i = 0; i < numSamples; ++i)
            {
                g += gainStep;
                buffer[i] *= g;
            }
        }
    }
    currentGain = targetGain;

    const auto r = juce::FloatVectorOperations::findMinAndMax (bufs[0], numSamples);
    const float outPk = juce::jmax (r.getEnd(), -r.getStart());
    // décroissance des vu-mètres gérée côté UI : ici on garde le max du bloc
    outputPeak.store (juce::jmax (outPk, outputPeak.load (std::memory_order_relaxed)), std::memory_order_relaxed);
}

} // namespace diligence
