#include "AudioEngine.h"

namespace diligence
{

AudioEngine::AudioEngine (ParameterStore& store, RoutingMatrix& m, const DeviceProfile& prof)
    : masterFader (store.add ("master.fader", "Master Fader", faderRange(), 0.0f, ParamKind::Continuous, "dB")),
      masterMute  (store.add ("master.mute",  "Master Mute",  toggleRange(), 0.0f, ParamKind::Toggle)),
      params (store), matrix (m), profile (prof),
      numStrips (juce::jmin (prof.numInputs(), maxChannels))
{
    for (int i = 0; i < numStrips; ++i)
        channelParams[(size_t) i] = ChannelParams::create (store, i, getChannelName (i));

    for (int b = 0; b < numBuses; ++b)
    {
        const auto id = "bus" + juce::String (b + 1);
        busFader[(size_t) b] = &store.add (id + ".fader", "Bus " + juce::String (b + 1) + " Fader", faderRange(), 0.0f, ParamKind::Continuous, "dB");
        busMute[(size_t) b]  = &store.add (id + ".mute",  "Bus " + juce::String (b + 1) + " Mute",  toggleRange(), 0.0f, ParamKind::Toggle);
        busNames.add ("Bus " + juce::String (b + 1));
        ChannelParams::createEqComp (store, id, "Bus " + juce::String (b + 1), busFxParams[(size_t) b]);
    }

    inputMap.fill (-1);
    outputMap.fill (-1);
    for (int a = 0; a < numExtIns; ++a)
        extInNames.add ("Ext In " + juce::String (a + 1));
    for (int v = 0; v < numExtOuts; ++v)
        extOutNames.add ("Ext Out " + juce::String (v + 1));

    numOutputs = juce::jmin (profile.numOutputs(), RoutingMatrix::maxDestinations - destForOutput (0));

    stripBuffer.setSize (maxChannels, internalBlockSize);
    masterBuffer.setSize (2, internalBlockSize);
    busBuffer.setSize (numBuses * 2, internalBlockSize);
    extInBuffer.setSize (numExtIns * 2, internalBlockSize);
    extOutBuffer.setSize (numExtOuts * 2, internalBlockSize);

    applyDefaultRouting();
}

juce::String AudioEngine::getChannelName (int i) const
{
    return juce::isPositiveAndBelow (i, profile.numInputs()) ? profile.inputs[i].name : "In " + juce::String (i + 1);
}

juce::String AudioEngine::getSourceName (int src) const
{
    if (src == sourceForMaster (0)) return "Master L";
    if (src == sourceForMaster (1)) return "Master R";
    if (isBusSource (src))          return busNames[(src - sourceForBus (0, 0)) / 2] + ((src - sourceForBus (0, 0)) % 2 == 0 ? " L" : " R");
    if (isExtInSource (src))          return extInNames[(src - sourceForExtIn (0, 0)) / 2] + ((src - sourceForExtIn (0, 0)) % 2 == 0 ? " L" : " R");
    if (src < sourceForStrip (0))   return "In " + juce::String (src - sourceForInput (0) + 1) + " (direct)";
    if (src < getNumSources())      return getChannelName (src - sourceForStrip (0)) + " (tranche)";
    return {};
}

juce::String AudioEngine::getDestinationName (int dst) const
{
    if (isBusDestination (dst))
        return juce::String (juce::CharPointer_UTF8 ("\xe2\x86\x92 ")) + busNames[dst / 2] + (dst % 2 == 0 ? " L" : " R");

    if (isExtOutDestination (dst))
        return juce::String (juce::CharPointer_UTF8 ("\xe2\x87\xa2 ")) + extOutNames[(dst - destForExtOut (0, 0)) / 2] + ((dst - destForExtOut (0, 0)) % 2 == 0 ? " L" : " R");

    dst -= destForOutput (0);
    if (juce::isPositiveAndBelow (dst, profile.numOutputs()))
        return profile.outputs[dst].name;
    if (juce::isPositiveAndBelow (dst, deviceOutputNames.size()))
        return deviceOutputNames[dst];
    return "Out " + juce::String (dst + 1);
}

void AudioEngine::applyDefaultRouting()
{
    matrix.clear();
    const int l = profile.defaultMasterOutputLeft;
    matrix.setGain (sourceForMaster (0), destForOutput (l), 1.0f);
    matrix.setGain (sourceForMaster (1), destForOutput (l + 1), 1.0f);
}

void AudioEngine::waitForAudioThread() const
{
    if (! running.load())
        return;
    const auto start = callbackCounter.load();
    for (int i = 0; i < 100 && callbackCounter.load() - start < 2; ++i)
        juce::Thread::sleep (2);
}

void AudioEngine::setExtInBridge (int slot, ClockBridge* bridge, const juce::String& name)
{
    if (! juce::isPositiveAndBelow (slot, numExtIns))
        return;
    extInBridges[(size_t) slot] = bridge;
    extInNames.set (slot, name.isNotEmpty() ? name : "Ext In " + juce::String (slot + 1));
    if (bridge == nullptr)
        waitForAudioThread();
}

void AudioEngine::setExtOutBridge (int v, ClockBridge* bridge, const juce::String& name)
{
    if (! juce::isPositiveAndBelow (v, numExtOuts))
        return;
    extOutBridges[(size_t) v] = bridge;
    extOutNames.set (v, name.isNotEmpty() ? name : "Ext Out " + juce::String (v + 1));
    if (bridge == nullptr)
        waitForAudioThread();
}

void AudioEngine::setBusName (int bus, const juce::String& name)
{
    if (! juce::isPositiveAndBelow (bus, numBuses))
        return;
    busNames.set (bus, name);
    if (auto* h = busShare.load())
        busshare::setName (h, (uint32_t) bus, name.toRawUTF8());
}

void AudioEngine::setBusShare (busshare::Header* h)
{
    if (h != nullptr)
    {
        h->sampleRate.store ((uint32_t) sampleRate.load());
        for (int b = 0; b < numBuses && b < (int) busshare::maxBuses; ++b)
        {
            busshare::setName (h, (uint32_t) b, busNames[b].toRawUTF8());
            h->buses[b].active.store (1);
        }
    }
    else if (auto* old = busShare.load())
        for (auto& slot : old->buses)
            slot.active.store (0);

    busShare = h;
    if (h == nullptr)
        waitForAudioThread();
}

void AudioEngine::prepareFx (FxUnit& unit) const
{
    unit.prepare (sampleRate.load(), internalBlockSize);
}

void AudioEngine::setFxRack (int target, FxList units)
{
    if (! juce::isPositiveAndBelow (target, numFxTargets))
        return;
    auto rack = units.empty() ? nullptr : std::make_unique<FxRack>();
    if (rack != nullptr)
        rack->units = std::move (units);
    racks[(size_t) target].store (rack.get(), std::memory_order_release);
    waitForAudioThread();
    rackOwners[(size_t) target] = std::move (rack);   // l'ancienne chaîne est libérée ici, hors du fil audio
}

float AudioEngine::takeDestinationPeak (int dst) noexcept
{
    return juce::isPositiveAndBelow (dst, RoutingMatrix::maxDestinations) ? destPeak[(size_t) dst].exchange (0.0f) : 0.0f;
}

//==============================================================================
void AudioEngine::audioDeviceAboutToStart (juce::AudioIODevice* device)
{
    prepare (device->getCurrentSampleRate(), device->getCurrentBufferSizeSamples(),
             device->getActiveInputChannels(), device->getActiveOutputChannels(), device->getOutputChannelNames());
}

void AudioEngine::prepare (double sr, int bs, const juce::BigInteger& activeIns,
                           const juce::BigInteger& activeOuts, const juce::StringArray& outNames)
{
    sampleRate = sr;
    if (auto* h = busShare.load())
        h->sampleRate.store ((uint32_t) sr);

    // Correspondance canal physique -> index dans le tableau du callback (JUCE ne passe que les canaux actifs).
    auto buildMap = [] (const juce::BigInteger& active, auto& map)
    {
        map.fill (-1);
        int cb = 0;
        for (int phys = 0; phys < (int) map.size(); ++phys)
            if (active[phys])
                map[(size_t) phys] = cb++;
    };

    buildMap (activeIns, inputMap);
    buildMap (activeOuts, outputMap);

    deviceOutputNames = outNames;
    blockSize = bs;
    numOutputs = juce::jlimit (0, RoutingMatrix::maxDestinations - destForOutput (0),
                               juce::jmax (deviceOutputNames.size(), profile.numOutputs()));

    for (int i = 0; i < numStrips; ++i)
        strips[(size_t) i].prepare (sr, bs);

    for (auto& rack : rackOwners)
        if (rack != nullptr)
            for (auto& u : rack->units)
                u->prepare (sr, internalBlockSize);

    masterGainSmoothed = 0.0f;
    busGainSmoothed.fill (0.0f);
    running = true;
}

void AudioEngine::audioDeviceStopped()
{
    running = false;
}

void AudioEngine::audioDeviceIOCallbackWithContext (const float* const* in, int numIn, float* const* out, int numOut,
                                                    int numSamples, const juce::AudioIODeviceCallbackContext&)
{
    for (int i = 0; i < numOut; ++i)
        if (out[i] != nullptr)
            juce::FloatVectorOperations::clear (out[i], numSamples);

    // Découpe en blocs internes si l'hôte envoie plus que prévu (ne devrait pas arriver en ASIO).
    for (int offset = 0; offset < numSamples; offset += internalBlockSize)
        processChunk (in, numIn, out, numOut, offset, juce::jmin (internalBlockSize, numSamples - offset));

    callbackCounter.fetch_add (1, std::memory_order_release);
}

void AudioEngine::processChunk (const float* const* in, int numIn, float* const* out, int numOut, int offset, int n) noexcept
{
    constexpr float halfPi = juce::MathConstants<float>::halfPi;

    std::array<const float*, RoutingMatrix::maxSources> sources {};
    std::array<float*, RoutingMatrix::maxDestinations> dests {};

    // 1) Entrées physiques
    for (int ch = 0; ch < numStrips; ++ch)
    {
        const int cb = inputMap[(size_t) ch];
        sources[(size_t) sourceForInput (ch)] = (cb >= 0 && cb < numIn && in[cb] != nullptr) ? in[cb] + offset : nullptr;
    }

    // 1b) Sons des applis Windows (ponts d'horloge)
    for (int a = 0; a < numExtIns; ++a)
    {
        float* l = extInBuffer.getWritePointer (a * 2);
        float* r = extInBuffer.getWritePointer (a * 2 + 1);
        if (auto* bridge = extInBridges[(size_t) a].load (std::memory_order_acquire))
        {
            bridge->pull (l, r, n);
            sources[(size_t) sourceForExtIn (a, 0)] = l;
            sources[(size_t) sourceForExtIn (a, 1)] = r;
        }
        else
        {
            sources[(size_t) sourceForExtIn (a, 0)] = nullptr;
            sources[(size_t) sourceForExtIn (a, 1)] = nullptr;
        }
    }

    // 2) Tranches
    bool anySolo = false;
    for (int ch = 0; ch < numStrips; ++ch)
        anySolo = anySolo || channelParams[(size_t) ch].solo->isOn();

    auto isLeader = [this] (int ch) { return ch % 2 == 0 && ch + 1 < numStrips && channelParams[(size_t) ch].link->isOn(); };
    auto isFollower = [this] (int ch) { return ch % 2 == 1 && channelParams[(size_t) ch - 1].link->isOn(); };

    // 2a) trim / phase
    for (int ch = 0; ch < numStrips; ++ch)
    {
        const auto& p = channelParams[(size_t) (isFollower (ch) ? ch - 1 : ch)];
        strips[(size_t) ch].processPre (sources[(size_t) sourceForInput (ch)], stripBuffer.getWritePointer (ch), n, p);
    }

    // 2b) chaînes d'effets : une paire liée passe en stéréo dans la chaîne de la voie impaire (1, 3…)
    for (int ch = 0; ch < numStrips; ++ch)
    {
        if (isFollower (ch))
            continue;
        if (auto* rack = racks[(size_t) ch].load (std::memory_order_acquire))
        {
            float* chans[2] = { stripBuffer.getWritePointer (ch), isLeader (ch) ? stripBuffer.getWritePointer (ch + 1) : nullptr };
            rack->process (chans, isLeader (ch) ? 2 : 1, n);
        }
    }

    // 2c) mute / fader
    for (int ch = 0; ch < numStrips; ++ch)
    {
        const auto& p = channelParams[(size_t) (isFollower (ch) ? ch - 1 : ch)];
        const bool soloMuted = anySolo && ! p.solo->isOn();
        float* buf = stripBuffer.getWritePointer (ch);
        strips[(size_t) ch].processPost (buf, n, p, soloMuted);
        sources[(size_t) sourceForStrip (ch)] = buf;
    }

    // 3) Bus Master (pan à puissance constante ; paire liée = balance)
    float* mL = masterBuffer.getWritePointer (0);
    float* mR = masterBuffer.getWritePointer (1);
    juce::FloatVectorOperations::clear (mL, n);
    juce::FloatVectorOperations::clear (mR, n);

    for (int ch = 0; ch < numStrips; ++ch)
    {
        const bool leader = isLeader (ch);
        const bool follower = isFollower (ch);

        float gl, gr;
        if (leader || follower)
        {
            const float bal = channelParams[(size_t) (leader ? ch : ch - 1)].pan->get();
            gl = leader ? (bal > 0.0f ? 1.0f - bal : 1.0f) : 0.0f;
            gr = follower ? (bal < 0.0f ? 1.0f + bal : 1.0f) : 0.0f;
        }
        else
        {
            const float angle = (channelParams[(size_t) ch].pan->get() + 1.0f) * 0.5f * halfPi;
            gl = std::cos (angle);
            gr = std::sin (angle);
        }

        const float* s = stripBuffer.getReadPointer (ch);
        if (gl > 0.0f) juce::FloatVectorOperations::addWithMultiply (mL, s, gl, n);
        if (gr > 0.0f) juce::FloatVectorOperations::addWithMultiply (mR, s, gr, n);
    }

    const float target = masterMute.isOn() ? 0.0f
                       : (masterFader.get() <= -95.9f ? 0.0f : juce::Decibels::decibelsToGain (masterFader.get()));
    if (std::abs (target - masterGainSmoothed) < 1.0e-6f)
    {
        juce::FloatVectorOperations::multiply (mL, target, n);
        juce::FloatVectorOperations::multiply (mR, target, n);
    }
    else
    {
        const float step = (target - masterGainSmoothed) / (float) n;
        float g = masterGainSmoothed;
        for (int i = 0; i < n; ++i) { g += step; mL[i] *= g; mR[i] *= g; }
    }
    masterGainSmoothed = target;

    masterPeak[0] = juce::jmax (masterPeak[0].load(), juce::FloatVectorOperations::findMaximum (mL, n),
                                - juce::FloatVectorOperations::findMinimum (mL, n));
    masterPeak[1] = juce::jmax (masterPeak[1].load(), juce::FloatVectorOperations::findMaximum (mR, n),
                                - juce::FloatVectorOperations::findMinimum (mR, n));

    sources[(size_t) sourceForMaster (0)] = mL;
    sources[(size_t) sourceForMaster (1)] = mR;

    auto storePeak = [] (std::atomic<float>& slot, const float* data, int num)
    {
        const auto r = juce::FloatVectorOperations::findMinAndMax (data, num);
        slot = juce::jmax (slot.load (std::memory_order_relaxed), r.getEnd(), -r.getStart());
    };

    const int numSrc = getNumSources();

    // 4) Matrice, passe 1 : sources → entrées des bus (les bus ne sont pas encore des sources)
    for (int b = 0; b < numBuses * 2; ++b)
    {
        sources[(size_t) sourceForBus (0, 0) + (size_t) b] = nullptr;
        dests[(size_t) b] = busBuffer.getWritePointer (b);
    }
    matrix.process (sources.data(), numSrc, dests.data(), numBuses * 2, n);

    // 5) Chaîne FX, fader / mute des bus, puis les bus deviennent des sources
    for (int b = 0; b < numBuses; ++b)
    {
        if (auto* rack = racks[(size_t) fxTargetForBus (b)].load (std::memory_order_acquire))
        {
            float* chans[2] = { busBuffer.getWritePointer (b * 2), busBuffer.getWritePointer (b * 2 + 1) };
            rack->process (chans, 2, n);
        }

        const auto& f = *busFader[(size_t) b];
        const float busTarget = busMute[(size_t) b]->isOn() || f.get() <= -95.9f ? 0.0f : juce::Decibels::decibelsToGain (f.get());
        const float start = busGainSmoothed[(size_t) b];
        busGainSmoothed[(size_t) b] = busTarget;

        for (int side = 0; side < 2; ++side)
        {
            float* d = busBuffer.getWritePointer (b * 2 + side);
            storePeak (destPeak[(size_t) destForBus (b, side)], d, n);   // niveau entrant (pré-fader)

            if (std::abs (busTarget - start) < 1.0e-6f)
                juce::FloatVectorOperations::multiply (d, busTarget, n);
            else
                for (int i = 0; i < n; ++i)
                    d[i] *= start + (busTarget - start) * (float) (i + 1) / (float) n;

            storePeak (busPeak[(size_t) (b * 2 + side)], d, n);          // niveau sortant (post-fader)
            sources[(size_t) sourceForBus (b, side)] = d;
            dests[(size_t) destForBus (b, side)] = nullptr;
        }
    }

    // 5 bis) Publication des bus pour le plugin OBS (mémoire partagée, sans verrou)
    if (auto* h = busShare.load (std::memory_order_acquire))
    {
        for (int b = 0; b < numBuses && b < (int) busshare::maxBuses; ++b)
            busshare::write (h, (uint32_t) b, busBuffer.getReadPointer (b * 2), busBuffer.getReadPointer (b * 2 + 1), n);
        h->heartbeat.fetch_add (1, std::memory_order_relaxed);
    }

    // 6) Matrice, passe 2 : toutes les sources (bus compris) → sorties virtuelles et physiques
    for (int v = 0; v < numExtOuts * 2; ++v)
        dests[(size_t) destForExtOut (0, 0) + (size_t) v] = extOutBuffer.getWritePointer (v);

    const int no = numOutputs.load (std::memory_order_relaxed);
    for (int o = 0; o < no; ++o)
    {
        const int cb = outputMap[(size_t) o];
        dests[(size_t) destForOutput (o)] = (cb >= 0 && cb < numOut && out[cb] != nullptr) ? out[cb] + offset : nullptr;
    }

    matrix.process (sources.data(), numSrc, dests.data(), destForOutput (no), n);

    for (int o = 0; o < no; ++o)
        if (auto* d = dests[(size_t) destForOutput (o)])
            storePeak (destPeak[(size_t) destForOutput (o)], d, n);

    for (int v = 0; v < numExtOuts; ++v)
    {
        const float* l = extOutBuffer.getReadPointer (v * 2);
        const float* r = extOutBuffer.getReadPointer (v * 2 + 1);
        storePeak (destPeak[(size_t) destForExtOut (v, 0)], l, n);
        storePeak (destPeak[(size_t) destForExtOut (v, 1)], r, n);
        if (auto* bridge = extOutBridges[(size_t) v].load (std::memory_order_acquire))
            bridge->push (l, r, n);
    }
}

} // namespace diligence
