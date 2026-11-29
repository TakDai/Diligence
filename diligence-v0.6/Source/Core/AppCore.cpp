#include "AppCore.h"
#include "../Devices/DriverProbe.h"

namespace diligence
{

AppCore::AppCore()
    : profile (getTascamUS16x08Profile()),
      engine (params, matrix, profile),
      midi (params)
{
    for (auto& slot : extIns)
    {
        slot.capture = std::make_unique<AppCapture> (slot.bridge);
        slot.device = std::make_unique<ExternalDevice> (slot.bridge);
    }
    for (auto& slot : extOuts)
        slot.device = std::make_unique<ExternalDevice> (slot.bridge);

    if (obsShare.create())
        engine.setBusShare (obsShare.header());
}

AppCore::~AppCore()
{
    deviceManager.removeChangeListener (this);
    for (int a = 0; a < AudioEngine::numExtIns; ++a)
        stopExtIn (a);
    for (int v = 0; v < AudioEngine::numExtOuts; ++v)
        stopExtOut (v);
    deviceManager.removeMidiInputDeviceCallback ({}, &midi);
    deviceManager.removeAudioCallback (&engine);
    deviceManager.closeAudioDevice();
    engine.setBusShare (nullptr);
    obsShare.close();
}

juce::File AppCore::getDefaultSessionFile()
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
        .getChildFile ("Diligence").getChildFile ("session.json");
}

void AppCore::initialiseAudio()
{
    loadSession (getDefaultSessionFile());   // remplit pendingDeviceState si une session existe

    const auto err = deviceManager.initialise (profile.numInputs(), profile.numOutputs(),
                                               pendingDeviceState.get(), true);
    if (err.isNotEmpty())
        juce::Logger::writeToLog ("Audio init: " + err);

    if (pendingDeviceState == nullptr || ! isProfileDeviceActive())
        selectProfileDeviceIfAvailable();

    pendingDeviceState.reset();

    deviceManager.addAudioCallback (&engine);
    deviceManager.addMidiInputDeviceCallback ({}, &midi);   // {} = toutes les entrées activées
    deviceManager.addChangeListener (this);
    refreshMidiInputs();
    reconfigureBridges();
}

//==============================================================================
// Entrées / sorties externes (équivalent VB-Matrix)
//==============================================================================
void AppCore::reconfigureBridges()
{
    auto* dev = deviceManager.getCurrentAudioDevice();
    if (dev == nullptr)
        return;

    bridgedRate = dev->getCurrentSampleRate();
    bridgedBlock = dev->getCurrentBufferSizeSamples();

    // Premier lancement : VB-Cable est branché automatiquement sur la sortie externe 1.
    if (! externalConfigLoaded)
    {
        externalConfigLoaded = true;
        const auto cable = ExternalDevice::findDevice (deviceManager, false, "CABLE Input");
        if (cable.isNotEmpty() && extOuts[0].deviceName.isEmpty())
            extOuts[0].deviceName = cable;
    }

    for (int a = 0; a < AudioEngine::numExtIns; ++a)
        startExtIn (a);
    for (int v = 0; v < AudioEngine::numExtOuts; ++v)
        startExtOut (v);
}

void AppCore::setExtIn (int slot, ExtInKind kind, const juce::String& target)
{
    if (! juce::isPositiveAndBelow (slot, AudioEngine::numExtIns))
        return;
    stopExtIn (slot);
    extIns[(size_t) slot].kind = kind;
    extIns[(size_t) slot].target = kind == ExtInKind::None ? juce::String() : target;
    startExtIn (slot);
}

void AppCore::stopExtIn (int slot)
{
    auto& s = extIns[(size_t) slot];
    engine.setExtInBridge (slot, nullptr, {});   // le moteur lâche le pont avant qu'on y touche
    s.capture->stop();
    s.device->close();
}

bool AppCore::startExtIn (int slot)
{
    auto& s = extIns[(size_t) slot];
    stopExtIn (slot);
    if (s.kind == ExtInKind::None || s.target.isEmpty())
        return false;

    const double sr = bridgedRate > 0 ? bridgedRate : 48000.0;
    const int block = juce::jmax (bridgedBlock, 64);
    bool ok = false;

    if (s.kind == ExtInKind::App)
    {
        // Retrouve l'appli par son nom d'exécutable (le PID change à chaque lancement).
        for (auto& app : AppCapture::listAudioApps())
            if (app.name.equalsIgnoreCase (s.target))
            {
                // Paquets WASAPI ≈ 10 ms : ~40 ms de réserve pour absorber la gigue de Windows.
                s.bridge.prepare (sr, sr, AudioEngine::internalBlockSize, (int) (sr * 0.040) + block);
                ok = s.capture->start (app.pid, app.name, sr);
                break;
            }
    }
    else
    {
        ok = s.device->open (deviceManager, s.target, true, sr, block);
    }

    // Même en attente (appli fermée, périphérique débranché), la ligne de la matrice porte son nom.
    engine.setExtInBridge (slot, ok ? &s.bridge : nullptr, shortName (s.target));
    return ok;
}

void AppCore::retryPendingExternal()
{
    for (int a = 0; a < AudioEngine::numExtIns; ++a)
    {
        auto& s = extIns[(size_t) a];
        const bool running = s.kind == ExtInKind::App ? s.capture->isRunning() : s.device->isOpen();
        if (s.kind != ExtInKind::None && ! running)
            startExtIn (a);
    }
    for (int v = 0; v < AudioEngine::numExtOuts; ++v)
        if (extOuts[(size_t) v].deviceName.isNotEmpty() && ! extOuts[(size_t) v].device->isOpen())
            startExtOut (v);
}

juce::String AppCore::getExtInStatus (int slot) const
{
    const auto& s = extIns[(size_t) slot];
    if (s.kind == ExtInKind::None)
        return "Libre";
    if (s.kind == ExtInKind::App)
        return s.capture->isRunning() ? fr ("Capture en cours")
                                      : fr ("En attente : ") + (s.capture->getLastError().isNotEmpty() ? s.capture->getLastError()
                                                                                                         : fr ("appli non lancée"));
    return s.device->isOpen() ? fr ("Actif, ") + s.device->getStatus() : s.device->getStatus();
}

void AppCore::setExtOut (int slot, const juce::String& deviceName)
{
    if (! juce::isPositiveAndBelow (slot, AudioEngine::numExtOuts))
        return;
    stopExtOut (slot);
    extOuts[(size_t) slot].deviceName = deviceName;
    startExtOut (slot);
}

//==============================================================================
bool AppCore::isSourceSentToOutputPair (int srcL, int srcR, int pair) const
{
    return pair * 2 + 1 < engine.getNumOutputs()
        && matrix.isConnected (srcL, engine.destForOutput (pair * 2)) && matrix.isConnected (srcR, engine.destForOutput (pair * 2 + 1));
}

void AppCore::setSourceSentToOutputPair (int srcL, int srcR, int pair, bool on)
{
    if (pair * 2 + 1 >= engine.getNumOutputs())
        return;
    matrix.setGain (srcL, engine.destForOutput (pair * 2), on ? 1.0f : 0.0f);
    matrix.setGain (srcR, engine.destForOutput (pair * 2 + 1), on ? 1.0f : 0.0f);
}

int AppCore::extOutSlotFor (const juce::String& deviceName) const
{
    for (int v = 0; v < AudioEngine::numExtOuts; ++v)
        if (deviceName.isNotEmpty() && extOuts[(size_t) v].deviceName == deviceName)
            return v;
    return -1;
}

int AppCore::firstFreeExtIn() const
{
    for (int a = 0; a < AudioEngine::numExtIns; ++a)
        if (extIns[(size_t) a].kind == ExtInKind::None)
            return a;
    return -1;
}

bool AppCore::isSourceSentToDevice (int srcL, int srcR, const juce::String& deviceName) const
{
    const int v = extOutSlotFor (deviceName);
    return v >= 0 && matrix.isConnected (srcL, engine.destForExtOut (v, 0)) && matrix.isConnected (srcR, engine.destForExtOut (v, 1));
}

juce::String AppCore::setSourceSentToDevice (int srcL, int srcR, const juce::String& deviceName, bool on)
{
    int slot = extOutSlotFor (deviceName);

    if (! on)
    {
        if (slot < 0)
            return {};
        matrix.setGain (srcL, engine.destForExtOut (slot, 0), 0.0f);
        matrix.setGain (srcR, engine.destForExtOut (slot, 1), 0.0f);

        bool used = false;   // plus rien ne va vers ce périphérique : on libère la sortie externe
        for (int src = 0; src < engine.getNumSources() && ! used; ++src)
            used = matrix.isConnected (src, engine.destForExtOut (slot, 0)) || matrix.isConnected (src, engine.destForExtOut (slot, 1));
        if (! used)
            setExtOut (slot, {});
        return {};
    }

    if (slot < 0)
    {
        for (int v = 0; v < AudioEngine::numExtOuts && slot < 0; ++v)
            if (extOuts[(size_t) v].deviceName.isEmpty())
                slot = v;
        if (slot < 0)
            return fr ("Les 8 sorties Windows sont déjà prises : libérez-en une (vue Grille, colonnes WINDOWS).");
        setExtOut (slot, deviceName);
    }

    matrix.setGain (srcL, engine.destForExtOut (slot, 0), 1.0f);
    matrix.setGain (srcR, engine.destForExtOut (slot, 1), 1.0f);
    return {};
}

bool AppCore::isBusSentToOutputPair (int bus, int pair) const
{
    return isSourceSentToOutputPair (engine.sourceForBus (bus, 0), engine.sourceForBus (bus, 1), pair);
}

void AppCore::setBusSentToOutputPair (int bus, int pair, bool on)
{
    setSourceSentToOutputPair (engine.sourceForBus (bus, 0), engine.sourceForBus (bus, 1), pair, on);
}

bool AppCore::isBusSentToDevice (int bus, const juce::String& deviceName) const
{
    return isSourceSentToDevice (engine.sourceForBus (bus, 0), engine.sourceForBus (bus, 1), deviceName);
}

juce::String AppCore::setBusSentToDevice (int bus, const juce::String& deviceName, bool on)
{
    return setSourceSentToDevice (engine.sourceForBus (bus, 0), engine.sourceForBus (bus, 1), deviceName, on);
}

juce::String AppCore::describeBusSends (int bus) const
{
    juce::StringArray parts;
    for (int p = 0; p * 2 + 1 < engine.getNumOutputs(); ++p)
        if (isBusSentToOutputPair (bus, p))
            parts.add ("Out " + juce::String (p * 2 + 1) + "-" + juce::String (p * 2 + 2));
    for (int v = 0; v < AudioEngine::numExtOuts; ++v)
        if (extOuts[(size_t) v].deviceName.isNotEmpty() && isBusSentToDevice (bus, extOuts[(size_t) v].deviceName))
            parts.addIfNotAlreadyThere (shortName (extOuts[(size_t) v].deviceName));
    return parts.joinIntoString (", ");
}

bool AppCore::isVirtualDevice (const juce::String& n)
{
    for (auto* k : { "VB-Audio", "CABLE", "VAIO", "Voicemeeter", "VBMatrix", "VB-Matrix", "Virtual" })
        if (n.containsIgnoreCase (k))
            return true;
    return false;
}

juce::String AppCore::micForVirtualOutput (const juce::String& n)
{
    const auto shortN = shortName (n);
    if (shortN.containsIgnoreCase ("CABLE") && shortN.containsIgnoreCase ("Input"))
        return shortN.replace ("Input", "Output");
    if (shortN.startsWithIgnoreCase ("VBMatrix In "))
        return "VBMatrix Out " + shortN.fromFirstOccurrenceOf ("VBMatrix In ", false, true);
    return {};
}

void AppCore::stopExtOut (int slot)
{
    engine.setExtOutBridge (slot, nullptr, {});
    extOuts[(size_t) slot].device->close();
}

bool AppCore::startExtOut (int slot)
{
    auto& s = extOuts[(size_t) slot];
    stopExtOut (slot);
    if (s.deviceName.isEmpty())
        return false;

    const bool ok = s.device->open (deviceManager, s.deviceName, false,
                                    bridgedRate > 0 ? bridgedRate : 48000.0, juce::jmax (bridgedBlock, 64));
    engine.setExtOutBridge (slot, ok ? &s.bridge : nullptr, shortName (s.deviceName));
    return ok;
}

juce::String AppCore::getExtOutStatus (int slot) const
{
    const auto& s = extOuts[(size_t) slot];
    if (s.deviceName.isEmpty())
        return "Libre";
    return s.device->isOpen() ? fr ("Actif, ") + s.device->getStatus() : s.device->getStatus();
}

juce::String AppCore::shortName (const juce::String& deviceName)
{
    // "CABLE Input (VB-Audio Virtual Cable)" -> "CABLE Input" ; "Haut-parleurs (Realtek(R) Audio)" -> "Haut-parleurs"
    auto n = deviceName.upToFirstOccurrenceOf (" (", false, false).trim();
    if (n.isEmpty()) n = deviceName;
    return n.length() > 22 ? n.substring (0, 21) + juce::String (juce::CharPointer_UTF8 ("\xe2\x80\xa6")) : n;
}

void AppCore::selectProfileDeviceIfAvailable()
{
    // 1) Préférer le type "ASIO" (Windows) — c'est lui qui donne la latence la plus basse.
    for (auto* type : deviceManager.getAvailableDeviceTypes())
    {
        if (type->getTypeName() != "ASIO")
            continue;

        type->scanForDevices();
        for (auto& name : type->getDeviceNames())
        {
            if (! profile.matchesDeviceName (name))
                continue;

            deviceManager.setCurrentAudioDeviceType ("ASIO", true);
            auto setup = deviceManager.getAudioDeviceSetup();
            setup.inputDeviceName = name;
            setup.outputDeviceName = name;
            setup.useDefaultInputChannels = true;
            setup.useDefaultOutputChannels = true;
            setup.inputChannels.setRange (0, profile.numInputs(), true);
            setup.outputChannels.setRange (0, profile.numOutputs(), true);
            setup.sampleRate = 48000.0;
            setup.bufferSize = 128;   // en ASIO, la taille réelle est imposée par le panneau TASCAM

            const auto err = deviceManager.setAudioDeviceSetup (setup, true);
            if (err.isEmpty())
                return;
            DBG ("Ouverture " << name << " : " << err);
        }
    }
}

bool AppCore::isProfileDeviceActive() const
{
    if (auto* dev = deviceManager.getCurrentAudioDevice())
        return profile.matchesDeviceName (dev->getName());
    return false;
}

void AppCore::refreshMidiInputs()
{
    for (auto& info : juce::MidiInput::getAvailableDevices())
    {
        if (! deviceManager.isMidiInputDeviceEnabled (info.identifier))
            deviceManager.setMidiInputDeviceEnabled (info.identifier, true);
        openedMidiInputs.addIfNotAlreadyThere (info.name);
    }
}

void AppCore::changeListenerCallback (juce::ChangeBroadcaster*)
{
    if (auto* dev = deviceManager.getCurrentAudioDevice())
        if (! juce::approximatelyEqual (dev->getCurrentSampleRate(), bridgedRate) || dev->getCurrentBufferSizeSamples() != bridgedBlock)
            reconfigureBridges();

    // Le périphérique a changé (débranché, nouveau réglage…) : rien à faire,
    // le moteur se reconfigure dans audioDeviceAboutToStart().
}

juce::String AppCore::getStatusText() const
{
    auto* dev = deviceManager.getCurrentAudioDevice();
    if (dev == nullptr)
        return fr ("Aucun périphérique audio");

    const double sr = dev->getCurrentSampleRate();
    const int bs = dev->getCurrentBufferSizeSamples();
    const double latencyMs = sr > 0 ? 1000.0 * (dev->getInputLatencyInSamples() + dev->getOutputLatencyInSamples() + bs) / sr : 0.0;

    juce::String s;
    s << deviceManager.getCurrentAudioDeviceType() << " | " << dev->getName()
      << " | " << juce::String (sr / 1000.0, 1) << " kHz | " << bs << fr (" éch.")
      << fr (" | latence ≈ ") << juce::String (latencyMs, 1) << " ms"
      << " | CPU " << juce::String (deviceManager.getCpuUsage() * 100.0, 1) << " %";
    if (! isProfileDeviceActive())
        s << " | (" << profile.displayName << fr (" non détectée)");
    return s;
}

//==============================================================================
void AppCore::saveSession (const juce::File& file) const
{
    auto* root = new juce::DynamicObject();
    root->setProperty ("format", "diligence-session");
    root->setProperty ("version", 4);
    root->setProperty ("profile", profile.id);
    root->setProperty ("params", params.toVar());
    root->setProperty ("matrix", matrix.toVar());
    root->setProperty ("midi", midi.toVar());

    juce::Array<juce::var> buses;
    for (auto& n : engine.getBusNames())
        buses.add (n);
    root->setProperty ("busNames", buses);

    juce::Array<juce::var> ins, outs;
    for (auto& slot : extIns)
    {
        auto* o = new juce::DynamicObject();
        o->setProperty ("kind", (int) slot.kind);
        o->setProperty ("target", slot.target);
        ins.add (juce::var (o));
    }
    for (auto& slot : extOuts)
        outs.add (slot.deviceName);
    root->setProperty ("extIns", ins);
    root->setProperty ("extOuts", outs);

    juce::Array<juce::var> hs, hb;
    for (int ch = 0; ch < engine.getNumChannels(); ++ch)
        if (hiddenStrips[(size_t) ch]) hs.add (ch);
    for (int b = 0; b < AudioEngine::numBuses; ++b)
        if (hiddenBuses[(size_t) b]) hb.add (b);
    root->setProperty ("hiddenStrips", hs);
    root->setProperty ("hiddenBuses", hb);
    root->setProperty ("infoView", infoView);

    if (auto xml = deviceManager.createStateXml())
        root->setProperty ("audioDevice", xml->toString());

    file.getParentDirectory().createDirectory();
    file.replaceWithText (juce::JSON::toString (juce::var (root)));
}

bool AppCore::loadSession (const juce::File& file)
{
    if (! file.existsAsFile())
        return false;

    const auto v = juce::JSON::parse (file);
    if (v["format"].toString() != "diligence-session")
        return false;

    // v1 : matrice sans bus (indices différents) -> on garde le reste, routage par défaut
    const bool matrixCompatible = (int) v["version"] >= 4;   // v4 : 8 bus, 8 entrées/sorties externes

    params.fromVar (v["params"]);
    if (matrixCompatible)
        matrix.fromVar (v["matrix"]);
    midi.fromVar (v["midi"]);

    if (auto* buses = v["busNames"].getArray())
        for (int b = 0; b < juce::jmin (buses->size(), AudioEngine::numBuses); ++b)
            engine.setBusName (b, (*buses)[b].toString());

    // Entrées / sorties externes : relancées par reconfigureBridges()
    if (auto* ins = v["extIns"].getArray())
        for (int a = 0; a < juce::jmin (ins->size(), AudioEngine::numExtIns); ++a)
        {
            extIns[(size_t) a].kind = (ExtInKind) juce::jlimit (0, 2, (int) (*ins)[a]["kind"]);
            extIns[(size_t) a].target = (*ins)[a]["target"].toString();
        }
    if (auto* outs = v["extOuts"].getArray())
        for (int o = 0; o < juce::jmin (outs->size(), AudioEngine::numExtOuts); ++o)
            extOuts[(size_t) o].deviceName = (*outs)[o].toString();
    externalConfigLoaded = v.hasProperty ("extOuts");

    infoView = (bool) v.getProperty ("infoView", false);
    hiddenStrips.fill (false);
    hiddenBuses.fill (false);
    if (auto* hs = v["hiddenStrips"].getArray())
        for (auto& ch : *hs)
            setStripHidden ((int) ch, true);
    if (auto* hb = v["hiddenBuses"].getArray())
        for (auto& b : *hb)
            setBusHidden ((int) b, true);
    ++layoutSerial;

    if (v.hasProperty ("audioDevice"))
        pendingDeviceState = juce::parseXML (v["audioDevice"].toString());

    return true;
}

} // namespace diligence

namespace diligence
{

//==============================================================================
// Réglages de l'interface (fréquence, buffer) directement dans Diligence
//==============================================================================
juce::Array<int> AppCore::getAvailableBufferSizes() const
{
    if (auto* dev = deviceManager.getCurrentAudioDevice())
        return dev->getAvailableBufferSizes();
    return {};
}

juce::Array<double> AppCore::getAvailableSampleRates() const
{
    juce::Array<double> rates;
    if (auto* dev = deviceManager.getCurrentAudioDevice())
        for (auto r : dev->getAvailableSampleRates())
            if (! isProfileDeviceActive() || profile.supportedSampleRates.isEmpty() || profile.supportedSampleRates.contains (r))
                rates.add (r);
    return rates;
}

bool AppCore::isBufferSizeLockedByDriver() const
{
    return getAvailableBufferSizes().size() <= 1;
}

juce::String AppCore::setBufferSize (int samples)
{
    if (deviceManager.getCurrentAudioDevice() == nullptr)
        return fr ("Aucune interface ouverte");
    auto setup = deviceManager.getAudioDeviceSetup();
    setup.bufferSize = samples;
    auto err = deviceManager.setAudioDeviceSetup (setup, true);
    if (err.isEmpty())
        if (auto* dev = deviceManager.getCurrentAudioDevice(); dev != nullptr && dev->getCurrentBufferSizeSamples() != samples)
            err = fr ("Le pilote a gardé ") + juce::String (dev->getCurrentBufferSizeSamples())
                + fr (" échantillons : changez la taille dans le panneau du pilote.");
    return err;
}

juce::String AppCore::setSampleRate (double rate)
{
    if (deviceManager.getCurrentAudioDevice() == nullptr)
        return fr ("Aucune interface ouverte");
    auto setup = deviceManager.getAudioDeviceSetup();
    setup.sampleRate = rate;
    return deviceManager.setAudioDeviceSetup (setup, true);
}

bool AppCore::hasDriverPanel() const
{
    auto* dev = deviceManager.getCurrentAudioDevice();
    return dev != nullptr && dev->hasControlPanel();
}

void AppCore::showDriverPanel()
{
    // Ouvre le panneau du pilote ASIO. Quand on y change le buffer, le pilote prévient
    // l'application (kAsioResetRequest) et JUCE rouvre l'interface avec la nouvelle taille.
    if (auto* dev = deviceManager.getCurrentAudioDevice(); dev != nullptr && dev->hasControlPanel())
        dev->showControlPanel();
}

juce::String AppCore::runDriverDiagnostic()
{
    auto hints = profile.asioNameHints;
    hints.addArray ({ "TASCAM", "US-16x08", "US16x08", "tusbaudio", "TEAC" });
    hints.removeDuplicates (true);
    const auto report = DriverProbe::buildReport (deviceManager.getCurrentAudioDevice(), deviceManager.getCurrentAudioDeviceType(), hints);
    getDefaultSessionFile().getSiblingFile ("diagnostic-pilote.txt").replaceWithText (report);
    return report;
}

} // namespace diligence
