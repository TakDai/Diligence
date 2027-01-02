// AppCore, partie « Devices » (voir AppCore.h). Périphériques : envois vers les sorties, sorties externes, interfaces secondaires, service audio, MIDI, profil de l'interface.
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
    if (engine.isBusSentToObs (bus))
        parts.add ("OBS");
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
    return n.length() > 44 ? n.substring (0, 43) + juce::String (juce::CharPointer_UTF8 ("\xe2\x80\xa6")) : n;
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


} // namespace diligence
