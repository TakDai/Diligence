#include "AudioEngine.h"

namespace diligence
{

AudioEngine::AudioEngine (ParameterStore& store, RoutingMatrix& m, const DeviceProfile& prof)
    : masterFader  (store.add ("master.fader",  "Master Fader",         faderRange(),  0.0f, ParamKind::Continuous, "dB")),
      masterMute   (store.add ("master.mute",   "Master Mute",          toggleRange(), 0.0f, ParamKind::Toggle)),
      monitorGain  (store.add ("monitor.gain",  "Monitor Gain",         faderRange(),  0.0f, ParamKind::Continuous, "dB")),
      monitorMute  (store.add ("monitor.mute",  "Monitor Mute",         toggleRange(), 0.0f, ParamKind::Toggle)),
      monitorDim   (store.add ("monitor.dim",   "Monitor Dim (-15 dB)", toggleRange(), 0.0f, ParamKind::Toggle)),
      monitorPreFx (store.add ("monitor.preFx", "Monitor Pre-FX",       toggleRange(), 1.0f, ParamKind::Toggle)),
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
    stripRightBuffer.setSize (maxChannels, internalBlockSize);
    stripFxBuffer.setSize (maxChannels, internalBlockSize);
    stripFxRightBuffer.setSize (maxChannels, internalBlockSize);
    stripFxMonoBuffer.setSize (maxChannels, internalBlockSize);
    stripDryBuffer.setSize (maxChannels, internalBlockSize);
    busDryBuffer.setSize (numBuses * 2, internalBlockSize);
    monoBuffer.setSize (RoutingMatrix::maxSources, internalBlockSize);
    monoDryBuffer.setSize (RoutingMatrix::maxSources, internalBlockSize);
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

bool AudioEngine::waitForAudioThread (int timeoutMs) const
{
    // Le pointeur vient d'être remplacé : seul un callback DÉJÀ en cours peut encore lire l'ancien.
    const auto seq = callbackSeq.load();
    if ((seq & 1u) == 0)
        return true;   // aucun callback en cours : le prochain lira la nouvelle valeur

    const auto deadline = juce::Time::getMillisecondCounter() + (juce::uint32) timeoutMs;
    while (callbackSeq.load() == seq)
    {
        if (juce::Time::getMillisecondCounter() >= deadline)
        {
            juce::Logger::writeToLog ("Moteur audio : un callback est bloqué depuis plus de " + juce::String (timeoutMs) + " ms");
            return false;
        }
        juce::Thread::sleep (1);
    }
    return true;
}

void AudioEngine::releaseRetiredRacks()
{
    const auto seq = callbackSeq.load();
    retiredRacks.erase (std::remove_if (retiredRacks.begin(), retiredRacks.end(),
                                        [seq] (const auto& r) { return seq != r.first; }),
                        retiredRacks.end());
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
    {
        rack->units = std::move (units);
        for (auto& u : rack->units)
            rack->hasPlugin = rack->hasPlugin || u->getKind() == FxUnit::Kind::Plugin;
    }
    racks[(size_t) target].store (rack.get());
    auto old = std::move (rackOwners[(size_t) target]);
    rackOwners[(size_t) target] = std::move (rack);

    // L'ancienne chaîne est libérée hors du fil audio, et jamais pendant qu'un callback la lit (#4) :
    // si le callback en cours est bloqué (plugin lent), elle attend dans retiredRacks.
    if (old != nullptr)
    {
        if (waitForAudioThread (200))
            old.reset();
        else
            retiredRacks.emplace_back (callbackSeq.load(), std::move (old));
    }
    releaseRetiredRacks();
}

float AudioEngine::takeDestinationPeak (int dst) noexcept
{
    return juce::isPositiveAndBelow (dst, RoutingMatrix::maxDestinations) ? destPeak[(size_t) dst].exchange (0.0f) : 0.0f;
}

void AudioEngine::snapshotPeaks() noexcept
{
    for (size_t i = 0; i < snapMasterPeak.size(); ++i)
        snapMasterPeak[i] = masterPeak[i].exchange (0.0f, std::memory_order_relaxed);
    for (size_t i = 0; i < snapBusPeak.size(); ++i)
        snapBusPeak[i] = busPeak[i].exchange (0.0f, std::memory_order_relaxed);
    for (size_t i = 0; i < snapDestPeak.size(); ++i)
        snapDestPeak[i] = destPeak[i].exchange (0.0f, std::memory_order_relaxed);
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
    callbackSeq.fetch_add (1);   // impair : callback en cours (voir waitForAudioThread)

    for (int i = 0; i < numOut; ++i)
        if (out[i] != nullptr)
            juce::FloatVectorOperations::clear (out[i], numSamples);

    // Découpe en blocs internes si l'hôte envoie plus que prévu (ne devrait pas arriver en ASIO).
    for (int offset = 0; offset < numSamples; offset += internalBlockSize)
        processChunk (in, numIn, out, numOut, offset, juce::jmin (internalBlockSize, numSamples - offset));

    callbackSeq.fetch_add (1);   // pair : plus aucun pointeur lu par ce callback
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
        if (auto* bridge = extInBridges[(size_t) a].load())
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

    // 2b) chaînes d'effets : une paire liée passe en stéréo dans la chaîne de la voie impaire (1, 3…) ; une voie mono
    //     avec un plugin passe aussi en stéréo (sa sortie droite est gardée : réverbe, élargisseur…). Avant la chaîne,
    //     on garde une copie « sans effets » pour les envois réglés ainsi.
    std::array<const float*, RoutingMatrix::maxSources> drySources {}, wetRight {};
    std::array<bool, (size_t) maxChannels> wide {}, hasDry {};
    for (int ch = 0; ch < numStrips; ++ch)
    {
        if (isFollower (ch))
            continue;
        auto* rack = racks[(size_t) ch].load();
        if (rack == nullptr)
            continue;
        const bool leader = isLeader (ch);
        for (int k = 0; k < (leader ? 2 : 1); ++k)
        {
            juce::FloatVectorOperations::copy (stripDryBuffer.getWritePointer (ch + k), stripBuffer.getReadPointer (ch + k), n);
            hasDry[(size_t) (ch + k)] = true;
        }
        const bool fxMono = channelParams[(size_t) ch].fxMono->isOn();   // effets en mono : G et D mélangés
        if (leader)
        {
            float* chans[2] = { stripBuffer.getWritePointer (ch), stripBuffer.getWritePointer (ch + 1) };
            rack->process (chans, 2, n);
            if (fxMono)
            {
                juce::FloatVectorOperations::add (chans[0], chans[1], n);
                juce::FloatVectorOperations::multiply (chans[0], 0.5f, n);
                juce::FloatVectorOperations::copy (chans[1], chans[0], n);
            }
        }
        else if (rack->hasPlugin)
        {
            juce::FloatVectorOperations::copy (stripRightBuffer.getWritePointer (ch), stripBuffer.getReadPointer (ch), n);
            float* chans[2] = { stripBuffer.getWritePointer (ch), stripRightBuffer.getWritePointer (ch) };
            rack->process (chans, 2, n);
            if (fxMono)   // la voie reste mono : (G+D)/2 de la sortie des effets
            {
                juce::FloatVectorOperations::add (chans[0], chans[1], n);
                juce::FloatVectorOperations::multiply (chans[0], 0.5f, n);
            }
            else
                wide[(size_t) ch] = true;
        }
        else
        {
            float* chans[2] = { stripBuffer.getWritePointer (ch), nullptr };
            rack->process (chans, 1, n);
        }
    }

    // sommes mono (G+D)/2 des sources stéréo, pour les envois réglés en mono
    std::array<const float*, RoutingMatrix::maxSources> monoWet {}, monoDry {};
    auto makeMono = [&] (int srcL, const float* l, const float* r, bool dry)
    {
        if (l == nullptr || r == nullptr)
            return;
        auto& buf = dry ? monoDryBuffer : monoBuffer;
        float* m = buf.getWritePointer (srcL);
        juce::FloatVectorOperations::copy (m, l, n);
        juce::FloatVectorOperations::add (m, r, n);
        juce::FloatVectorOperations::multiply (m, 0.5f, n);
        auto& arr = dry ? monoDry : monoWet;
        arr[(size_t) srcL] = m;
        arr[(size_t) srcL + 1] = m;   // le côté droit d'une paire prend la même somme
    };
    for (int a = 0; a < numExtIns; ++a)
        makeMono (sourceForExtIn (a, 0), sources[(size_t) sourceForExtIn (a, 0)], sources[(size_t) sourceForExtIn (a, 1)], false);

    // 2b bis) son de chaque voie après ses effets, avant fader / mute : une entrée brute (IN n) peut le prendre
    //         à la place du son brut (« avec les effets de la voie », pour appliquer un effet directement dans le patch)
    std::array<const float*, RoutingMatrix::maxSources> fxSources {}, fxRight {}, fxMono {};
    for (int ch = 0; ch < numStrips; ++ch)
    {
        const auto src = (size_t) sourceForInput (ch);
        float* l = stripFxBuffer.getWritePointer (ch);
        juce::FloatVectorOperations::copy (l, stripBuffer.getReadPointer (ch), n);
        fxSources[src] = l;
        if (wide[(size_t) ch])
        {
            float* r = stripFxRightBuffer.getWritePointer (ch);
            float* m = stripFxMonoBuffer.getWritePointer (ch);
            juce::FloatVectorOperations::copy (r, stripRightBuffer.getReadPointer (ch), n);
            juce::FloatVectorOperations::add (m, l, r, n);
            juce::FloatVectorOperations::multiply (m, 0.5f, n);
            fxRight[src] = r;
            fxMono[src] = m;
        }
    }

    // 2c) mute / fader (la même rampe sur le côté droit et sur la copie sans effets)
    for (int ch = 0; ch < numStrips; ++ch)
    {
        const auto& p = channelParams[(size_t) (isFollower (ch) ? ch - 1 : ch)];
        const bool soloMuted = anySolo && ! p.solo->isOn();
        float* bufs[3] = { stripBuffer.getWritePointer (ch),
                           wide[(size_t) ch] ? stripRightBuffer.getWritePointer (ch) : nullptr,
                           hasDry[(size_t) ch] ? stripDryBuffer.getWritePointer (ch) : nullptr };
        strips[(size_t) ch].processPost (bufs, 3, n, p, soloMuted);
        sources[(size_t) sourceForStrip (ch)] = bufs[0];
        drySources[(size_t) sourceForStrip (ch)] = bufs[2];
        wetRight[(size_t) sourceForStrip (ch)] = bufs[1];
    }
    for (int ch = 0; ch < numStrips; ++ch)
        if (wide[(size_t) ch])   // voie mono rendue stéréo par un plugin : sa somme mono (une seule source, pas de paire)
        {
            float* m = monoBuffer.getWritePointer (sourceForStrip (ch));
            juce::FloatVectorOperations::copy (m, stripBuffer.getReadPointer (ch), n);
            juce::FloatVectorOperations::add (m, stripRightBuffer.getReadPointer (ch), n);
            juce::FloatVectorOperations::multiply (m, 0.5f, n);
            monoWet[(size_t) sourceForStrip (ch)] = m;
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
        const float* sR = wide[(size_t) ch] ? stripRightBuffer.getReadPointer (ch) : s;   // voie mono rendue stéréo : pan = balance
        if (gl > 0.0f) juce::FloatVectorOperations::addWithMultiply (mL, s, gl, n);
        if (gr > 0.0f) juce::FloatVectorOperations::addWithMultiply (mR, sR, gr, n);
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
    makeMono (sourceForMaster (0), mL, mR, false);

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
    RoutingMatrix::Variants variants;
    variants.dry = drySources.data();
    variants.wetR = wetRight.data();
    variants.monoWet = monoWet.data();
    variants.monoDry = monoDry.data();
    variants.fx = fxSources.data();
    variants.fxR = fxRight.data();
    variants.monoFx = fxMono.data();
    matrix.process (sources.data(), numSrc, dests.data(), numBuses * 2, n, variants);

    // 5) Groupe → groupe : seuls les bus utilisés (signal entrant, lien bus→bus ou chaîne FX) sont traités,
    //    dans l'ordre topologique ; une boucle est simplement coupée. Coût CPU = O(bus actifs), quasi nul pour les bus libres.
    std::array<bool, (size_t) numBuses> busActive {};
    auto feeds = [this] (int a, int b)
    {
        for (int sa = 0; sa < 2; ++sa)
            for (int sb = 0; sb < 2; ++sb)
                if (matrix.getGain (sourceForBus (a, sa), destForBus (b, sb)) > 0.0f)
                    return true;
        return false;
    };
    int activeCount = 0;
    for (int b = 0; b < numBuses; ++b)
    {
        bool used = racks[(size_t) fxTargetForBus (b)].load() != nullptr;
        if (! used)
        {
            const auto rL = juce::FloatVectorOperations::findMinAndMax (busBuffer.getReadPointer (b * 2), n);
            const auto rR = juce::FloatVectorOperations::findMinAndMax (busBuffer.getReadPointer (b * 2 + 1), n);
            used = rL.getStart() != 0.0f || rL.getEnd() != 0.0f || rR.getStart() != 0.0f || rR.getEnd() != 0.0f;
        }
        busActive[(size_t) b] = used;
    }
    // Propager busActive le long des liens bus -> bus actifs
    bool propagated = true;
    while (propagated)
    {
        propagated = false;
        for (int a = 0; a < numBuses; ++a)
            if (busActive[(size_t) a])
                for (int b = 0; b < numBuses; ++b)
                    if (! busActive[(size_t) b] && a != b && feeds (a, b))
                    {
                        busActive[(size_t) b] = true;
                        propagated = true;
                    }
    }

    std::array<int, (size_t) numBuses> order {};
    {
        std::array<bool, (size_t) numBuses> done {};
        for (int b = 0; b < numBuses; ++b)
            if (! busActive[(size_t) b])
                done[(size_t) b] = true;
            else
                ++activeCount;

        for (int k = 0; k < activeCount; ++k)
        {
            int pick = -1;
            for (int b = 0; b < numBuses && pick < 0; ++b)
            {
                if (done[(size_t) b]) continue;
                bool ready = true;
                for (int a = 0; a < numBuses && ready; ++a)
                    ready = a == b || done[(size_t) a] || ! feeds (a, b);
                if (ready) pick = b;
            }
            if (pick < 0)   // boucle : on prend le premier restant
                for (int b = 0; b < numBuses && pick < 0; ++b)
                    if (! done[(size_t) b]) pick = b;
            done[(size_t) pick] = true;
            order[(size_t) k] = pick;
        }
    }

    std::array<bool, (size_t) numBuses> busReady {};
    for (int oi = 0; oi < activeCount; ++oi)
    {
        const int b = order[(size_t) oi];
        // ce qui vient des groupes déjà traités
        for (int a = 0; a < numBuses; ++a)
            if (busReady[(size_t) a])
                for (int sa = 0; sa < 2; ++sa)
                    for (int sb = 0; sb < 2; ++sb)
                        if (const float g = matrix.getGain (sourceForBus (a, sa), destForBus (b, sb)); g > 0.0f)
                        {
                            const int src = sourceForBus (a, sa), dst = destForBus (b, sb);
                            const bool dry = drySources[(size_t) src] != nullptr && matrix.isDry (src, dst);
                            const float* from = dry ? drySources[(size_t) src] : busBuffer.getReadPointer (a * 2 + sa);
                            if (matrix.isMono (src, dst))
                                if (const auto* m = (dry ? monoDry : monoWet)[(size_t) src])
                                    from = m;
                            juce::FloatVectorOperations::addWithMultiply (busBuffer.getWritePointer (b * 2 + sb), from, g, n);
                        }

        const auto* busRack = racks[(size_t) fxTargetForBus (b)].load();
        if (busRack != nullptr)
        {
            for (int side = 0; side < 2; ++side)   // copie sans effets du groupe (pour les envois réglés ainsi)
                juce::FloatVectorOperations::copy (busDryBuffer.getWritePointer (b * 2 + side), busBuffer.getReadPointer (b * 2 + side), n);
            float* chans[2] = { busBuffer.getWritePointer (b * 2), busBuffer.getWritePointer (b * 2 + 1) };
            busRack->process (chans, 2, n);
            if (busFxParams[(size_t) b].fxMono->isOn())   // effets du groupe en mono
            {
                juce::FloatVectorOperations::add (chans[0], chans[1], n);
                juce::FloatVectorOperations::multiply (chans[0], 0.5f, n);
                juce::FloatVectorOperations::copy (chans[1], chans[0], n);
            }
        }

        const auto& f = *busFader[(size_t) b];
        const float busTarget = busMute[(size_t) b]->isOn() || f.get() <= -95.9f ? 0.0f : juce::Decibels::decibelsToGain (f.get());
        const float start = busGainSmoothed[(size_t) b];
        busGainSmoothed[(size_t) b] = busTarget;

        for (int side = 0; side < 2; ++side)
        {
            float* d = busBuffer.getWritePointer (b * 2 + side);
            storePeak (destPeak[(size_t) destForBus (b, side)], d, n);   // niveau entrant (pré-fader)

            float* dryCopy = busRack != nullptr ? busDryBuffer.getWritePointer (b * 2 + side) : nullptr;
            for (float* buf : { d, dryCopy })
            {
                if (buf == nullptr)
                    continue;
                if (std::abs (busTarget - start) < 1.0e-6f)
                    juce::FloatVectorOperations::multiply (buf, busTarget, n);
                else
                    for (int i = 0; i < n; ++i)
                        buf[i] *= start + (busTarget - start) * (float) (i + 1) / (float) n;
            }
            drySources[(size_t) sourceForBus (b, side)] = dryCopy;

            storePeak (busPeak[(size_t) (b * 2 + side)], d, n);          // niveau sortant (post-fader)
            sources[(size_t) sourceForBus (b, side)] = d;
            dests[(size_t) destForBus (b, side)] = nullptr;
        }
        makeMono (sourceForBus (b, 0), sources[(size_t) sourceForBus (b, 0)], sources[(size_t) sourceForBus (b, 1)], false);
        makeMono (sourceForBus (b, 0), drySources[(size_t) sourceForBus (b, 0)], drySources[(size_t) sourceForBus (b, 1)], true);
        busReady[(size_t) b] = true;
    }

    // 5 bis) Publication sélective des groupes choisis pour le plugin OBS (mémoire partagée, sans verrou)
    if (auto* h = busShare.load())
    {
        for (int b = 0; b < numBuses && b < (int) busshare::maxBuses; ++b)
        {
            if (busSendToObs[(size_t) b].load (std::memory_order_relaxed))
                busshare::write (h, (uint32_t) b, busBuffer.getReadPointer (b * 2), busBuffer.getReadPointer (b * 2 + 1), n);
            else
                h->buses[b].active.store (0u, std::memory_order_relaxed);
        }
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

    matrix.process (sources.data(), numSrc, dests.data(), destForOutput (no), n, variants);

    // 6 bis) Retour casque très basse latence (Direct Monitor) :
    //        somme directement les entrées marquées MON sur la paire de sorties ASIO choisie,
    //        avec volume individuel par voie (chXX.monitor.level) + volume global / DIM / MUTE,
    //        sans buffer intermédiaire ni latence de plugins en mode Pré-FX.
    const int monPair = monitorOutputPair.load (std::memory_order_relaxed);
    const float monGlobal = monitorMute.isOn() ? 0.0f
                          : (monitorGain.get() <= -95.9f ? 0.0f
                             : juce::Decibels::decibelsToGain (monitorGain.get()) * (monitorDim.isOn() ? 0.1778279f : 1.0f));
    if (monPair >= 0 && monPair * 2 + 1 < no)
    {
        float* monOutL = dests[(size_t) destForOutput (monPair * 2)];
        float* monOutR = dests[(size_t) destForOutput (monPair * 2 + 1)];
        const bool preFx = monitorPreFx.isOn();
        for (int ch = 0; ch < numStrips; ++ch)
        {
            const auto& p = channelParams[(size_t) ch];
            float chTarget = 0.0f;
            if (p.monitor != nullptr && p.monitor->isOn() && monGlobal > 0.0f)
            {
                const float chDb = p.monitorLevel != nullptr ? p.monitorLevel->get() : 0.0f;
                const float chGain = chDb <= -95.9f ? 0.0f : juce::Decibels::decibelsToGain (chDb);
                chTarget = monGlobal * chGain;
            }
            const float chStart = monitorStripGainSmoothed[(size_t) ch];
            monitorStripGainSmoothed[(size_t) ch] = chTarget;
            if (chTarget <= 0.0f && chStart <= 0.0f)
                continue;

            const float* srcL = preFx ? sources[(size_t) sourceForInput (ch)] : sources[(size_t) sourceForStrip (ch)];
            const float* srcR = preFx ? srcL : (wetRight[(size_t) sourceForStrip (ch)] != nullptr ? wetRight[(size_t) sourceForStrip (ch)] : srcL);
            if (srcL == nullptr)
                continue;

            if (std::abs (chTarget - chStart) < 1.0e-6f)
            {
                if (monOutL != nullptr) juce::FloatVectorOperations::addWithMultiply (monOutL, srcL, chTarget, n);
                if (monOutR != nullptr) juce::FloatVectorOperations::addWithMultiply (monOutR, srcR, chTarget, n);
            }
            else
            {
                const float step = (chTarget - chStart) / (float) n;
                float g = chStart;
                for (int i = 0; i < n; ++i)
                {
                    g += step;
                    if (monOutL != nullptr) monOutL[i] += srcL[i] * g;
                    if (monOutR != nullptr) monOutR[i] += srcR[i] * g;
                }
            }
        }
    }

    for (int o = 0; o < no; ++o)
        if (auto* d = dests[(size_t) destForOutput (o)])
            storePeak (destPeak[(size_t) destForOutput (o)], d, n);

    for (int v = 0; v < numExtOuts; ++v)
    {
        const float* l = extOutBuffer.getReadPointer (v * 2);
        const float* r = extOutBuffer.getReadPointer (v * 2 + 1);
        storePeak (destPeak[(size_t) destForExtOut (v, 0)], l, n);
        storePeak (destPeak[(size_t) destForExtOut (v, 1)], r, n);
        if (auto* bridge = extOutBridges[(size_t) v].load())
            bridge->push (l, r, n);
    }
}

} // namespace diligence
