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

    vbModel.loadDefaults();

    if (obsShare.create())
        engine.setBusShare (obsShare.header());
    asioShare.createOrOpen (true);
}

AppCore::~AppCore()
{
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

DeviceProfile AppCore::makeStartupProfile (const juce::File& sessionFile)
{
    auto p = getTascamUS16x08Profile();   // 16 voies : la disposition historique des sessions
    int wanted = p.numInputs();
    if (sessionFile.existsAsFile())
        wanted = juce::jmax (wanted, (int) juce::JSON::parse (sessionFile).getProperty ("consoleStrips", 0));
    wanted = juce::jmin (wanted, AudioEngine::maxChannels);
    for (int i = p.numInputs(); i < wanted; ++i)
        p.inputs.add ({ "In " + juce::String (i + 1), {}, false });
    return p;
}

juce::File AppCore::getDefaultSessionFile()
{
    return AppInfo::dataFolder().getChildFile ("session.json");
}

juce::File AppCore::getConfigFolder()
{
    return getDefaultSessionFile().getSiblingFile ("Configurations");
}

juce::Array<juce::File> AppCore::listConfigs() const
{
    auto files = getConfigFolder().findChildFiles (juce::File::findFiles, false, "*.json");
    std::sort (files.begin(), files.end(), [] (const juce::File& a, const juce::File& b)
               { return configNameOf (a).compareNatural (configNameOf (b), false) < 0; });
    return files;
}

juce::File AppCore::configFileFor (const juce::String& name) const
{
    return getConfigFolder().getChildFile (juce::File::createLegalFileName (name.trim()) + ".json");
}

juce::String AppCore::saveConfig (const juce::String& name)
{
    if (juce::File::createLegalFileName (name.trim()).isEmpty())
        return fr ("Donnez un nom à la configuration.");
    const auto f = configFileFor (name);
    if (! getConfigFolder().createDirectory())
        return fr ("Impossible de créer le dossier ") + getConfigFolder().getFullPathName();
    saveSession (f);
    if (! f.existsAsFile())
        return fr ("Impossible d'écrire ") + f.getFullPathName();
    currentConfig = configNameOf (f);
    saveSession (getDefaultSessionFile());   // la session retient le nom de la configuration en cours
    juce::Logger::writeToLog (fr ("Configuration enregistrée : ") + currentConfig);
    return {};
}

juce::String AppCore::loadConfig (const juce::File& file)
{
    Activity::Scope act ("chargement d'une configuration");
    // réglages propres à ce PC : une configuration (peut-être venue d'un autre PC) ne les touche pas
    const bool keepInfo = infoView, keepAuto = matrixAuto, keepTrayMin = trayOnMinimise, keepTrayClose = trayOnClose,
               keepAlign = alignWindows, keepRename = vaioRenameAsked;
    const auto keepDefaultBefore = windowsDefaultBefore;
    const auto oldSystemSounds = appOutputs[AppRouting::systemSoundsName()];

    if (! loadSession (file))
        return fr ("Ce fichier n'est pas une configuration Diligence : ") + file.getFileName();

    infoView = keepInfo; matrixAuto = keepAuto; trayOnMinimise = keepTrayMin; trayOnClose = keepTrayClose;
    alignWindows = keepAlign; vaioRenameAsked = keepRename;
    windowsDefaultBefore = keepDefaultBefore;
    pendingDeviceState.reset();   // l'interface audio reste celle qui tourne

    // entrées / sorties Windows, VB-Matrix, sons système et applis selon la configuration
    reconfigureBridges();
    if (const auto sys = appOutputs[AppRouting::systemSoundsName()]; sys.isNotEmpty() && sys != oldSystemSounds)
        applySystemSoundsOutput (sys);
    migrateVaioLoopbacks();
    reparkCapturedApps();

    currentConfig = file.isAChildOf (getConfigFolder()) ? configNameOf (file) : juce::String();
    ++layoutSerial;
    ++configSerial;
    saveSession (getDefaultSessionFile());
    juce::Logger::writeToLog (fr ("Configuration chargée : ") + file.getFullPathName());
    return {};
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

juce::uint32 AppCore::appRootPid (const juce::String& appName, int& sessionCount) const
{
    // Toutes les sessions audio de l'appli (une par processus), ramenées à leur processus principal ; on garde
    // la racine qui porte le plus de sessions (en pratique il n'y en a qu'une).
    juce::Array<juce::uint32> pids;
    for (auto& app : getAudioSessions())
        if (! app.isSystemSounds && app.name.equalsIgnoreCase (appName))
            pids.addIfNotAlreadyThere (app.pid);
    sessionCount = pids.size();
    if (pids.isEmpty())
        return 0;
    const auto roots = AppRouting::rootProcesses (pids);
    juce::uint32 best = 0;
    int bestCount = 0;
    for (auto r : roots)
        if (const int c = (int) std::count (roots.begin(), roots.end(), r); c > bestCount) { best = r; bestCount = c; }
    return best;
}

juce::String AppCore::parkingSpeakerFor (const juce::String& app) const
{
    auto anyFrom = [this] (int src) { for (int d = 0; d < engine.getNumDestinations(); ++d) if (matrix.isConnected (src, d)) return true; return false; };
    auto anyTo   = [this] (int dst) { for (int q = 0; q < engine.getNumSources(); ++q) if (matrix.isConnected (q, dst)) return true; return false; };
    const auto sys = appOutputs[AppRouting::systemSoundsName()];
    const auto def = AppRouting::getDefaultOutput();
    const auto current = appOutputs[app];
    juce::StringArray othersParked;
    for (auto& key : appOutputs.getAllKeys())
        if (! key.equalsIgnoreCase (app)) othersParked.add (appOutputs[key]);

    juce::StringArray listened;   // sorties écoutées par Diligence (loopback) : une appli rangée là s'entendrait deux fois
    for (auto& e : extIns)
        if (e.kind == ExtInKind::Loopback) listened.add (e.target);
    auto usable = [&] (int v)
    {
        const auto dev = getExtOutDevice (v);
        return dev.isNotEmpty() && dev != sys && dev != def && ! listened.contains (dev)
            && ! anyFrom (engine.sourceForExtIn (v, 0)) && ! anyFrom (engine.sourceForExtIn (v, 1))   // VBMatrix Out v écouté
            && ! anyTo (engine.destForExtOut (v, 0)) && ! anyTo (engine.destForExtOut (v, 1));       // un groupe y joue
    };
    if (const int v = extOutSlotFor (current); juce::isPositiveAndBelow (v, numVb) && usable (v))
        return current;
    for (int pass = 0; pass < 2; ++pass)   // de préférence un VBMatrix où aucune autre appli n'est déjà rangée
        for (int v = numVb - 1; v >= 0; --v)
            if (usable (v) && (pass == 1 || ! othersParked.contains (getExtOutDevice (v))))
                return getExtOutDevice (v);
    return {};
}

void AppCore::parkCapturedApp (const juce::String& app)
{
    const auto spk = vbFixed ? parkingSpeakerFor (app) : juce::String();
    if (spk.isEmpty())
    {
        juce::Logger::writeToLog (fr ("Capture appli ") + app + fr (" : sortie Windows laissée telle quelle (aucun VBMatrix libre pour la ranger)"));
        return;
    }
    const auto e = setAppOutput (app, spk);
    juce::Logger::writeToLog (fr ("Capture appli ") + app + fr (" : sortie Windows rangée sur ") + shortName (spk)
                              + fr (" (écouté par aucun groupe)") + (e.isEmpty() ? juce::String() : " : " + e));
}

void AppCore::reparkCapturedApps()
{
    for (auto& app : directCaptureReset)
        for (auto& e : extIns)
            if (e.kind == ExtInKind::App && e.target.equalsIgnoreCase (app))
            {
                parkCapturedApp (e.target);
                break;
            }
}

bool AppCore::isListenedByLoopback (const juce::String& device) const
{
    if (device.isEmpty())
        return false;
    for (auto& e : extIns)
        if (e.kind == ExtInKind::Loopback && e.target == device)
            return true;
    // Sortie par défaut des applis sur un VBMatrix In (v0.10) : le son passe par VB-Matrix et revient par
    // VBMatrix Out n ; Diligence n'y écrit pas non plus (sinon il se relirait et se mélangerait aux applis).
    if (const int v = defaultAppsVb(); v >= 0 && getExtOutDevice (v) == device)
        return true;
    return false;
}

juce::String AppCore::getDefaultAppsDevice() const   { return appOutputs[AppRouting::systemSoundsName()]; }

void AppCore::renameVaioNow()
{
    if (pendingVaioRenames.isEmpty())
        return;
    vaioRenameTried = true;
    const auto renames = pendingVaioRenames;
    juce::Logger::writeToLog (fr ("VB-Matrix : renommage demandé depuis les paramètres"));
    auto state = alignState;
    std::thread ([state, renames]
    {
        const auto err = AppRouting::renameEndpointsElevated (renames);
        juce::MessageManager::callAsync ([state, err]
        {
            if (state->core == nullptr)
                return;
            juce::Logger::writeToLog (err.isEmpty() ? fr ("VB-Matrix : noms rendus dans Windows (VBMatrix In / Out n)")
                                                    : fr ("VB-Matrix : renommage impossible (") + err + ")");
            if (err.isEmpty())
            {
                state->core->pendingVaioRenames.clear();
                ExternalDevice::rescan (state->core->deviceManager);
                state->core->reconfigureBridges();
            }
        });
    }).detach();
}

void AppCore::migrateVaioLoopbacks()
{
    // Écoute (loopback) d'un VBMatrix In n : le pilote VAIO n'y rend que des zéros. Ses liaisons passent sur
    // VBMatrix Out n (entrée fixe n), avec le point VAIOn.IN → VAIOn.OUT dans VB-Matrix.
    if (! vbFixed)
        return;
    for (int a = numVb; a < AudioEngine::numExtIns; ++a)
    {
        auto& e = extIns[(size_t) a];
        if (e.kind != ExtInKind::Loopback)
            continue;
        const int v = extOutSlotFor (e.target);
        if (! juce::isPositiveAndBelow (v, numVb))
            continue;
        int moved = 0;
        for (int d = 0; d < engine.getNumDestinations(); ++d)
            for (int ch = 0; ch < 2; ++ch)
                if (const float g = matrix.getGain (engine.sourceForExtIn (a, ch), d); g > 0.0f)
                {
                    matrix.setGain (engine.sourceForExtIn (v, ch), d, g);
                    matrix.setGain (engine.sourceForExtIn (a, ch), d, 0.0f);
                    ++moved;
                }
        setVbPatched (v, v, true);
        juce::Logger::writeToLog (fr ("Écoute de ") + vbInLabel (v) + fr (" remplacée par ") + vbOutLabel (v)
                                  + fr (" (via VB-Matrix, ") + juce::String (moved) + fr (" liaison(s) reprises)"));
        setExtIn (a, ExtInKind::None, {});
    }
}

int AppCore::defaultAppsVb() const
{
    const int v = extOutSlotFor (appOutputs[AppRouting::systemSoundsName()]);
    return vbFixed && juce::isPositiveAndBelow (v, numVb) ? v : -1;
}

int AppCore::routeDefaultAppsVia (int v)
{
    if (! juce::isPositiveAndBelow (v, numVb) || getExtOutDevice (v).isEmpty())
        return -1;
    return routeDefaultAppsTo (getExtOutDevice (v));
}

int AppCore::routeDefaultAppsTo (const juce::String& dev)
{
    if (dev.isEmpty())
        return -1;
    const auto oldDev = appOutputs[AppRouting::systemSoundsName()];

    // Une appli réglée par Diligence sur ce VBMatrix (rangement automatique) n'est plus « non réglée » :
    // elle sera rangée ailleurs juste après.
    const auto e = setAppOutput (AppRouting::systemSoundsName(), dev);   // = sortie par défaut de Windows
    juce::Logger::writeToLog (fr ("Sortie par défaut de Windows (applis non réglées + sons système) : ") + shortName (dev)
                              + (e.isEmpty() ? juce::String() : " : " + e));
    // la nouvelle sortie des applis n'est plus écrite par Diligence, l'ancienne peut l'être de nouveau
    for (int o = 0; o < AudioEngine::numExtOuts; ++o)
        if (const auto& n = extOuts[(size_t) o].deviceName; n.isNotEmpty() && (n == dev || n == oldDev))
            startExtOut (o);

    // VBMatrix In n : le son passe par VB-Matrix (point VAIOn.IN → VAIOn.OUT) et revient par VBMatrix Out n, l'entrée
    // fixe n de Diligence. (L'écoute directe d'un VAIO en loopback ne rend que des zéros : limite du pilote VAIO.)
    if (const int v = vbFixed ? extOutSlotFor (dev) : -1; juce::isPositiveAndBelow (v, numVb))
    {
        setVbPatched (v, v, true);
        migrateVaioLoopbacks();
        reparkCapturedApps();
        juce::Logger::writeToLog (fr ("Applis par défaut : par ") + vbInLabel (v) + fr (" → VB-Matrix → ") + vbOutLabel (v));
        logVbPointsTo (v);
        return v;
    }

    // L'écoute de l'ancienne sortie par défaut suit (même entrée, mêmes liaisons) ; sinon une nouvelle entrée.
    int slot = -1;
    for (int a = 0; a < AudioEngine::numExtIns; ++a)
        if (extIns[(size_t) a].kind == ExtInKind::Loopback && (extIns[(size_t) a].target == dev || (oldDev.isNotEmpty() && extIns[(size_t) a].target == oldDev)))
            slot = a;
    if (slot < 0)
        slot = firstFreeExtIn();
    if (slot >= 0)
        setExtIn (slot, ExtInKind::Loopback, dev);
    reparkCapturedApps();
    return slot;
}

juce::String AppCore::pickClockMaster()
{
    // Maître d'horloge de VB-Matrix : une vraie sortie Windows, en évitant d'abord celle qui partage le même
    // matériel que l'interface ASIO principale (évite tout conflit WDM/ASIO sur le pilote USB).
    juce::String asioName;
    if (auto* dev = deviceManager.getCurrentAudioDevice())
        asioName = dev->getName();
    else if (pendingDeviceState != nullptr)
        asioName = pendingDeviceState->getStringAttribute ("audioOutputDeviceName") + " " + pendingDeviceState->getStringAttribute ("audioDeviceName");

    auto sharesAsioHardware = [&] (const juce::String& wdmName)
    {
        if (asioName.isEmpty())
            return false;
        for (auto& tok : juce::StringArray::fromTokens (asioName, " -_()", ""))
            if (tok.length() >= 4 && ! tok.equalsIgnoreCase ("ASIO") && ! tok.equalsIgnoreCase ("Audio")
                && ! tok.equalsIgnoreCase ("Driver") && wdmName.containsIgnoreCase (tok))
                return true;
        return false;
    };

    juce::StringArray candidates;
    for (auto& d : listOutputDevices())
        if (! isVirtualDevice (d) && ! d.containsIgnoreCase ("VBMatrix") && ! d.containsIgnoreCase ("CABLE"))
            candidates.add (d);

    for (auto& d : candidates)
        if (! sharesAsioHardware (d) && extOutSlotFor (d) < 0)
            return d;
    for (auto& d : candidates)
        if (! sharesAsioHardware (d))
            return d;
    for (auto& d : candidates)
        if (extOutSlotFor (d) < 0)
            return d;
    return candidates.isEmpty() ? juce::String() : candidates[0];
}

// Avant la v0.8.9, une appli ajoutée à un groupe jouait dans VBMatrix In n et revenait par VBMatrix Out n
// (« zen (Out 3) »). Ce pont dépend du moteur VB-Matrix : on la passe en capture directe, aux mêmes niveaux
// et vers les mêmes destinations, sans que l'utilisateur ait rien à refaire.
void AppCore::migrateVirtualAppSources()
{
    if (! vbFixed || ! AppCapture::isSupported())
        return;
    for (int v = 0; v < numVb; ++v)
    {
        const auto app = getVbOutName (v);
        if (app.isEmpty() || app == AppRouting::systemSoundsName())
            continue;
        const auto speaker = getExtOutDevice (v);
        if (speaker.isEmpty() || ! getAppOutput (app).equalsIgnoreCase (speaker))
            continue;   // nom donné à la main, ou l'appli joue ailleurs : rien à migrer

        const int oldL = engine.sourceForExtIn (v, 0), oldR = engine.sourceForExtIn (v, 1);
        const int a = firstFreeExtIn();
        if (a < 0)
        {
            juce::Logger::writeToLog (fr ("Migration de ") + app + fr (" vers la capture directe impossible : plus d'entrée libre"));
            continue;
        }
        setExtIn (a, ExtInKind::App, app);
        const int newL = engine.sourceForExtIn (a, 0), newR = engine.sourceForExtIn (a, 1);
        int moved = 0;
        for (int d = 0; d < engine.getNumDestinations(); ++d)
        {
            for (auto [from, to] : { std::pair { oldL, newL }, std::pair { oldR, newR } })
                if (const float g = matrix.getGain (from, d); g > 0.0f)
                {
                    matrix.setGain (to, d, g);
                    matrix.setGain (from, d, 0.0f);
                    ++moved;
                }
        }
        setVbOutName (v, {});
        directCaptureReset.addIfNotAlreadyThere (app.toLowerCase());
        parkCapturedApp (app);   // l'appli ne joue plus dans le VBMatrix In n écouté par le groupe
        juce::Logger::writeToLog (fr ("Migration : ") + app + fr (" passe de VBMatrix Out ") + juce::String (v + 1)
                                  + fr (" à la capture directe (entrée ") + juce::String (a + 1) + ", "
                                  + juce::String (moved) + fr (" liaison(s) reprises)"));
    }
}

//==============================================================================
// Entrées / sorties externes (équivalent VB-Matrix)
//==============================================================================
void AppCore::setWindowsAlignEnabled (bool on)
{
    alignWindows = on;
    if (on)
        alignWindowsAudio (true);
}

juce::String AppCore::alignWindowsAudio (bool force)
{
    auto* dev = deviceManager.getCurrentAudioDevice();
    if (! alignWindows || dev == nullptr)
        return alignSummary;
    const int rate = juce::roundToInt (dev->getCurrentSampleRate());
    if ((! force && rate == alignedRate) || alignState->running.load())
        return alignSummary;

    // VBMatrix (toujours) + les périphériques Windows que Diligence utilise
    juce::StringArray formats { "VBMatrix" }, volumes { "VBMatrix" };
    for (auto& s : extIns)
        if (s.kind == ExtInKind::Device && s.target.isNotEmpty())
            formats.addIfNotAlreadyThere (s.target);
    for (auto& o : extOuts)
        if (o.deviceName.isNotEmpty())
            formats.addIfNotAlreadyThere (o.deviceName);

    // Sur un fil à part : avec un service audio Windows en panne, ces appels peuvent ne jamais revenir.
    // Rien n'attend ici : l'ASIO et l'interface continuent, le résultat arrive plus tard.
    alignedRate = rate;
    alignState->running = true;
    alignSummary = fr ("Alignement de Windows en cours…");
    auto state = alignState;
    std::thread ([state, rate, formats, volumes]
    {
        juce::StringArray changed, failed;
        auto problem = AppRouting::checkAudioService();
        if (problem.isEmpty())
        {
            const auto report = AppRouting::alignEndpoints (rate, formats, volumes);
            changed = report.changed;
            failed = report.failed;
        }
        juce::MessageManager::callAsync ([state, rate, changed, failed, problem]
        {
            state->running = false;
            if (state->core != nullptr)
                state->core->windowsAlignDone (rate, changed, failed, problem);
        });
    }).detach();

    // garde-fou : si Windows ne répond pas, on le dit (le fil reste bloqué de son côté, sans gêner Diligence)
    juce::Timer::callAfterDelay (6000, [state]
    {
        if (state->running.load() && state->core != nullptr)
        {
            juce::Logger::writeToLog (fr ("Windows ne répond pas à l'alignement audio (service audio en panne ? redémarrez le PC)"));
            state->core->alignSummary = fr ("Windows ne répond pas : service audio en panne ? Redémarrez le PC.");
        }
    });
    return alignSummary;
}

void AppCore::windowsAlignDone (int rate, const juce::StringArray& changed, const juce::StringArray& failed, const juce::String& problem)
{
    syncMatrixClock (rate);
    if (problem.isNotEmpty())
    {
        alignedRate = 0;   // à refaire quand le service sera revenu
        alignSummary = problem;
        juce::Logger::writeToLog (fr ("Alignement de Windows sauté : ") + problem);
        return;
    }
    for (auto& line : changed) juce::Logger::writeToLog (fr ("Windows aligné : ") + line);
    for (auto& line : failed)  juce::Logger::writeToLog (fr ("Windows refuse : ") + line);

    alignSummary = fr ("Fréquence de Diligence : ") + juce::String (rate / 1000.0, 1) + " kHz. ";
    if (changed.isEmpty() && failed.isEmpty())
        alignSummary << fr ("Windows est déjà aligné.");
    else
        alignSummary << juce::String (changed.size()) + fr (" réglage(s) changé(s)")
                     << (failed.isEmpty() ? juce::String (".") : ", " + juce::String (failed.size()) + fr (" refusé(s) : ") + failed.joinIntoString (" ; "));
    if (! changed.isEmpty())
    {
        ExternalDevice::rescan (deviceManager);   // nouveaux formats : les entrées / sorties Windows sont rouvertes sans conversion
        reconfigureBridges();
    }
}

// L'horloge interne de VB-Matrix doit tourner à la fréquence de Diligence : sans elle, son moteur ne traite rien
// et aucun VBMatrix Out ne reçoit de son. Si sa config ne la porte pas, VB-Matrix est fermé (fil à part, c'est lent)
// puis relancé avec la config corrigée.
void AppCore::syncMatrixClock (int rate)
{
    if (rate <= 0)
        return;
    MatrixEngine::setClockRate (rate);
    if (! matrixAuto || matrixRestarting->exchange (true))
        return;
    if (! MatrixEngine::configNeedsFix())
    {
        *matrixRestarting = false;
        return;
    }
    juce::Logger::writeToLog (fr ("VB-Matrix : horloge à régler sur ") + juce::String (rate) + fr (" Hz, relance du moteur"));
    auto flag = matrixRestarting;
    std::thread ([flag]
    {
        MatrixEngine::closeForRestart();
        juce::MessageManager::callAsync ([flag]
        {
            if (const auto e = MatrixEngine::start (true); e.isNotEmpty())
                juce::Logger::writeToLog (e);
            *flag = false;
        });
    }).detach();
}

void AppCore::reconfigureBridges()
{
    Activity::Scope act ("reconfiguration des entrées / sorties Windows");
    applyVbFixedSlots();   // même sans interface audio : les noms et la grille VB-Matrix restent justes

    auto* dev = deviceManager.getCurrentAudioDevice();
    if (dev == nullptr)
        return;

    bridgedRate = dev->getCurrentSampleRate();
    bridgedBlock = dev->getCurrentBufferSizeSamples();
    if (auto* ah = asioShare.header())
    {
        ah->engineSampleRate.store ((uint32_t) juce::roundToInt (bridgedRate), std::memory_order_relaxed);
        ah->engineBlockSize.store ((uint32_t) juce::jmax (64, bridgedBlock), std::memory_order_relaxed);
    }
    syncMatrixClock (juce::roundToInt (bridgedRate));
    alignWindowsAudio();   // avant d'ouvrir les périphériques Windows : ils s'ouvrent alors sans conversion

    // Rien n'est branché d'office (ni VB-Cable ni autre) : l'utilisateur choisit ses entrées / sorties Windows.
    externalConfigLoaded = true;

    // Les 16 entrées / sorties Windows s'ouvrent une par une, chacune dans son propre tour de boucle :
    // entre deux ouvertures (≈ 0,1 s chacune) l'interface se redessine et répond, au lieu de figer 2-3 s.
    openQueue.clear();
    for (int a = 0; a < AudioEngine::numExtIns; ++a)
        if (extIns[(size_t) a].kind != ExtInKind::None) { stopExtIn (a); openQueue.push_back (a); }   // fermées tout de suite (ancienne fréquence)
    for (int v = 0; v < AudioEngine::numExtOuts; ++v)
        if (extOuts[(size_t) v].deviceName.isNotEmpty()) { stopExtOut (v); openQueue.push_back (1000 + v); }
    openNextQueued();
}

void AppCore::openNextQueued()
{
    if (openQueue.empty() || openQueueScheduled)
        return;
    openQueueScheduled = true;
    juce::MessageManager::callAsync ([state = alignState]
    {
        auto* core = state->core;
        if (core == nullptr)
            return;
        core->openQueueScheduled = false;
        if (core->openQueue.empty())
            return;
        const int item = core->openQueue.front();
        core->openQueue.erase (core->openQueue.begin());
        if (item >= 1000) core->startExtOut (item - 1000);
        else              core->startExtIn (item);
        core->openNextQueued();
    });
}

//==============================================================================
// VB-Matrix fixe
//==============================================================================
juce::StringArray AppCore::fillUnnamedVaio (juce::StringArray& names, bool render)
{
    // names[n-1] = nom Diligence de VBMatrix In/Out n (vide s'il n'a pas été trouvé)
    if (! names.contains (juce::String()))
        return {};
    auto eps = AppRouting::listVaioEndpoints (render);
    int unnamed = 0;
    for (auto& e : eps) unnamed += e.number == 0 ? 1 : 0;
    if (unnamed == 0)
        return {};

    const juce::String prefix = render ? "VBMatrix In " : "VBMatrix Out ";
    const auto logKey = juce::String (render ? "vaio-in" : "vaio-out");
    juce::String report;
    for (auto& e : eps)
        report << "\n    " << e.friendlyName << fr ("  |  clé : ") << (e.key.isEmpty() ? juce::String ("(aucune)") : e.key);

    bool ok = eps.size() == numVb;
    for (auto& e : eps) ok = ok && e.key.isNotEmpty();
    if (ok)
    {
        std::sort (eps.begin(), eps.end(), [] (const auto& a, const auto& b) { return a.key.compareNatural (b.key) < 0; });
        for (int i = 0; i < eps.size(); ++i)   // les VAIO qui ont gardé leur nom doivent tomber à leur place
            ok = ok && (eps[i].number == 0 || eps[i].number == i + 1);
    }
    const auto line = fr ("VB-Matrix : VAIO sans nom (") + (render ? "In" : "Out") + ") : "
                    + (ok ? fr ("ordre retrouvé par le pilote") : fr ("ordre impossible à établir, laissés de côté")) + report;
    if (auto& last = extLogState[logKey]; last != line) { last = line; juce::Logger::writeToLog (line); }
    if (! ok)
        return {};

    const auto available = ExternalDevice::listDevices (deviceManager, ! render);
    juce::StringArray renames;
    for (int i = 0; i < eps.size(); ++i)
        if (eps[i].number == 0 && names[i].isEmpty())
        {
            if (available.contains (eps[i].name))
                names.set (i, eps[i].name);   // utilisable tout de suite, même sans renommage
            renames.add (eps[i].id + "=" + prefix + juce::String (i + 1));
        }
    return renames;
}

void AppCore::applyVbFixedSlots()
{
    // VB-Matrix installé : entrée Windows n = VBMatrix Out n, sortie Windows n = VBMatrix In n, toujours dans cet ordre.
    juce::StringArray ins, outs;
    for (int n = 1; n <= numVb; ++n)
    {
        ins.add (ExternalDevice::findDevice (deviceManager, true, "VBMatrix Out " + juce::String (n)));
        outs.add (ExternalDevice::findDevice (deviceManager, false, "VBMatrix In " + juce::String (n)));
    }
    // Windows perd parfois le nom de certains VAIO (après une réinstallation du pilote : « Haut-parleurs
    // (VB-Audio Matrix VAIO) » ×4) : on les retrouve par leur référence de pilote, puis on leur rend leur nom.
    juce::StringArray renames;
    renames.addArray (fillUnnamedVaio (outs, true));
    renames.addArray (fillUnnamedVaio (ins, false));
    pendingVaioRenames = renames;
    if (! renames.isEmpty() && ! vaioRenameTried && ! vaioRenameAsked)
    {
        vaioRenameTried = true;
        vaioRenameAsked = true;   // demandé une seule fois ; ensuite : bouton dans PARAMÈTRES
        juce::Logger::writeToLog (fr ("VB-Matrix : ") + juce::String (renames.size())
                                  + fr (" périphérique(s) sans nom dans Windows, renommage (autorisation administrateur demandée une fois)"));
        auto state = alignState;
        std::thread ([state, renames]
        {
            const auto err = AppRouting::renameEndpointsElevated (renames);
            juce::MessageManager::callAsync ([state, err]
            {
                if (state->core == nullptr)
                    return;
                juce::Logger::writeToLog (err.isEmpty() ? fr ("VB-Matrix : noms rendus dans Windows (VBMatrix In / Out n)")
                                                        : fr ("VB-Matrix : renommage impossible (") + err + fr ("), Diligence les utilise quand même"));
                if (err.isEmpty())
                {
                    ExternalDevice::rescan (state->core->deviceManager);
                    state->core->reconfigureBridges();
                }
            });
        }).detach();
    }

   #if ! JUCE_WINDOWS
    if (std::getenv ("DILIGENCE_DEMO_VB") != nullptr)   // captures d'écran hors Windows : VB-Matrix simulé
        for (int n = 1; n <= numVb; ++n)
        {
            ins.set (n - 1, "VBMatrix Out " + juce::String (n) + " (demo)");
            outs.set (n - 1, "VBMatrix In " + juce::String (n) + " (demo)");
        }
   #endif
    int found = 0;
    for (auto& s : ins)  found += s.isNotEmpty() ? 1 : 0;
    for (auto& s : outs) found += s.isNotEmpty() ? 1 : 0;
    vbFixed = found > 0;
    if (const auto line = "VB-Matrix : " + juce::String (found) + fr ("/16 périphériques VBMatrix In/Out trouvés dans Windows"); line != lastVbLog)
        juce::Logger::writeToLog (lastVbLog = line);
    if (! vbFixed)
        return;

    // Un VAIO peut changer de nom Windows (perdu, puis rendu par Diligence ; ou numéro de doublon décalé quand la
    // sortie par défaut change) : tout ce qui y fait référence par son nom (écoute « applis par défaut », sortie des
    // applis, sortie par défaut d'avant) suit. Correspondances calculées d'abord, appliquées ensuite en une fois
    // (le nouveau nom d'un VAIO peut être l'ancien d'un autre).
    {
        auto newNameFor = [&] (const juce::String& stored) -> juce::String
        {
            if (stored.isEmpty()) return {};
            for (int i = 0; i < numVb; ++i)   // ancien nom exact de ce slot
                if (outs[i].isNotEmpty() && stored == extOuts[(size_t) i].deviceName && stored != outs[i])
                    return outs[i];
            for (int i = 0; i < numVb; ++i)   // « VBMatrix In n … » d'avant la perte du nom
            {
                const auto inName = "VBMatrix In " + juce::String (i + 1);
                if (outs[i].isNotEmpty() && stored != outs[i] && stored.startsWithIgnoreCase (inName)
                    && ! juce::CharacterFunctions::isDigit (stored[inName.length()]))
                    return outs[i];
            }
            return {};
        };
        const auto sysBefore = appOutputs[AppRouting::systemSoundsName()];
        std::vector<std::pair<ExtInSlot*, juce::String>> loops;
        for (auto& e : extIns)
            if (e.kind == ExtInKind::Loopback)
                if (const auto n = newNameFor (e.target); n.isNotEmpty())
                    loops.push_back ({ &e, n });
        juce::StringPairArray outsNew;
        for (auto& key : appOutputs.getAllKeys())
            if (const auto n = newNameFor (appOutputs[key]); n.isNotEmpty())
                outsNew.set (key, n);
        const auto defNew = newNameFor (windowsDefaultBefore);

        for (auto& [e, n] : loops)
        {
            juce::Logger::writeToLog (fr ("Écoute : ") + e->target + fr (" est maintenant « ") + n + fr (" » dans Windows"));
            e->target = n;
        }
        for (auto& key : outsNew.getAllKeys())
            appOutputs.set (key, outsNew[key]);
        if (defNew.isNotEmpty())
            windowsDefaultBefore = defNew;

        // la sortie par défaut de Windows doit suivre (elle était restée sur l'ancienne, introuvable)
        if (const auto sys = appOutputs[AppRouting::systemSoundsName()]; sys.isNotEmpty() && sys != sysBefore)
            applySystemSoundsOutput (sys);
    }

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

void AppCore::ensureActiveVbSlotsOnline()
{
    // Tout VAIO utilisé par Windows / Diligence (applis par défaut, applis affectées ou liaisons dans la matrice)
    // doit rester en ligne pour ne jamais couper le son du PC. Les autres slots (ASIO, VASIO, VBAN…) respectent
    // strictement le choix de l'utilisateur dans Paramètres → VB-Matrix / VASIO.
    juce::StringArray needed;
    auto matrixUsesExtIn = [this] (int v)
    {
        for (int d = 0; d < engine.getNumDestinations(); ++d)
            if (matrix.isConnected (engine.sourceForExtIn (v, 0), d) || matrix.isConnected (engine.sourceForExtIn (v, 1), d))
                return true;
        return false;
    };
    auto matrixUsesExtOut = [this] (int v)
    {
        for (int s = 0; s < engine.getNumSources(); ++s)
            if (matrix.isConnected (s, engine.destForExtOut (v, 0)) || matrix.isConnected (s, engine.destForExtOut (v, 1)))
                return true;
        return false;
    };

    const int defVb = defaultAppsVb();
    for (int v = 0; v < numVb; ++v)
    {
        const bool used = v == defVb
                       || (vbFixed && ! appsOnOutput (getExtOutDevice (v)).isEmpty())
                       || matrixUsesExtIn (v)
                       || matrixUsesExtOut (v);
        if (used)
            needed.addIfNotAlreadyThere ("VAIO" + juce::String (v + 1));
    }

    for (auto& suid : needed)
        vbModel.setOnline (suid, true);
}

void AppCore::applySessionVbPatch()
{
    if (! vbModelReady || ! sessionHasVbPatch)
        return;
    sessionHasVbPatch = false;

    // points de la config de VB-Matrix absents de la session : à retirer
    vbRemovals.clear();
    for (auto& p : vbModel.getPoints())
    {
        bool kept = false;
        for (auto& q : sessionVbPoints)
            kept = kept || (q.in == p.in && q.out == p.out && q.slotIn.equalsIgnoreCase (p.slotIn) && q.slotOut.equalsIgnoreCase (p.slotOut));
        if (! kept)
            vbRemovals.add (MatrixModel::pointCommand (p, false));
    }
    vbModel.replacePoints (sessionVbPoints);

    juce::StringArray knownSuids;
    for (auto& sl : vbModel.getSlots())
        knownSuids.add (sl.suid);

    if (sessionVbOnlineExplicit)
    {
        for (auto& suid : knownSuids)
            vbModel.setOnline (suid, sessionVbOnline.contains (suid));
    }
    else
    {
        // Session antérieure à la v0.20.2 (ou liste online absente) : ne jamais éteindre les VAIO par erreur.
        for (int v = 1; v <= numVb; ++v)
            vbModel.setOnline ("VAIO" + juce::String (v), true);
    }
    for (auto& suid : sessionVbOnline)
        vbModel.setOnline (suid, true);

    ensureActiveVbSlotsOnline();
}

juce::StringArray AppCore::vbPatchCommands()
{
    // S'assurer que tout VAIO portant des applis a son lien VAIO n -> VAIO n et reste en ligne.
    const int defVb = defaultAppsVb();
    for (int v = 0; v < numVb && vbFixed; ++v)
        if ((v == defVb || ! appsOnOutput (getExtOutDevice (v)).isEmpty()) && ! isVbPatched (v, v))
            for (int ch = 1; ch <= 8; ++ch)
                vbModel.setPoint ("VAIO" + juce::String (v + 1), ch, "VAIO" + juce::String (v + 1), ch, true);

    ensureActiveVbSlotsOnline();

    // au lancement de VB-Matrix : les slots en ligne (et hors ligne), puis TOUTE la grille de Diligence
    // (Coconut ne réenregistre pas forcément sa config en quittant).
    juce::StringArray cmds;
    juce::String c;
    auto flush = [&] (bool force)
    {
        if (c.isNotEmpty() && (force || c.length() > 1200))   // un paquet VBAN-TEXT reste sous ~1 400 octets
        {
            cmds.add (c.trim());
            c.clear();
        }
    };
    for (auto& slot : vbModel.getSlots())
    {
        c << MatrixModel::onlineCommand (slot.suid, slot.online) << " ";
        flush (false);
    }
    flush (true);
    for (auto& r : vbRemovals)
    {
        c << r << " ";
        flush (false);
    }
    for (auto& p : vbModel.getPoints())
    {
        c << MatrixModel::pointCommand (p, true) << " ";
        flush (false);
    }
    flush (true);
    return cmds;
}

bool AppCore::isVbPatched (int in, int out) const
{
    return vbModel.hasPoint ("VAIO" + juce::String (in + 1), 1, "VAIO" + juce::String (out + 1), 1);
}

void AppCore::logVbPointsTo (int out) const
{
    // diagnostic du niveau : tout ce qui arrive sur VAIOn.OUT dans VB-Matrix, avec le gain de chaque point
    const auto slot = "VAIO" + juce::String (out + 1);
    juce::StringArray lines;
    for (auto& p : vbModel.getPoints())
        if (p.slotOut.equalsIgnoreCase (slot))
            lines.add (p.slotIn + "[" + juce::String (p.in) + "] -> " + p.slotOut + "[" + juce::String (p.out) + "] "
                       + juce::String (p.dBGain, 1) + " dB");
    juce::Logger::writeToLog ("VB-Matrix, points vers " + slot + " : " + (lines.isEmpty() ? juce::String ("aucun") : lines.joinIntoString (", ")));
}

void AppCore::setVbPatched (int in, int out, bool on)
{
    if (juce::isPositiveAndBelow (in, numVb) && juce::isPositiveAndBelow (out, numVb))
        setMatrixPoints ("VAIO" + juce::String (in + 1), 1, "VAIO" + juce::String (out + 1), 1, 8, on);
}

void AppCore::persistMatrixConfig()
{
    if (! MatrixEngine::isRunning())
    {
        const auto cfg = MatrixEngine::configFile();
        if (cfg.existsAsFile())
        {
            const auto fixed = MatrixEngine::withPatch (MatrixEngine::fixConfigForDiligence (cfg.loadFileAsString()), vbModel);
            cfg.replaceWithText (fixed, false, false, nullptr);
        }
    }
    saveSession (getDefaultSessionFile());
}

void AppCore::setMatrixSlotOnline (const juce::String& suid, bool online)
{
    if (! online)
    {
        // Retire les points qui utilisaient ce slot pour qu'il reste bien désactivé dans VB-Matrix.
        std::vector<MatrixModel::Point> toRemove;
        for (auto& p : vbModel.getPoints())
            if (p.slotIn.equalsIgnoreCase (suid) || p.slotOut.equalsIgnoreCase (suid))
                toRemove.push_back (p);
        juce::String rem;
        for (auto& p : toRemove)
        {
            rem << vbModel.setPoint (p.slotIn, p.in, p.slotOut, p.out, false) << " ";
            if (rem.length() > 1200)
            {
                MatrixEngine::sendCommand (rem.trim());
                rem.clear();
            }
        }
        if (rem.isNotEmpty())
            MatrixEngine::sendCommand (rem.trim());
    }
    vbModel.setOnline (suid, online);
    ++layoutSerial;
    MatrixEngine::sendCommand (MatrixModel::onlineCommand (suid, online));
    persistMatrixConfig();

    // Diligence impose ses réglages à VB-Matrix : si le changement de slot n'est pas appliqué à chaud en VBAN-TEXT,
    // on réécrit VBAudioMatrixCoconut_Default.xml et on relance VB-Matrix proprement (regroupé sur 700 ms).
    if (MatrixEngine::isInstalled())
    {
        const int gen = vbSyncGeneration->fetch_add (1) + 1;
        auto genPtr = vbSyncGeneration;
        auto flag = matrixRestarting;
        juce::Timer::callAfterDelay (700, [gen, genPtr, flag]
        {
            if (genPtr->load() != gen || flag->exchange (true))
                return;
            std::thread ([flag]
            {
                MatrixEngine::start (true);
                *flag = false;
            }).detach();
        });
    }
}

void AppCore::setMatrixPoints (const juce::String& slotIn, int in, const juce::String& slotOut, int out, int count, bool on, float dBGain)
{
    juce::String c;
    for (auto* suid : { &slotIn, &slotOut })
        if (on)
            if (auto* s = vbModel.findSlot (*suid); s == nullptr || ! s->online)
            {
                vbModel.setOnline (*suid, true);
                c << MatrixModel::onlineCommand (*suid, true) << " ";
            }
    for (int k = 0; k < count; ++k)
    {
        c << vbModel.setPoint (slotIn, in + k, slotOut, out + k, on, dBGain) << " ";
        if (c.length() > 1200)   // un paquet VBAN-TEXT reste sous ~1 400 octets
        {
            MatrixEngine::sendCommand (c.trim());
            c.clear();
        }
    }
    if (c.isNotEmpty())
        MatrixEngine::sendCommand (c.trim());
    ++layoutSerial;
    persistMatrixConfig();
}

void AppCore::setExtIn (int slot, ExtInKind kind, const juce::String& target)
{
    if (! juce::isPositiveAndBelow (slot, AudioEngine::numExtIns) || (vbFixed && slot < numVb))
        return;   // VB-Matrix fixe : VBMatrix Out n reste sur l'entrée n
    stopExtIn (slot);
    extIns[(size_t) slot].kind = kind;
    extIns[(size_t) slot].target = kind == ExtInKind::None ? juce::String() : target;
    if (kind == ExtInKind::Device)
        alignWindowsAudio (true);
    startExtIn (slot);
    // Écoute d'une sortie (ou fin d'écoute) : une appli rangée là s'entendrait deux fois, et Diligence ne doit
    // plus y écrire (ou peut de nouveau)
    reparkCapturedApps();
    for (int v = 0; v < AudioEngine::numExtOuts; ++v)
        if (extOuts[(size_t) v].deviceName.isNotEmpty()
            && (extOuts[(size_t) v].deviceName == target || (isListenedByLoopback (extOuts[(size_t) v].deviceName) && extOuts[(size_t) v].device->isOpen())))
            startExtOut (v);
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
    Activity::Scope act ("ouverture d'une entrée Windows");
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
        juce::String line = fr ("Capture appli ") + s.target + fr (" : en attente (aucun son ouvert par cette appli pour l'instant)");
        int sessions = 0;
        if (const auto root = appRootPid (s.target, sessions); root != 0)
        {
            // Toute l'appli : son processus principal ET ses enfants (Discord, navigateurs jouent le son dans un
            // processus enfant, parfois plusieurs), y compris ceux qu'elle lancera ensuite.
            // Paquets WASAPI ≈ 10 ms : ~40 ms de réserve pour absorber la gigue de Windows.
            s.bridge.prepare (sr, sr, AudioEngine::internalBlockSize, (int) (sr * 0.040) + block);
            ok = s.capture->start (root, s.target, sr);
            line = fr ("Capture appli ") + s.target + fr (" (processus principal ") + juce::String ((int) root) + ", "
                   + juce::String (sessions) + fr (" processus avec du son) : ")
                   + (ok ? fr ("démarrée") : fr ("erreur : ") + s.capture->getLastError());
        }
        if (auto& last = extLogState["capture " + juce::String (slot)]; last != line)
        {
            last = line;
            juce::Logger::writeToLog (line);
        }

        // Captée en direct : l'appli joue quand même quelque part dans Windows. Ni la sortie par défaut (elle porte les
        // sons système, souvent captés par un groupe), ni un VBMatrix écouté par un groupe : sinon on l'entendrait deux
        // fois. Elle est rangée, une fois, sur un VBMatrix In que rien n'écoute.
        if (ok && ! directCaptureReset.contains (s.target.toLowerCase()))
        {
            directCaptureReset.add (s.target.toLowerCase());
            parkCapturedApp (s.target);
        }
    }
    else if (s.kind == ExtInKind::Loopback)
    {
        s.bridge.prepare (sr, sr, AudioEngine::internalBlockSize, (int) (sr * 0.040) + block);
        ok = s.capture->startEndpoint (s.target, sr);
        const auto line = fr ("Écoute de ") + s.target + " : " + (ok ? fr ("démarrée (") + juce::String (juce::roundToInt (sr)) + " Hz)"
                                                                    : fr ("erreur : ") + s.capture->getLastError());
        if (auto& last = extLogState["loopback " + juce::String (slot)]; last != line) { last = line; juce::Logger::writeToLog (line); }
        loopbackSignal[(size_t) slot] = -1;
    }
    else
    {
        ok = s.device->open (deviceManager, s.target, true, sr, block);
    }

    // Même en attente (appli fermée, périphérique débranché), la ligne de la matrice porte son nom.
    const auto label = vbFixed && slot < numVb ? vbOutLabel (slot)
                     : s.kind == ExtInKind::Loopback ? (s.target == appOutputs[AppRouting::systemSoundsName()]
                                                          ? defaultAppsLabel() : fr ("Écoute ") + shortName (s.target))
                     : shortName (s.target);
    engine.setExtInBridge (slot, ok ? &s.bridge : nullptr, label);
    logExtState (fr ("Entrée Windows ") + juce::String (slot + 1), s.target, ok,
                 s.kind != ExtInKind::Device ? s.capture->getLastError() : s.device->getStatus());
    return ok;
}

juce::String AppCore::applySystemSoundsOutput (const juce::String& device)
{
    // Windows n'offre aucun réglage pour les sons système : ils jouent sur la sortie PAR DÉFAUT.
    // Diligence fait donc de ce périphérique la sortie par défaut (et remet l'ancienne en quittant).
    // Les applis non réglées le suivent aussi ; chaque appli ajoutée à un groupe a sa propre sortie.
    if (device.isEmpty())
    {
        if (windowsDefaultBefore.isNotEmpty())
        {
            const auto err = AppRouting::setDefaultOutput (windowsDefaultBefore);
            windowsDefaultBefore.clear();
            return err;
        }
        return {};
    }
    const auto current = AppRouting::getDefaultOutput();
    if (current == device)
        return {};
    if (windowsDefaultBefore.isEmpty())
        windowsDefaultBefore = current;
    const auto err = AppRouting::setDefaultOutput (device);
    juce::Logger::writeToLog (fr ("Sortie par défaut de Windows : ") + current + " -> " + device
                              + (err.isEmpty() ? juce::String() : fr (" : refusé (") + err + ")"));
    // Nom à numéro de doublon (VAIO sans nom) : la liste de Windows se réordonne autour de la sortie par défaut, et
    // ces numéros changent ; on relit la liste et on rouvre tout avec les nouveaux noms.
    if (err.isEmpty() && device.endsWithChar (')') && device.upToLastOccurrenceOf (" (", false, false).endsWithChar (')'))
        juce::Timer::callAfterDelay (800, [state = alignState]
        {
            if (state->core != nullptr)
            {
                ExternalDevice::rescan (state->core->deviceManager);
                state->core->reconfigureBridges();
            }
        });
    return err;
}

juce::String AppCore::setAppOutput (const juce::String& appName, const juce::String& deviceName)
{
    Activity::Scope act ("changement de sortie d'une appli");
    if (deviceName.isEmpty()) appOutputs.remove (juce::StringRef (appName));
    else                      appOutputs.set (appName, deviceName);
    appliedOutputs.clear();

    if (appName == AppRouting::systemSoundsName())
        return applySystemSoundsOutput (deviceName);

    // Une appli peut avoir plusieurs processus (Discord, navigateurs) : certains refusent (0x80070057, processus sans
    // son), ce n'est une erreur que si aucun n'a accepté.
    juce::String err;
    int accepted = 0;
    auto targets = AppRouting::listSessions();
    targets.addArray (AppRouting::listWindowApps());   // appli ouverte qui n'a pas encore joué de son : Windows retient le choix
    for (auto& s : targets)
        if (! s.isSystemSounds && s.name.equalsIgnoreCase (appName))
        {
            if (const auto e = AppRouting::setOutput (s.pid, deviceName); e.isNotEmpty()) err = e;
            else ++accepted;
        }
    return accepted > 0 ? juce::String() : err;
}

void AppCore::SessionWatcher::run()
{
    while (! threadShouldExit())
    {
        auto list = AppRouting::listSessions();
        {
            const juce::ScopedLock sl (core.sessionLock);
            core.sessionCache.swapWith (list);
            core.sessionsRead = true;
        }
        wait (2000);
    }
}

juce::Array<AudioSessionInfo> AppCore::getAudioSessions() const
{
    {
        const juce::ScopedLock sl (sessionLock);
        if (sessionsRead || sessionWatcher != nullptr)
            return sessionCache;
    }
    return AppRouting::listSessions();   // avant le démarrage du fil
}

void AppCore::rescanSystem()
{
    ExternalDevice::rescan (deviceManager);
    auto list = AppRouting::listSessions();
    {
        const juce::ScopedLock sl (sessionLock);
        sessionCache = list;
        sessionsRead = true;
    }
    if (sessionWatcher != nullptr)
        sessionWatcher->notify();
}

void AppCore::applyAppOutputs()
{
    Activity::Scope act ("sortie des applis (Windows)");
    if (sessionWatcher == nullptr)
    {
        sessionWatcher = std::make_unique<SessionWatcher> (*this);
        sessionWatcher->startThread (juce::Thread::Priority::low);
    }
    if (appOutputs.size() == 0 || ! AppRouting::isSupported())
        return;

    // Une appli déjà réglée n'est revérifiée que toutes les 30 s : seules les nouvelles coûtent un appel à Windows
    const auto now = juce::Time::getMillisecondCounter();
    std::map<juce::uint32, std::pair<juce::String, juce::uint32>> seen;
    for (auto& s : getAudioSessions())
    {
        if (s.isSystemSounds)
            continue;   // suivent la sortie par défaut (voir applySystemSoundsOutput)
        const auto wanted = appOutputs[s.name];
        if (wanted.isEmpty())
            continue;
        auto it = appliedOutputs.find (s.pid);
        if (it != appliedOutputs.end() && it->second.first == wanted && now - it->second.second < 30000)
        {
            seen[s.pid] = it->second;
            continue;
        }
        if (AppRouting::getOutput (s.pid) != wanted)
            AppRouting::setOutput (s.pid, wanted);
        seen[s.pid] = { wanted, now };
    }
    appliedOutputs = std::move (seen);
}

void AppCore::retryPendingExternal()
{
    applyAppOutputs();

    // Écoutes de sortie : le son arrive-t-il vraiment ? (une ligne par changement : rien reçu / silence / son)
    for (int a = 0; a < AudioEngine::numExtIns; ++a)
    {
        auto& s = extIns[(size_t) a];
        if (s.kind != ExtInKind::Loopback || ! s.capture->isRunning())
            continue;
        const float pk = s.capture->takePeak();
        const int state = s.capture->getFramesReceived() == 0 ? 0 : pk < 1.0e-4f ? 1 : 2;
        loopbackPeakDb[(size_t) a] = state == 2 ? juce::Decibels::gainToDecibels (pk) : -100.0f;
        if (state != loopbackSignal[(size_t) a])
        {
            loopbackSignal[(size_t) a] = state;
            juce::Logger::writeToLog (fr ("Écoute de ") + s.target + " : "
                + (state == 0 ? fr ("aucun échantillon reçu de Windows")
                   : state == 1 ? fr ("silence (aucune appli n'y joue)")
                   : fr ("reçoit du son (crête ") + juce::String (loopbackPeakDb[(size_t) a], 1) + " dB)"));
        }
    }

    // Appli relancée (nouveau processus principal) : la capture suit, sinon elle resterait sur l'ancien, muet.
    for (int a = 0; a < AudioEngine::numExtIns; ++a)
    {
        auto& s = extIns[(size_t) a];
        if (s.kind != ExtInKind::App || s.target == systemSoundTarget() || ! s.capture->isRunning())
            continue;
        int n = 0;
        const auto root = appRootPid (s.target, n);
        if (root != 0 && root != s.capture->getPid())
        {
            juce::Logger::writeToLog (fr ("Capture appli ") + s.target + fr (" : nouveau processus principal (")
                                      + juce::String ((int) root) + fr ("), la capture suit"));
            startExtIn (a);
            return;   // une seule réouverture par passage
        }
    }

    // Relance espacée par emplacement (3 s, 6 s, 12 s… jusqu'à 30 s) : un périphérique qui refuse de s'ouvrir
    // ne doit pas coûter des essais d'ouverture à l'interface toutes les 3 s.
    const auto now = juce::Time::getMillisecondCounter();
    auto due = [&] (Backoff& b, bool pending)
    {
        if (! pending) { b = {}; return false; }
        if (b.next != 0 && (juce::int32) (now - b.next) < 0) return false;
        b.delay = juce::jlimit (3000u, 30000u, b.delay == 0 ? 3000u : b.delay * 2);
        b.next = now + b.delay;
        return true;
    };
    // Une seule ouverture par passage (toutes les 3 s), à tour de rôle : jamais 16 ouvertures d'affilée sur l'interface
    constexpr int total = AudioEngine::numExtIns + AudioEngine::numExtOuts;
    for (int k = 0; k < total; ++k)
    {
        const int i = (retryCursor + k) % total;
        bool started = false;
        if (i < AudioEngine::numExtIns)
        {
            auto& s = extIns[(size_t) i];
            const bool running = s.kind != ExtInKind::Device ? s.capture->isRunning() : s.device->isOpen();
            if (due (extInBackoff[(size_t) i], s.kind != ExtInKind::None && ! running))
                started = (startExtIn (i), true);
        }
        else
        {
            const int v = i - AudioEngine::numExtIns;
            auto& o = extOuts[(size_t) v];
            if (due (extOutBackoff[(size_t) v], o.deviceName.isNotEmpty() && ! o.device->isOpen() && ! isListenedByLoopback (o.deviceName)))
                started = (startExtOut (v), true);
        }
        if (started)
        {
            retryCursor = (i + 1) % total;
            return;
        }
    }
}

juce::String AppCore::getExtInStatus (int slot) const
{
    const auto& s = extIns[(size_t) slot];
    if (s.kind == ExtInKind::None)
        return "Libre";
    if (s.kind == ExtInKind::Loopback)
    {
        if (! s.capture->isRunning())
            return fr ("En attente : ") + s.capture->getLastError();
        const int st = loopbackSignal[(size_t) slot];
        return st == 0 ? fr ("Écoute en cours, rien reçu de Windows")
             : st == 2 ? fr ("Écoute en cours, son reçu (") + juce::String (loopbackPeakDb[(size_t) slot], 0) + " dB)"
             : fr ("Écoute en cours, silence");
    }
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
    if (deviceName.isNotEmpty())
        alignWindowsAudio (true);   // le nouveau périphérique prend la fréquence de Diligence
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
    for (int a = vbFixed ? numVb : 0; a < AudioEngine::numExtIns; ++a)   // 1..8 réservées aux VBMatrix Out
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
        for (int v = vbFixed ? numVb : 0; v < AudioEngine::numExtOuts && slot < 0; ++v)   // 1..8 réservées aux VBMatrix In
            if (extOuts[(size_t) v].deviceName.isEmpty())
                slot = v;
        if (slot < 0)
            return fr ("Trop de périphériques Windows différents en sortie (8 en plus des VBMatrix) : retire-en un d'un groupe.");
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
    for (auto* k : { "Diligence ASIO", "VBAN", "VB-Audio", "CABLE", "VAIO", "Voicemeeter", "VBMatrix", "VB-Matrix", "Virtual" })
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
    Activity::Scope act ("ouverture d'une sortie Windows");
    auto& s = extOuts[(size_t) slot];
    stopExtOut (slot);
    if (s.deviceName.isEmpty())
        return false;

    // Sortie écoutée par Diligence (loopback, ex. « Applis par défaut » sur VBMatrix In 8) : Diligence n'y écrit pas,
    // sinon il relirait son propre son (boucle) et le mélangerait à celui des applis.
    if (isListenedByLoopback (s.deviceName))
    {
        engine.setExtOutBridge (slot, nullptr, vbFixed && slot < numVb ? vbInLabel (slot) : shortName (s.deviceName));
        logExtState ("Sortie Windows " + juce::String (slot + 1), s.deviceName, false,
                     fr ("(non ouverte : elle reçoit le son des applis, que Diligence récupère)"));
        return false;
    }

    const bool ok = s.device->open (deviceManager, s.deviceName, false,
                                    bridgedRate > 0 ? bridgedRate : 48000.0, juce::jmax (bridgedBlock, 64));
    logExtState ("Sortie Windows " + juce::String (slot + 1), s.deviceName, ok, s.device->getStatus());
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

juce::StringArray AppCore::listSecondaryHardwareDevices (bool isInput)
{
    juce::StringArray out;
    for (auto& d : (isInput ? listInputDevices() : listOutputDevices()))
        if (! isVirtualDevice (d) && ! d.containsIgnoreCase ("VBMatrix") && ! d.containsIgnoreCase ("CABLE"))
            out.addIfNotAlreadyThere (d);
    return out;
}

bool AppCore::isSecondaryDeviceEnabled (bool isInput, const juce::String& deviceName) const
{
    if (deviceName.isEmpty())
        return false;
    if (isInput)
    {
        for (int a = vbFixed ? numVb : 0; a < AudioEngine::numExtIns; ++a)
            if (extIns[(size_t) a].kind == ExtInKind::Device && extIns[(size_t) a].target == deviceName)
                return true;
        return false;
    }
    for (int v = vbFixed ? numVb : 0; v < AudioEngine::numExtOuts; ++v)
        if (extOuts[(size_t) v].deviceName == deviceName)
            return true;
    return false;
}

juce::String AppCore::getSecondaryDeviceStatus (bool isInput, const juce::String& deviceName) const
{
    if (isInput)
    {
        for (int a = vbFixed ? numVb : 0; a < AudioEngine::numExtIns; ++a)
            if (extIns[(size_t) a].kind == ExtInKind::Device && extIns[(size_t) a].target == deviceName)
                return getExtInStatus (a);
        return fr ("Inactive");
    }
    for (int v = vbFixed ? numVb : 0; v < AudioEngine::numExtOuts; ++v)
        if (extOuts[(size_t) v].deviceName == deviceName)
            return getExtOutStatus (v);
    return fr ("Inactive");
}

juce::String AppCore::setSecondaryDeviceEnabled (bool isInput, const juce::String& deviceName, bool enabled)
{
    if (deviceName.isEmpty())
        return {};
    const int first = vbFixed ? numVb : 0;

    if (isInput)
    {
        int existing = -1;
        for (int a = first; a < AudioEngine::numExtIns; ++a)
            if (extIns[(size_t) a].kind == ExtInKind::Device && extIns[(size_t) a].target == deviceName)
                existing = a;
        if (! enabled)
        {
            if (existing >= 0)
                setExtIn (existing, ExtInKind::None, {});
            ++layoutSerial;
            return {};
        }
        if (existing >= 0)
            return {};
        const int slot = firstFreeExtIn();
        if (slot < 0)
            return fr ("Plus d'emplacement d'entrée secondaire libre (8 max en plus des VBMatrix).");
        setExtIn (slot, ExtInKind::Device, deviceName);
        ++layoutSerial;
        return {};
    }

    int existing = -1;
    for (int v = first; v < AudioEngine::numExtOuts; ++v)
        if (extOuts[(size_t) v].deviceName == deviceName)
            existing = v;
    if (! enabled)
    {
        if (existing >= 0)
            setExtOut (existing, {});
        ++layoutSerial;
        return {};
    }
    if (existing >= 0)
        return {};
    int slot = -1;
    for (int v = first; v < AudioEngine::numExtOuts && slot < 0; ++v)
        if (extOuts[(size_t) v].deviceName.isEmpty())
            slot = v;
    if (slot < 0)
        return fr ("Plus d'emplacement de sortie secondaire libre (8 max en plus des VBMatrix).");
    setExtOut (slot, deviceName);
    ++layoutSerial;
    return {};
}

void AppCore::restartWindowsAudioService (std::function<void (const juce::String&)> onDone)
{
    juce::Logger::writeToLog (fr ("Service audio Windows : demande de redémarrage (AudioEndpointBuilder + Audiosrv)…"));
    auto state = alignState;
    std::thread ([state, cb = std::move (onDone)]
    {
        const auto err = AppRouting::restartAudioService();
        const auto check = err.isEmpty() ? AppRouting::checkAudioService() : err;
        juce::MessageManager::callAsync ([state, cb, check]
        {
            if (auto* c = state->core)
            {
                c->audioServiceProblem = check;
                c->audioServiceCheckedAt = juce::Time::getMillisecondCounter();
                if (check.isEmpty())
                {
                    juce::Logger::writeToLog (fr ("Service audio Windows : redémarré avec succès, réouverture des entrées/sorties Windows."));
                    c->rescanSystem();
                    c->reconfigureBridges();
                    c->alignWindowsAudio (true);
                }
                else
                {
                    juce::Logger::writeToLog (fr ("Service audio Windows : échec après redémarrage : ") + check);
                }
            }
            if (cb != nullptr)
                cb (check);
        });
    }).detach();
}

void AppCore::selectProfileDeviceIfAvailable()
{
    // Cherche d'abord la TASCAM US-16x08, puis une interface ASIO matérielle connue (évite tout pilote tiers instable ou virtuel).
    auto isUnsafeOrVirtualAsio = [] (const juce::String& n)
    {
        for (auto* k : { "Diligence", "VB-Audio", "VASIO", "Voicemeeter", "ASIO4ALL", "ReaRoute", "FL Studio",
                         "Generic Low Latency", "Realtek", "Magix", "DirectX", "Multimedia", "Virtual", "Steam", "Nahimic" })
            if (n.containsIgnoreCase (k))
                return true;
        return false;
    };

    for (auto* type : deviceManager.getAvailableDeviceTypes())
    {
        if (type->getTypeName() != "ASIO")
            continue;

        type->scanForDevices();
        const auto names = type->getDeviceNames();
        juce::StringArray ordered;
        for (auto& n : names)
            if (! isUnsafeOrVirtualAsio (n) && ProfileRegistry::get().findForDevice (n) != nullptr)
                ordered.add (n);
        for (auto& n : names)
            if (! isUnsafeOrVirtualAsio (n))
                ordered.addIfNotAlreadyThere (n);

        if (! ordered.isEmpty())
            deviceManager.setCurrentAudioDeviceType ("ASIO", false);

        for (auto& name : ordered)
        {
            const auto t0 = juce::Time::getMillisecondCounter();
            juce::Logger::writeToLog ("ASIO : essai d'ouverture de « " + name + " »...");
            juce::AudioDeviceManager::AudioDeviceSetup setup;
            setup.inputDeviceName = name;
            setup.outputDeviceName = name;
            setup.sampleRate = 48000.0;
            setup.useDefaultInputChannels = false;
            setup.useDefaultOutputChannels = false;
            setup.inputChannels.setRange (0, AudioEngine::maxChannels, true);
            setup.outputChannels.setRange (0, AudioEngine::maxChannels, true);

            const auto err = deviceManager.setAudioDeviceSetup (setup, true);
            const auto dt = juce::Time::getMillisecondCounter() - t0;
            if (err.isEmpty() && deviceManager.getCurrentAudioDevice() != nullptr
                && deviceManager.getCurrentAudioDeviceType() == "ASIO")
            {
                juce::Logger::writeToLog ("ASIO : « " + name + " » ouverte en " + juce::String ((int) dt) + " ms");
                adaptProfileToDevice();
                return;
            }
            juce::Logger::writeToLog ("ASIO : ouverture de " + name + " impossible (" + juce::String ((int) dt) + " ms) : " + err);
        }
    }

    // Aucun pilote ASIO libre : choisir une vraie sortie physique Windows Audio (éviter VBMatrix In / CABLE virtuel)
    if (deviceManager.getCurrentAudioDevice() == nullptr
        || isVirtualDevice (deviceManager.getCurrentAudioDevice()->getName())
        || deviceManager.getCurrentAudioDevice()->getName().containsIgnoreCase ("VBMatrix")
        || deviceManager.getCurrentAudioDevice()->getName().containsIgnoreCase ("CABLE"))
    {
        if (const auto realOut = pickClockMaster(); realOut.isNotEmpty())
        {
            juce::Logger::writeToLog (fr ("Audio : repli sur la sortie physique Windows « ") + realOut + fr (" »"));
            deviceManager.setCurrentAudioDeviceType ("Windows Audio", false);
            juce::AudioDeviceManager::AudioDeviceSetup setup;
            setup.outputDeviceName = realOut;
            setup.useDefaultInputChannels = false;
            setup.useDefaultOutputChannels = false;
            setup.outputChannels.setRange (0, AudioEngine::maxChannels, true);
            const auto err = deviceManager.setAudioDeviceSetup (setup, true);
            if (err.isEmpty() && deviceManager.getCurrentAudioDevice() != nullptr)
            {
                adaptProfileToDevice();
                return;
            }
        }
        if (deviceManager.getCurrentAudioDevice() == nullptr)
            deviceManager.initialiseWithDefaultDevices (2, 2);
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
    Activity::Scope act ("ouverture des contrôleurs MIDI");
    // branché / débranché à chaud : JUCE prévient, on rouvre tout
    if (! midiListening)
    {
        midiListening = true;
        midiListConnection = juce::MidiDeviceListConnection::make ([this] { refreshMidiInputs(); });
    }

    juce::StringArray opened, busy;
    for (auto& info : juce::MidiInput::getAvailableDevices())
    {
        if (midiDisabledNames.contains (info.name))
            continue;
        if (! deviceManager.isMidiInputDeviceEnabled (info.identifier))
            deviceManager.setMidiInputDeviceEnabled (info.identifier, true);
        if (deviceManager.isMidiInputDeviceEnabled (info.identifier))
            opened.add (info.name);
        else
            busy.add (info.identifier);   // Windows : une entrée MIDI ne s'ouvre que dans une appli à la fois
    }
    if (opened != openedMidiInputs)
        juce::Logger::writeToLog ("MIDI : " + (opened.isEmpty() ? juce::String (fr ("aucune entrée ouverte")) : opened.joinIntoString (", ")));
    openedMidiInputs = opened;
    busyMidiInputs = busy;
}

std::vector<AppCore::MidiInputState> AppCore::getMidiInputStates() const
{
    std::vector<MidiInputState> r;
    for (auto& info : juce::MidiInput::getAvailableDevices())
    {
        MidiInputState s;
        s.name = info.name;
        s.identifier = info.identifier;
        s.userDisabled = midiDisabledNames.contains (info.name);
        s.open = deviceManager.isMidiInputDeviceEnabled (info.identifier);
        s.busy = ! s.open && busyMidiInputs.contains (info.identifier);
        r.push_back (s);
    }
    return r;
}

void AppCore::setMidiInputUserEnabled (const juce::MidiDeviceInfo& info, bool enabled)
{
    if (enabled) midiDisabledNames.removeString (info.name);
    else         midiDisabledNames.addIfNotAlreadyThere (info.name);
    deviceManager.setMidiInputDeviceEnabled (info.identifier, enabled);
    refreshMidiInputs();
}

juce::String AppCore::getMidiSummary (bool& ok) const
{
    ok = ! openedMidiInputs.isEmpty();
    if (openedMidiInputs.size() == 1)
    {
        auto n = openedMidiInputs[0];
        return n.length() > 12 ? n.substring (0, 11) + juce::String (juce::CharPointer_UTF8 ("\xe2\x80\xa6")) : n;
    }
    if (openedMidiInputs.size() > 1)
        return juce::String (openedMidiInputs.size()) + fr (" ctrl");
    return busyMidiInputs.isEmpty() ? fr ("aucun") : fr ("occupé");
}

void AppCore::logExtState (const juce::String& what, const juce::String& target, bool ok, const juce::String& status)
{
    // une ligne par changement d'état seulement (les relances toutes les 3 s ne remplissent pas le journal)
    // un refus d'ouverture peut venir de Windows lui-même : on vérifie le service audio (au plus toutes les 10 s)
    const auto now = juce::Time::getMillisecondCounter();
    if (ok && audioServiceProblem.isNotEmpty())
        audioServiceProblem.clear();
    else if (! ok && (audioServiceCheckedAt == 0 || now - audioServiceCheckedAt > 10000))
    {
        audioServiceCheckedAt = now;
        Activity::Scope act ("vérification du service audio Windows");
        const auto problem = AppRouting::checkAudioService();
        if (problem != audioServiceProblem && problem.isNotEmpty())
            juce::Logger::writeToLog (problem);
        audioServiceProblem = problem;
    }

    const auto line = what + " -> " + target + (ok ? juce::String (" : ouverte ") : juce::String (" : en attente ")) + status;
    auto& last = extLogState[what];
    if (last != line)
    {
        last = line;
        juce::Logger::writeToLog (line);
    }
}

void AppCore::noteDetectedInputs (const juce::String& deviceName, int numInputs)
{
    detectedInputs = numInputs;
    const int missing = getInputsPendingRestart();
    if (missing <= 0)
        return;

    // La console est dimensionnée au démarrage : on mémorise le nombre d'entrées et on propose de relancer.
    saveSession (getDefaultSessionFile());
    juce::Logger::writeToLog (fr ("Interface « ") + deviceName + " » : " + juce::String (numInputs)
                              + fr (" entrées, la console en affichera ") + juce::String (juce::jmin (numInputs, AudioEngine::maxChannels))
                              + fr (" au prochain lancement"));
    if (deviceName == lastWideDeviceNotice)
        return;
    lastWideDeviceNotice = deviceName;
    juce::MessageManager::callAsync ([deviceName, numInputs]
    {
        juce::AlertWindow::showMessageBoxAsync (
            juce::MessageBoxIconType::InfoIcon,
            fr ("Nouvelle interface audio"),
            fr ("« ") + deviceName + fr (" » a ") + juce::String (numInputs) + fr (" entrées.\n\n")
                + fr ("Redémarrez Diligence pour afficher ")
                + (numInputs > AudioEngine::maxChannels ? fr ("les ") + juce::String (AudioEngine::maxChannels) + fr (" premières voies (maximum actuel)")
                                                        : fr ("toutes les voies"))
                + fr (" dans la console. Vos réglages et votre routage sont conservés."));
    });
}

void AppCore::adaptProfileToDevice()
{
    auto* dev = deviceManager.getCurrentAudioDevice();
    if (dev == nullptr)
        return;

    // Profil connu (intégré ou fichier de profiles/) : noms des prises, paire Master, notes.
    if (const auto* known = ProfileRegistry::get().findForDevice (dev->getName()))
    {
        noteDetectedInputs (dev->getName(), known->numInputs());
        // Même identifiant (ex. TASCAM intégré remplacé par un JSON de profiles/) : on reprend le contenu du registre
        // (noms, notes…) sans toucher aux voies masquées par l'utilisateur.
        if (activeProfile.id == known->id)
        {
            activeProfile = *known;
            for (int i = known->numInputs(); i < engine.getNumChannels(); ++i)
                setStripHidden (i, true);   // console plus large que l'interface (lancement précédent sur une autre)
        }
        else
        {
            activeProfile = *known;
            for (int i = 0; i < engine.getNumChannels(); ++i)
                setStripHidden (i, i >= known->numInputs());
            juce::Logger::writeToLog (fr ("Interface « ") + dev->getName() + fr (" » : profil ") + known->displayName
                                      + " (" + known->status + ")");
        }
        return;
    }

    const auto key = "generic:" + dev->getName();
    if (activeProfile.id == key)
        return;

    const auto ins = dev->getInputChannelNames();
    const auto outs = dev->getOutputChannelNames();
    noteDetectedInputs (dev->getName(), ins.size());
    auto p = makeGenericProfile (engine.getNumChannels(), juce::jlimit (16, 64, outs.size()));
    for (int i = 0; i < p.inputs.size() && i < ins.size(); ++i)
        if (ins[i].isNotEmpty())
            p.inputs.getReference (i).name = ins[i];
    for (int i = 0; i < p.outputs.size() && i < outs.size(); ++i)
        if (outs[i].isNotEmpty())
            p.outputs.getReference (i).name = outs[i];
    p.id = key;
    p.displayName = dev->getName();
    p.asioNameHints = { dev->getName() };
    activeProfile = p;
    // La console n'affiche que les voies que l'interface possède vraiment (les autres sont masquées, réaffichables dans le mixeur).
    if (ins.size() > 0)
        for (int i = 0; i < engine.getNumChannels(); ++i)
            setStripHidden (i, i >= ins.size());
    juce::Logger::writeToLog (fr ("Interface « ") + dev->getName() + fr (" » : profil générique (")
                              + juce::String (ins.size()) + fr (" entrées, ") + juce::String (outs.size()) + " sorties)");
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

//==============================================================================
void AppCore::saveSession (const juce::File& file) const
{
    auto* root = new juce::DynamicObject();
    root->setProperty ("format", "diligence-session");
    root->setProperty ("version", 6);   // v6 : 16 entrées / sorties externes
    root->setProperty ("profile", profile.id);
    root->setProperty ("numStrips", engine.getNumChannels());
    root->setProperty ("consoleStrips", juce::jlimit (16, AudioEngine::maxChannels, detectedInputs > 0 ? detectedInputs : engine.getNumChannels()));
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
        juce::Array<juce::var> dis;
        for (auto& n : midiDisabledNames) dis.add (n);
        root->setProperty ("midiDisabled", dis);
    }
    root->setProperty ("windowsDefaultBefore", windowsDefaultBefore);
    {
        auto* vb = new juce::DynamicObject();
        juce::Array<juce::var> inN, outN;
        for (int i = 0; i < numVb; ++i)
        {
            inN.add (vbInNames[(size_t) i]);
            outN.add (vbOutNames[(size_t) i]);
        }
        vb->setProperty ("inNames", inN);
        vb->setProperty ("outNames", outN);
        // le patch est aussi gardé ici et renvoyé à chaque lancement du moteur
        juce::Array<juce::var> pts, online;
        for (auto& p : vbModel.getPoints())
        {
            auto* o = new juce::DynamicObject();
            o->setProperty ("si", p.slotIn);  o->setProperty ("i", p.in);
            o->setProperty ("so", p.slotOut); o->setProperty ("o", p.out);
            o->setProperty ("g", p.dBGain);
            pts.add (juce::var (o));
        }
        for (auto& slot : vbModel.getSlots())
            if (slot.online)
                online.add (slot.suid);
        if (vbModelReady)
        {
            vb->setProperty ("points", pts);
            vb->setProperty ("online", online);
            vb->setProperty ("onlineExplicit", true);
        }
        root->setProperty ("vbmatrix", juce::var (vb));
    }
    root->setProperty ("trayOnMinimise", trayOnMinimise);
    root->setProperty ("trayOnClose", trayOnClose);
    root->setProperty ("alignWindows", alignWindows);
    root->setProperty ("autoCheckUpdates", autoCheckUpdates);
    root->setProperty ("updateChannel", updateChannel == 1 ? "beta" : "stable");
    root->setProperty ("skippedUpdateVersion", skippedUpdateVersion);
    root->setProperty ("vaioRenameAsked", vaioRenameAsked);
    root->setProperty ("currentConfig", currentConfig);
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
    {
        auto m = v["matrix"];
        if ((int) v["version"] < 6 && m.isArray())
        {
            // v4-v5 : 8 entrées / sorties externes ; v6 : 16. Les indices qui suivent glissent de 16.
            constexpr int oldIns = 8, oldOuts = 8, added = 2 * (AudioEngine::numExtIns - oldIns);
            const int firstInputOld = 2 + AudioEngine::numBuses * 2 + oldIns * 2;
            const int firstOutputOld = AudioEngine::numBuses * 2 + oldOuts * 2;
            juce::Array<juce::var> fixed;
            for (auto& item : *m.getArray())
            {
                auto* o = new juce::DynamicObject();
                const int s = (int) item["src"], d = (int) item["dst"];
                o->setProperty ("src", s >= firstInputOld ? s + added : s);
                o->setProperty ("dst", d >= firstOutputOld ? d + 2 * (AudioEngine::numExtOuts - oldOuts) : d);
                o->setProperty ("gain", item["gain"]);
                fixed.add (juce::var (o));
            }
            m = fixed;
        }
        // Session enregistrée avec un autre nombre de voies (interface à plus de 16 entrées, #9)
        m = SessionMigration::remapMatrixForStripCount (m, (int) v.getProperty ("numStrips", 16), engine.getNumChannels());
        matrix.fromVar (m);
    }
    midi.fromVar (v["midi"]);

    if (auto* buses = v["busNames"].getArray())
        for (int b = 0; b < juce::jmin (buses->size(), AudioEngine::numBuses); ++b)
            engine.setBusName (b, (*buses)[b].toString());

    // Entrées / sorties externes : relancées par reconfigureBridges()
    if (auto* ins = v["extIns"].getArray())
        for (int a = 0; a < juce::jmin (ins->size(), AudioEngine::numExtIns); ++a)
        {
            extIns[(size_t) a].kind = (ExtInKind) juce::jlimit (0, 3, (int) (*ins)[a]["kind"]);
            extIns[(size_t) a].target = (*ins)[a]["target"].toString();
        }
    if (auto* outs = v["extOuts"].getArray())
        for (int o = 0; o < juce::jmin (outs->size(), AudioEngine::numExtOuts); ++o)
            extOuts[(size_t) o].deviceName = (*outs)[o].toString();
    externalConfigLoaded = v.hasProperty ("extOuts");

    infoView = (bool) v.getProperty ("infoView", false);
    matrixAuto = (bool) v.getProperty ("matrixAuto", true);
    if (windowsDefaultBefore.isEmpty())   // après un plantage : on sait toujours quoi remettre
        windowsDefaultBefore = v.getProperty ("windowsDefaultBefore", {}).toString();
    midiDisabledNames.clear();
    if (auto* dis = v["midiDisabled"].getArray())
        for (auto& n : *dis) midiDisabledNames.add (n.toString());
    if (auto* vb = v["vbmatrix"].getDynamicObject())
    {
        const auto inN = vb->getProperty ("inNames"), outN = vb->getProperty ("outNames");
        for (int i = 0; i < numVb; ++i)
        {
            vbInNames[(size_t) i] = inN[i].toString();
            vbOutNames[(size_t) i] = outN[i].toString();
        }
        if (auto* pts = vb->getProperty ("points").getArray())
        {
            sessionVbPoints.clear();
            for (auto& o : *pts)
            {
                MatrixModel::Point p;
                p.slotIn = o["si"].toString();  p.in = (int) o["i"];
                p.slotOut = o["so"].toString(); p.out = (int) o["o"];
                p.dBGain = (float) (double) o["g"];
                sessionVbPoints.push_back (p);
            }
            sessionVbOnline.clear();
            if (auto* on = vb->getProperty ("online").getArray())
                for (auto& n : *on)
                    sessionVbOnline.add (n.toString());
            sessionVbOnlineExplicit = (bool) vb->getProperty ("onlineExplicit");
            sessionHasVbPatch = true;
            if (vbModelReady)   // session chargée à la main, moteur déjà prêt : on renvoie la grille
            {
                applySessionVbPatch();
                MatrixEngine::sendPatch();
            }
        }
    }
    trayOnMinimise = (bool) v.getProperty ("trayOnMinimise", true);
    trayOnClose = (bool) v.getProperty ("trayOnClose", false);
    alignWindows = (bool) v.getProperty ("alignWindows", true);
    autoCheckUpdates = (bool) v.getProperty ("autoCheckUpdates", true);
    // Sans choix enregistré : une version bêta installée reste sur le canal bêta.
    updateChannel = v.getProperty ("updateChannel", AppInfo::isPrerelease() ? "beta" : "stable").toString() == "beta" ? 1 : 0;
    skippedUpdateVersion = v.getProperty ("skippedUpdateVersion", {}).toString();
    vaioRenameAsked = (bool) v.getProperty ("vaioRenameAsked", false);
    currentConfig = v.getProperty ("currentConfig", {}).toString();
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
