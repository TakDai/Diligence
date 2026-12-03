// AppCore, partie « VbMatrix » (voir AppCore.h). VB-Matrix : slots VAIO / VASIO, noms, patch et synchronisation avec le moteur VB-Audio.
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


} // namespace diligence
