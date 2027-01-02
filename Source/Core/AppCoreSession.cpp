// AppCore, partie « Session » (voir AppCore.h). Sessions et configurations : profil de départ, enregistrement, lecture et migrations.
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

//==============================================================================
void AppCore::saveSession (const juce::File& file) const
{
    auto* root = new juce::DynamicObject();
    root->setProperty ("format", "diligence-session");
    root->setProperty ("version", 8);   // v8 : 64 bus, 16 entrées / sorties externes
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
    root->setProperty ("monitorOutputPair", engine.getMonitorOutputPair());
    {
        juce::Array<juce::var> obs;
        for (int b = 0; b < AudioEngine::numBuses; ++b)
            if (engine.isBusSentToObs (b))
                obs.add (b);
        root->setProperty ("obsBuses", obs);
    }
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
    const int ver = (int) v["version"];
    const bool matrixCompatible = ver >= 4;   // v4 : 8 bus, 8 entrées/sorties externes

    params.fromVar (v["params"]);
    if (matrixCompatible)
    {
        auto m = v["matrix"];
        if (ver < 8 && m.isArray())
        {
            // v4-v5 : 8 bus, 8 ext ; v6 : 8 bus, 16 ext ; v7 : 16 bus, 16 ext ; v8 : 64 bus, 16 ext
            const int oldBuses = ver < 7 ? 8 : 16;
            const int oldIns = ver < 6 ? 8 : AudioEngine::numExtIns;
            const int oldOuts = ver < 6 ? 8 : AudioEngine::numExtOuts;
            const int addedBusCh = 2 * (AudioEngine::numBuses - oldBuses);
            const int addedInCh = 2 * (AudioEngine::numExtIns - oldIns);
            const int addedOutCh = 2 * (AudioEngine::numExtOuts - oldOuts);

            const int firstExtInOld = 2 + oldBuses * 2;
            const int firstInputOld = firstExtInOld + oldIns * 2;
            const int firstExtOutOld = oldBuses * 2;
            const int firstOutputOld = firstExtOutOld + oldOuts * 2;

            juce::Array<juce::var> fixed;
            for (auto& item : *m.getArray())
            {
                auto* o = new juce::DynamicObject();
                int s = (int) item["src"], d = (int) item["dst"];
                if (s >= firstInputOld)       s += addedBusCh + addedInCh;
                else if (s >= firstExtInOld)  s += addedBusCh;
                if (d >= firstOutputOld)      d += addedBusCh + addedOutCh;
                else if (d >= firstExtOutOld) d += addedBusCh;
                o->setProperty ("src", s);
                o->setProperty ("dst", d);
                o->setProperty ("gain", item["gain"]);
                if (item.hasProperty ("dry"))  o->setProperty ("dry", item["dry"]);
                if (item.hasProperty ("mono")) o->setProperty ("mono", item["mono"]);
                if (item.hasProperty ("fx"))   o->setProperty ("fx", item["fx"]);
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
    engine.setMonitorOutputPair ((int) v.getProperty ("monitorOutputPair", 0));
    for (int b = 0; b < AudioEngine::numBuses; ++b)
        engine.setBusSendToObs (b, false);
    if (auto* obs = v["obsBuses"].getArray())
        for (auto& b : *obs)
            engine.setBusSendToObs ((int) b, true);
    hiddenStrips.fill (false);
    hiddenBuses.fill (false);
    if (ver < 8)
    {
        const int oldBuses = ver < 7 ? 8 : 16;
        for (int b = oldBuses; b < AudioEngine::numBuses; ++b)
            hiddenBuses[(size_t) b] = true;
    }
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
