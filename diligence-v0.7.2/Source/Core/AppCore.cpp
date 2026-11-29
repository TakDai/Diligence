#include "AppCore.h"
#include "../Devices/DriverProbe.h"
#include "../Bridge/MatrixEngine.h"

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

    for (int i = 0; i < numVb; ++i)
        vbPatch[(size_t) i][(size_t) i] = true;   // VBMatrix In n → VBMatrix Out n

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

    // les plugins sont libérés avant le gestionnaire de formats
    for (int t = 0; t < AudioEngine::numFxTargets; ++t)
        engine.setFxRack (t, {});
    for (auto& chain : fxChains)
        chain.clear();

    MatrixEngine::setPatchProvider ({});
    if (matrixAuto)
        MatrixEngine::stopIfOwned();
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

juce::File AppCore::getDefaultSessionFile()
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
        .getChildFile ("Diligence").getChildFile ("session.json");
}

void AppCore::initialiseAudio()
{
    loadSession (getDefaultSessionFile());   // remplit pendingDeviceState si une session existe

    // sans son moteur, les périphériques VBMatrix In / Out existent mais restent muets
    MatrixEngine::setPatchProvider ([this] { return vbPatchCommands(); });
    if (matrixAuto)
        if (const auto e = MatrixEngine::start (true); e.isNotEmpty())
            juce::Logger::writeToLog (e);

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
    applyVbFixedSlots();   // même sans interface audio : les noms et la grille VB-Matrix restent justes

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

//==============================================================================
// VB-Matrix fixe
//==============================================================================
void AppCore::applyVbFixedSlots()
{
    // VB-Matrix installé : entrée Windows n = VBMatrix Out n, sortie Windows n = VBMatrix In n, toujours dans cet ordre.
    juce::StringArray ins, outs;
    for (int n = 1; n <= numVb; ++n)
    {
        ins.add (ExternalDevice::findDevice (deviceManager, true, "VBMatrix Out " + juce::String (n)));
        outs.add (ExternalDevice::findDevice (deviceManager, false, "VBMatrix In " + juce::String (n)));
    }
    int found = 0;
    for (auto& s : ins)  found += s.isNotEmpty() ? 1 : 0;
    for (auto& s : outs) found += s.isNotEmpty() ? 1 : 0;
    vbFixed = found > 0;
    if (! vbFixed)
        return;

    static_assert (AudioEngine::numExtIns >= numVb && AudioEngine::numExtOuts >= numVb);
    for (int i = 0; i < numVb; ++i)
    {
        extIns[(size_t) i].kind = ins[i].isNotEmpty() ? ExtInKind::Device : ExtInKind::None;
        extIns[(size_t) i].target = ins[i];
        extOuts[(size_t) i].deviceName = outs[i];
    }
}

juce::String AppCore::vbInLabel (int i) const
{
    const auto base = "VBMatrix In " + juce::String (i + 1);
    return vbInNames[(size_t) i].isEmpty() ? base : vbInNames[(size_t) i] + " (In " + juce::String (i + 1) + ")";
}

juce::String AppCore::vbOutLabel (int i) const
{
    const auto base = "VBMatrix Out " + juce::String (i + 1);
    return vbOutNames[(size_t) i].isEmpty() ? base : vbOutNames[(size_t) i] + " (Out " + juce::String (i + 1) + ")";
}

void AppCore::refreshVbLabels()
{
    if (! vbFixed)
        return;
    for (int i = 0; i < numVb; ++i)
    {
        engine.setExtName (true, i, vbOutLabel (i));    // ce que Diligence reçoit : VBMatrix Out n
        engine.setExtName (false, i, vbInLabel (i));    // ce que Diligence envoie : VBMatrix In n
    }
    ++layoutSerial;
}

void AppCore::setVbInName (int i, const juce::String& n)
{
    if (! juce::isPositiveAndBelow (i, numVb)) return;
    vbInNames[(size_t) i] = n.trim();
    refreshVbLabels();
}

void AppCore::setVbOutName (int i, const juce::String& n)
{
    if (! juce::isPositiveAndBelow (i, numVb)) return;
    vbOutNames[(size_t) i] = n.trim();
    refreshVbLabels();
}

juce::StringArray AppCore::vbPatchCommands() const
{
    // une commande par paire In / Out, canal par canal (les VAIO de Coconut ont 8 canaux)
    juce::StringArray cmds;
    for (int i = 0; i < numVb; ++i)
    {
        juce::String c;
        c << "Slot(" << vbSlotPrefix << (i + 1) << ").Online = 1;";
        cmds.add (c);
    }
    for (int i = 0; i < numVb; ++i)
        for (int o = 0; o < numVb; ++o)
        {
            juce::String c;
            for (int ch = 1; ch <= 8; ++ch)
            {
                c << "Point(" << vbSlotPrefix << (i + 1) << ".IN[" << ch << "], " << vbSlotPrefix << (o + 1) << ".OUT[" << ch << "])";
                c << (vbPatch[(size_t) i][(size_t) o] ? ".dBGain = 0.0; " : ".Remove; ");
            }
            cmds.add (c.trim());
        }
    return cmds;
}

void AppCore::sendVbPatch() const
{
    for (auto& c : vbPatchCommands())
        MatrixEngine::sendCommand (c);
}

void AppCore::setVbPatched (int in, int out, bool on)
{
    if (! juce::isPositiveAndBelow (in, numVb) || ! juce::isPositiveAndBelow (out, numVb))
        return;
    vbPatch[(size_t) in][(size_t) out] = on;
    juce::String c;
    for (int ch = 1; ch <= 8; ++ch)
    {
        c << "Point(" << vbSlotPrefix << (in + 1) << ".IN[" << ch << "], " << vbSlotPrefix << (out + 1) << ".OUT[" << ch << "])";
        c << (on ? ".dBGain = 0.0; " : ".Remove; ");
    }
    MatrixEngine::sendCommand (c.trim());
}

void AppCore::setExtIn (int slot, ExtInKind kind, const juce::String& target)
{
    if (! juce::isPositiveAndBelow (slot, AudioEngine::numExtIns) || (vbFixed && slot < numVb))
        return;   // VB-Matrix fixe : VBMatrix Out n reste sur l'entrée n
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

    if (s.kind == ExtInKind::App && s.target == systemSoundTarget())
    {
        s.bridge.prepare (sr, sr, AudioEngine::internalBlockSize, (int) (sr * 0.040) + block);
        ok = s.capture->startSystem (sr);
    }
    else if (s.kind == ExtInKind::App)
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
    engine.setExtInBridge (slot, ok ? &s.bridge : nullptr, vbFixed && slot < numVb ? vbOutLabel (slot) : shortName (s.target));
    return ok;
}

juce::String AppCore::setAppOutput (const juce::String& appName, const juce::String& deviceName)
{
    if (deviceName.isEmpty()) appOutputs.remove (juce::StringRef (appName));
    else                      appOutputs.set (appName, deviceName);

    juce::String err;
    for (auto& s : AppRouting::listSessions())
        if (s.name.equalsIgnoreCase (appName))
            if (const auto e = AppRouting::setOutput (s.pid, deviceName); e.isNotEmpty())
                err = e;
    return err;
}

void AppCore::applyAppOutputs()
{
    if (appOutputs.size() == 0 || ! AppRouting::isSupported())
        return;
    for (auto& s : AppRouting::listSessions())
    {
        const auto wanted = appOutputs[s.name];
        if (wanted.isNotEmpty() && AppRouting::getOutput (s.pid) != wanted)
            AppRouting::setOutput (s.pid, wanted);
    }
}

void AppCore::retryPendingExternal()
{
    applyAppOutputs();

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
                                                                                                         : s.target == systemSoundTarget() ? fr ("Windows 10 (2004) ou plus récent requis")
                                                                                                         : fr ("appli non lancée"));
    return s.device->isOpen() ? fr ("Actif, ") + s.device->getStatus() : s.device->getStatus();
}

void AppCore::setExtOut (int slot, const juce::String& deviceName)
{
    if (! juce::isPositiveAndBelow (slot, AudioEngine::numExtOuts) || (vbFixed && slot < numVb))
        return;   // VB-Matrix fixe : VBMatrix In n reste sur la sortie n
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
    engine.setExtOutBridge (slot, ok ? &s.bridge : nullptr, vbFixed && slot < numVb ? vbInLabel (slot) : shortName (s.deviceName));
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
    root->setProperty ("version", 5);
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
    root->setProperty ("matrixAuto", matrixAuto);
    {
        auto* vb = new juce::DynamicObject();
        juce::Array<juce::var> inN, outN, patch;
        for (int i = 0; i < numVb; ++i)
        {
            inN.add (vbInNames[(size_t) i]);
            outN.add (vbOutNames[(size_t) i]);
            juce::String row;
            for (int o = 0; o < numVb; ++o) row << (vbPatch[(size_t) i][(size_t) o] ? '1' : '0');
            patch.add (row);
        }
        vb->setProperty ("inNames", inN);
        vb->setProperty ("outNames", outN);
        vb->setProperty ("patch", patch);
        vb->setProperty ("slotPrefix", vbSlotPrefix);
        root->setProperty ("vbmatrix", juce::var (vb));
    }
    root->setProperty ("trayOnMinimise", trayOnMinimise);
    root->setProperty ("trayOnClose", trayOnClose);
    root->setProperty ("fx", fxToVar());
    {
        auto* apps = new juce::DynamicObject();
        for (auto& k : appOutputs.getAllKeys())
            apps->setProperty (k, appOutputs[k]);
        root->setProperty ("appOutputs", juce::var (apps));
    }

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
    matrixAuto = (bool) v.getProperty ("matrixAuto", true);
    if (auto* vb = v["vbmatrix"].getDynamicObject())
    {
        const auto inN = vb->getProperty ("inNames"), outN = vb->getProperty ("outNames"), patch = vb->getProperty ("patch");
        for (int i = 0; i < numVb; ++i)
        {
            vbInNames[(size_t) i] = inN[i].toString();
            vbOutNames[(size_t) i] = outN[i].toString();
            const auto row = patch[i].toString();
            if (row.length() == numVb)
                for (int o = 0; o < numVb; ++o)
                    vbPatch[(size_t) i][(size_t) o] = row[o] == '1';
        }
        if (vb->getProperty ("slotPrefix").toString().isNotEmpty())
            vbSlotPrefix = vb->getProperty ("slotPrefix").toString();
    }
    trayOnMinimise = (bool) v.getProperty ("trayOnMinimise", true);
    trayOnClose = (bool) v.getProperty ("trayOnClose", false);
    hiddenStrips.fill (false);
    hiddenBuses.fill (false);
    if (auto* hs = v["hiddenStrips"].getArray())
        for (auto& ch : *hs)
            setStripHidden ((int) ch, true);
    if (auto* hb = v["hiddenBuses"].getArray())
        for (auto& b : *hb)
            setBusHidden ((int) b, true);
    ++layoutSerial;

    appOutputs.clear();
    if (auto* apps = v["appOutputs"].getDynamicObject())
        for (auto& p : apps->getProperties())
            appOutputs.set (p.name.toString(), p.value.toString());

    // v5 : chaînes d'effets. Avant : EQ / compresseur fixes sur chaque voie -> on les ajoute là où ils étaient allumés.
    if (v.hasProperty ("fx"))
        fxFromVar (v["fx"]);
    else
    {
        fxFromVar ({});
        for (int ch = 0; ch < engine.getNumChannels(); ++ch)
        {
            const auto& p = engine.getChannelParams (ch);
            if (p.eqOn->isOn())   addBuiltInFx (ch, FxUnit::Kind::Eq);
            if (p.compOn->isOn()) addBuiltInFx (ch, FxUnit::Kind::Comp);
        }
    }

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
