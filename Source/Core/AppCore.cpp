#include "AppCore.h"
#include "AppInfo.h"
#include "SessionMigration.h"
#include <algorithm>
#include <cstdlib>
#include "Activity.h"
#include <thread>
#include "../Devices/DriverProbe.h"
#include "../Devices/ProfileRegistry.h"
#include "../Bridge/MatrixEngine.h"

namespace diligence
{

AppCore::AppCore()
    : activeProfile (makeStartupProfile (getDefaultSessionFile())),
      profile (activeProfile),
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

    for (int b = 8; b < AudioEngine::numBuses; ++b)
        hiddenBuses[(size_t) b] = true;

    vbModel.loadDefaults();

    if (obsShare.create())
        engine.setBusShare (obsShare.header());
    asioShare.createOrOpen (true);
    obsMegaDock = std::make_unique<ObsMegaDockServer> (engine, matrix);
    obsMegaDock->start();
}

AppCore::~AppCore()
{
    if (obsMegaDock != nullptr)
    {
        obsMegaDock->stop();
        obsMegaDock.reset();
    }
    alignState->core = nullptr;   // un alignement encore en cours ne rappellera plus personne
    if (sessionWatcher != nullptr)
        sessionWatcher->stopThread (4000);
    deviceManager.removeChangeListener (this);
    for (int a = 0; a < AudioEngine::numExtIns; ++a)
        stopExtIn (a);
    for (int v = 0; v < AudioEngine::numExtOuts; ++v)
        stopExtOut (v);
    midiListConnection.reset();
    deviceManager.removeMidiInputDeviceCallback ({}, &midi);
    deviceManager.removeAudioCallback (&engine);
    deviceManager.closeAudioDevice();
    engine.setBusShare (nullptr);
    obsShare.close();
    asioShare.close();

    // les plugins sont libérés avant le gestionnaire de formats
    for (int t = 0; t < AudioEngine::numFxTargets; ++t)
        engine.setFxRack (t, {});
    for (auto& chain : fxChains)
        chain.clear();

    MatrixEngine::setPatchProvider ({});
    // VB-Matrix va se fermer : les sons système retrouvent la sortie d'avant
    if (windowsDefaultBefore.isNotEmpty())
        AppRouting::setDefaultOutput (windowsDefaultBefore);
    if (matrixAuto)
        MatrixEngine::stopIfOwned();
}

bool AppCore::isBusUsed (int b) const
{
    if (! juce::isPositiveAndBelow (b, AudioEngine::numBuses))
        return false;
    if (engine.getBusName (b) != "Bus " + juce::String (b + 1))
        return true;
    if (! fxChains[(size_t) fxTargetForBus (b)].empty())
        return true;
    if (engine.isBusSentToObs (b))
        return true;
    for (int s = 0; s < engine.getNumSources(); ++s)
        if (matrix.isConnected (s, engine.destForBus (b, 0)) || matrix.isConnected (s, engine.destForBus (b, 1)))
            return true;
    for (int d = 0; d < engine.getNumDestinations(); ++d)
        if (matrix.isConnected (engine.sourceForBus (b, 0), d) || matrix.isConnected (engine.sourceForBus (b, 1), d))
            return true;
    return false;
}

void AppCore::deleteBus (int b)
{
    if (! juce::isPositiveAndBelow (b, AudioEngine::numBuses))
        return;

    const int dL = engine.destForBus (b, 0), dR = engine.destForBus (b, 1);
    const int sL = engine.sourceForBus (b, 0), sR = engine.sourceForBus (b, 1);
    for (int s = 0; s < engine.getNumSources(); ++s)
    {
        matrix.setGain (s, dL, 0.0f);
        matrix.setGain (s, dR, 0.0f);
    }
    for (int d = 0; d < engine.getNumDestinations(); ++d)
    {
        matrix.setGain (sL, d, 0.0f);
        matrix.setGain (sR, d, 0.0f);
    }

    const int fxTarget = fxTargetForBus (b);
    if (! fxChains[(size_t) fxTarget].empty())
    {
        fxChains[(size_t) fxTarget].clear();
        publishFx (fxTarget);
    }

    engine.setBusSendToObs (b, false);
    engine.getBusFader (b).set (0.0f);
    engine.getBusMute (b).set (0.0f);
    engine.setBusName (b, "Bus " + juce::String (b + 1));
    hiddenBuses[(size_t) b] = true;
    ++layoutSerial;
}

void AppCore::setMatrixAutoEnabled (bool on)
{
    matrixAuto = on;
    if (on)
    {
        const auto err = MatrixEngine::start (true);
        if (err.isNotEmpty())
            juce::Logger::writeToLog (err);
    }
}

//==============================================================================
// Chaînes d'effets
//==============================================================================
int AppCore::fxTargetForStrip (int ch) const
{
    if (ch % 2 == 1 && ch > 0 && engine.getChannelParams (ch - 1).link->isOn())
        return ch - 1;
    return ch;
}

juce::String AppCore::getFxTargetName (int target) const
{
    if (isBusFxTarget (target))
        return engine.getBusName (target - AudioEngine::maxChannels);
    if (target % 2 == 0 && target + 1 < engine.getNumChannels() && engine.getChannelParams (target).link->isOn())
        return engine.getChannelName (target) + " + " + engine.getChannelName (target + 1);
    return engine.getChannelName (target);
}

const ChannelParams& AppCore::getFxParams (int target) const
{
    return isBusFxTarget (target) ? engine.getBusFxParams (target - AudioEngine::maxChannels)
                                  : engine.getChannelParams (target);
}

void AppCore::publishFx (int target)
{
    engine.setFxRack (target, fxChains[(size_t) target]);
    ++fxSerial;
}

juce::String AppCore::addBuiltInFx (int target, FxUnit::Kind kind)
{
    if (! juce::isPositiveAndBelow (target, AudioEngine::numFxTargets) || (kind != FxUnit::Kind::Eq && kind != FxUnit::Kind::Comp))
        return fr ("Effet inconnu.");

    auto& chain = fxChains[(size_t) target];
    for (auto& u : chain)
        if (u->getKind() == kind)
            return fr ("Cette piste a déjà ") + (kind == FxUnit::Kind::Eq ? fr ("son égaliseur.") : fr ("son compresseur."));

    const auto& p = getFxParams (target);
    std::shared_ptr<FxUnit> unit;
    if (kind == FxUnit::Kind::Eq) unit = std::make_shared<EqUnit> (p);
    else                          unit = std::make_shared<CompUnit> (p);

    engine.prepareFx (*unit);
    unit->setBypassed (false);
    chain.push_back (unit);
    publishFx (target);
    return {};
}

juce::String AppCore::addPluginFx (int target, const juce::PluginDescription& desc)
{
    if (! juce::isPositiveAndBelow (target, AudioEngine::numFxTargets))
        return fr ("Piste inconnue.");

    juce::String err;
    auto unit = pluginHost.create (desc, engine.getSampleRate(), AudioEngine::internalBlockSize, err);
    if (unit == nullptr)
        return err;

    engine.prepareFx (*unit);
    fxChains[(size_t) target].push_back (std::shared_ptr<FxUnit> (std::move (unit)));
    publishFx (target);
    return {};
}

void AppCore::removeFx (int target, int index)
{
    if (! juce::isPositiveAndBelow (target, AudioEngine::numFxTargets))
        return;
    auto& chain = fxChains[(size_t) target];
    if (! juce::isPositiveAndBelow (index, (int) chain.size()))
        return;

    auto unit = chain[(size_t) index];
    chain.erase (chain.begin() + index);
    publishFx (target);                       // le moteur lâche l'effet…
    if (unit->getKind() == FxUnit::Kind::Eq || unit->getKind() == FxUnit::Kind::Comp)
        unit->setBypassed (true);             // …et le bouton EQ / COMP repasse à OFF
}

void AppCore::moveFx (int target, int from, int to)
{
    if (! juce::isPositiveAndBelow (target, AudioEngine::numFxTargets))
        return;
    auto& chain = fxChains[(size_t) target];
    if (! juce::isPositiveAndBelow (from, (int) chain.size()) || ! juce::isPositiveAndBelow (to, (int) chain.size()) || from == to)
        return;
    auto unit = chain[(size_t) from];
    chain.erase (chain.begin() + from);
    chain.insert (chain.begin() + to, unit);
    publishFx (target);
}

void AppCore::setFxBypassed (int target, int index, bool bypassed)
{
    if (! juce::isPositiveAndBelow (target, AudioEngine::numFxTargets))
        return;
    auto& chain = fxChains[(size_t) target];
    if (juce::isPositiveAndBelow (index, (int) chain.size()))
    {
        chain[(size_t) index]->setBypassed (bypassed);
        ++fxSerial;
    }
}

juce::var AppCore::fxToVar() const
{
    auto* root = new juce::DynamicObject();
    for (int t = 0; t < AudioEngine::numFxTargets; ++t)
    {
        const auto& chain = fxChains[(size_t) t];
        if (chain.empty())
            continue;

        juce::Array<juce::var> items;
        for (auto& u : chain)
        {
            if (u->getKind() == FxUnit::Kind::Missing)
            {
                items.add (static_cast<MissingUnit&> (*u).getSavedState());
                continue;
            }
            auto* o = new juce::DynamicObject();
            switch (u->getKind())
            {
                case FxUnit::Kind::Eq:   o->setProperty ("kind", "eq"); break;
                case FxUnit::Kind::Comp: o->setProperty ("kind", "comp"); break;
                case FxUnit::Kind::Missing:
                case FxUnit::Kind::Plugin:
                {
                    auto& pu = static_cast<PluginUnit&> (*u);
                    o->setProperty ("kind", "plugin");
                    o->setProperty ("name", pu.getName());
                    if (auto xml = pu.getDescription().createXml())
                        o->setProperty ("description", xml->toString (juce::XmlElement::TextFormat().singleLine()));
                    o->setProperty ("state", pu.getStateBase64());
                    o->setProperty ("bypass", pu.isBypassed());
                    break;
                }
            }
            items.add (juce::var (o));
        }
        root->setProperty (isBusFxTarget (t) ? "bus" + juce::String (t - AudioEngine::maxChannels + 1)
                                             : ChannelParams::prefixFor (t), items);
    }
    return juce::var (root);
}

void AppCore::fxFromVar (const juce::var& v)
{
    for (int t = 0; t < AudioEngine::numFxTargets; ++t)
    {
        auto& chain = fxChains[(size_t) t];
        const bool wasEmpty = chain.empty();
        chain.clear();

        const auto key = isBusFxTarget (t) ? "bus" + juce::String (t - AudioEngine::maxChannels + 1) : ChannelParams::prefixFor (t);
        if (auto* items = v[juce::Identifier (key)].getArray())
        {
            const auto& p = getFxParams (t);
            for (auto& item : *items)
            {
                const auto kind = item["kind"].toString();
                std::shared_ptr<FxUnit> unit;
                if (kind == "eq")        unit = std::make_shared<EqUnit> (p);
                else if (kind == "comp") unit = std::make_shared<CompUnit> (p);
                else if (kind == "plugin")
                {
                    juce::String err;
                    if (auto desc = PluginHost::descriptionFromXml (item["description"].toString()))
                        if (auto pu = pluginHost.create (*desc, engine.getSampleRate(), AudioEngine::internalBlockSize, err))
                        {
                            pu->setStateBase64 (item["state"].toString());
                            pu->setBypassed ((bool) item["bypass"]);
                            unit = std::shared_ptr<FxUnit> (std::move (pu));
                        }
                    if (unit == nullptr)
                    {
                        juce::Logger::writeToLog ("Plugin introuvable : " + item["name"].toString() + " " + err);
                        unit = std::make_shared<MissingUnit> (item["name"].toString() + fr (" (introuvable)"), item);
                    }
                }
                if (unit == nullptr)
                    continue;
                engine.prepareFx (*unit);
                chain.push_back (unit);
            }
        }
        if (! (wasEmpty && chain.empty()))
            publishFx (t);
    }
    ++fxSerial;
}

void AppCore::initialiseAudio()
{
    startupLoadSession();
    startupBridge();
    startupAudioDevice();
}

void AppCore::startupLoadSession()
{
    Activity::Scope act ("chargement de la session et des plugins VST3");
    loadSession (getDefaultSessionFile());   // remplit pendingDeviceState si une session existe
}

void AppCore::startupBridge()
{

    // sans son moteur, les périphériques VBMatrix In / Out existent mais restent muets
    // la matrice de VB-Matrix telle qu'il la rechargera (config corrigée par Diligence)
    if (const auto cfg = MatrixEngine::configFile(); cfg.existsAsFile())
        vbModel.parseConfig (MatrixEngine::fixConfigForDiligence (cfg.loadFileAsString()));
    vbModelReady = true;
    applySessionVbPatch();
    MatrixEngine::setPatchProvider ([this] { return vbPatchCommands(); });
    MatrixEngine::setConfigEditor ([this] (const juce::String& xml) { return MatrixEngine::withPatch (xml, vbModel); });
    if (const auto sys = appOutputs[AppRouting::systemSoundsName()]; sys.isNotEmpty())
        if (! sys.containsIgnoreCase ("VBMatrix") || MatrixEngine::isInstalled())
        {
            if (const auto svcErr = AppRouting::checkAudioService(); svcErr.isNotEmpty())
            {
                audioServiceProblem = svcErr;
                juce::Logger::writeToLog (fr ("Sortie par défaut Windows laissée intacte : ") + svcErr);
            }
            else
                applySystemSoundsOutput (sys);
        }
    // horloge interne de VB-Matrix à la fréquence de la session (corrigée plus tard si l'ASIO en prend une autre)
    if (pendingDeviceState != nullptr)
        if (const int sr = pendingDeviceState->getIntAttribute ("audioDeviceRate"); sr > 0)
            MatrixEngine::setClockRate (sr);
    if (matrixAuto)
    {
        {
            Activity::Scope actMaster ("choix du maître d'horloge de VB-Matrix");
            const auto master = pickClockMaster();
            MatrixEngine::setClockMaster (master);
            juce::Logger::writeToLog (master.isEmpty() ? fr ("VB-Matrix : aucune sortie Windows réelle pour l'horloge, horloge interne")
                                                       : fr ("VB-Matrix : maître d'horloge = ") + master + " (WDM)");
        }
        if (const auto e = MatrixEngine::start (true); e.isNotEmpty())
            juce::Logger::writeToLog (e);
    }
}

void AppCore::startupAudioDevice()
{
    Activity::Scope actAsio ("ouverture de l'interface audio (ASIO)");
    auto isVirtualMainDevice = [] (const juce::String& n)
    {
        return isVirtualDevice (n)
            || n.containsIgnoreCase ("VBMatrix")
            || n.containsIgnoreCase ("CABLE")
            || n.containsIgnoreCase ("Diligence")
            || n.containsIgnoreCase ("Voicemeeter");
    };

    if (pendingDeviceState != nullptr)
    {
        const auto savedDev = pendingDeviceState->getStringAttribute ("audioDeviceName")
                            + " " + pendingDeviceState->getStringAttribute ("audioOutputDeviceName");
        if (isVirtualMainDevice (savedDev))
        {
            juce::Logger::writeToLog (fr ("Audio : périphérique enregistré virtuel ignoré (") + savedDev.trim() + ")");
            pendingDeviceState.reset();
        }
    }

    if (pendingDeviceState != nullptr)
    {
        const auto err = deviceManager.initialise (AudioEngine::maxChannels, AudioEngine::maxChannels,
                                                   pendingDeviceState.get(), false);
        if (err.isNotEmpty())
            juce::Logger::writeToLog ("Audio init: " + err);
    }

    auto* dev = deviceManager.getCurrentAudioDevice();
    const bool badDevice = dev == nullptr
                        || isVirtualMainDevice (dev->getName())
                        || dev->getActiveOutputChannels().countNumberOfSetBits() == 0;
    if (badDevice)
        selectProfileDeviceIfAvailable();

    // Garde-fou : activer toutes les entrées et sorties disponibles de l'interface (sinon JUCE peut n'ouvrir que 2 sorties / 0 entrée).
    if (auto* cur = deviceManager.getCurrentAudioDevice())
    {
        const int wantIn  = juce::jmin (AudioEngine::maxChannels, cur->getInputChannelNames().size());
        const int wantOut = juce::jmin (AudioEngine::maxChannels, cur->getOutputChannelNames().size());
        if (cur->getActiveInputChannels().countNumberOfSetBits() < wantIn
            || cur->getActiveOutputChannels().countNumberOfSetBits() < wantOut)
        {
            auto setup = deviceManager.getAudioDeviceSetup();
            setup.useDefaultInputChannels = false;
            setup.useDefaultOutputChannels = false;
            setup.inputChannels.setRange (0, wantIn, true);
            setup.outputChannels.setRange (0, wantOut, true);
            deviceManager.setAudioDeviceSetup (setup, true);
        }
    }
    adaptProfileToDevice();

    pendingDeviceState.reset();

    deviceManager.addAudioCallback (&engine);
    deviceManager.addMidiInputDeviceCallback ({}, &midi);   // {} = toutes les entrées activées
    deviceManager.addChangeListener (this);
    refreshMidiInputs();
    reconfigureBridges();
    migrateVirtualAppSources();
    migrateVaioLoopbacks();
    // une sortie qui reçoit le son des applis (VBMatrix In par défaut, écoute) n'est jamais écrite par Diligence
    for (int o = 0; o < AudioEngine::numExtOuts; ++o)
        if (extOuts[(size_t) o].device->isOpen() && isListenedByLoopback (extOuts[(size_t) o].deviceName))
            startExtOut (o);
    if (const int v = defaultAppsVb(); v >= 0)
        logVbPointsTo (v);
    changeListenerCallback (nullptr);   // état de l'interface audio dans le journal
}

void AppCore::changeListenerCallback (juce::ChangeBroadcaster*)
{
    adaptProfileToDevice();
    if (auto* dev = deviceManager.getCurrentAudioDevice())
    {
        const auto line = "Audio : " + deviceManager.getCurrentAudioDeviceType() + " / " + dev->getName() + ", "
                        + juce::String (dev->getCurrentSampleRate(), 0) + " Hz, buffer " + juce::String (dev->getCurrentBufferSizeSamples())
                        + ", " + juce::String (dev->getActiveInputChannels().countNumberOfSetBits()) + fr (" entrées / ")
                        + juce::String (dev->getActiveOutputChannels().countNumberOfSetBits()) + " sorties";
        if (line != lastAudioLog)
            juce::Logger::writeToLog (lastAudioLog = line);
    }
    else if (lastAudioLog != "Audio : aucune interface ouverte")
    {
        juce::Logger::writeToLog (lastAudioLog = "Audio : aucune interface ouverte");
    }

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
    return s;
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
