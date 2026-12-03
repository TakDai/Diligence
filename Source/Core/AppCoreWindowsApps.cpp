// AppCore, partie « WindowsApps » (voir AppCore.h). Applis Windows : capture du son de chaque appli, sortie des applis, sons système, alignement de Windows, entrées externes.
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


} // namespace diligence
