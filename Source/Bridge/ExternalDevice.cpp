#include "ExternalDevice.h"
#include "../Core/Text.h"

namespace diligence
{

ExternalDevice::ExternalDevice (ClockBridge& b) : bridge (b) {}

ExternalDevice::~ExternalDevice() { close(); }

juce::AudioIODeviceType* ExternalDevice::findType (juce::AudioDeviceManager& dm)
{
    // WASAPI partagé en priorité : il cohabite avec l'ASIO et avec les autres applis.
    for (auto* t : dm.getAvailableDeviceTypes())
        if (t->getTypeName() == "Windows Audio")
            return t;

    // Hors Windows (tests) : premier type qui n'est pas l'ASIO.
    for (auto* t : dm.getAvailableDeviceTypes())
        if (t->getTypeName() != "ASIO" && t->getTypeName() != "Windows Audio (Exclusive Mode)")
            return t;

    return nullptr;
}

namespace
{
    // Un scan WASAPI ouvre chaque périphérique de Windows (des dizaines de ms) : on ne le fait qu'une fois,
    // ensuite JUCE tient la liste à jour tout seul (notifications de Windows : branché, débranché, renommé).
    juce::Array<juce::AudioIODeviceType*> scannedTypes;

    void ensureScanned (juce::AudioIODeviceType* t, bool force = false)
    {
        if (force || ! scannedTypes.contains (t))
        {
            t->scanForDevices();
            scannedTypes.addIfNotAlreadyThere (t);
        }
    }
}

void ExternalDevice::rescan (juce::AudioDeviceManager& dm)
{
    if (auto* t = findType (dm))
        ensureScanned (t, true);
}

juce::StringArray ExternalDevice::listDevices (juce::AudioDeviceManager& dm, bool inputs)
{
    juce::StringArray names;
    if (auto* t = findType (dm))
    {
        ensureScanned (t);
        names = t->getDeviceNames (inputs);
    }
    names.addArray (DawBridge::listDevices (inputs));   // pilote virtuel « Diligence ASIO » (Ableton / DAW)
    names.addArray (Vban::listDevices (inputs));   // points d'accès VBAN réseau (Paramètres → VBAN réseau)
    return names;
}

juce::String ExternalDevice::findDevice (juce::AudioDeviceManager& dm, bool inputs, const juce::String& fragment)
{
    for (auto& n : listDevices (dm, inputs))
        if (n.containsIgnoreCase (fragment))
            return n;
    return {};
}

bool ExternalDevice::open (juce::AudioDeviceManager& dm, const juce::String& deviceName, bool isInput, double engineRate, int engineBlock)
{
    close();
    name = deviceName;
    input = isInput;

    if (bool dawIn = false; true)
    {
        int dawPair = 0;
        if (DawBridge::parseEndpoint (deviceName, dawIn, dawPair) && dawIn == isInput)
        {
            daw = std::make_unique<DawBridge::Session> (bridge, isInput, dawPair, engineRate, engineBlock);
            if (daw->start())
                return true;
            status = fr ("Erreur d'ouverture de Diligence ASIO");
            return false;
        }
    }

    if (Vban::Endpoint ep; Vban::Endpoint::parse (deviceName, ep) && ep.input == isInput)
    {
        vban = std::make_unique<Vban::Session> (bridge, ep, engineRate, engineBlock);
        if (vban->start())
            return true;
        status = vban->getStatus();
        return false;
    }

    auto* type = findType (dm);
    if (type == nullptr || deviceName.isEmpty())
    {
        status = fr ("Aucun périphérique");
        return false;
    }

    ensureScanned (type);
    if (! type->getDeviceNames (isInput).contains (deviceName))
    {
        status = deviceName + fr (" : non branché");
        return false;
    }

    // Chaque endpoint Windows est ouvert à SA fréquence (format de mixage de Windows : souvent 48 kHz, 24 bits),
    // quelle que soit celle du moteur (44,1 kHz…) : le ClockBridge convertit. Un appareil neuf à chaque essai.
    juce::StringArray errors;
    juce::String nativeInfo;
    auto attempt = [&] (double rate, const juce::BigInteger& chans) -> bool
    {
        device.reset (isInput ? type->createDevice ({}, deviceName) : type->createDevice (deviceName, {}));
        if (device == nullptr)
        {
            errors.addIfNotAlreadyThere (fr ("création impossible"));
            return false;
        }
        if (nativeInfo.isEmpty())
        {
            juce::StringArray rates;
            for (auto r : device->getAvailableSampleRates())
                rates.add (juce::String (r / 1000.0, 1));
            nativeInfo = juce::String (isInput ? device->getInputChannelNames().size() : device->getOutputChannelNames().size())
                       + " canaux, " + (rates.isEmpty() ? juce::String ("?") : rates.joinIntoString ("/")) + " kHz";
        }
        const juce::BigInteger none;
        const auto err = device->open (isInput ? chans : none, isInput ? none : chans, rate, 0);
        if (err.isEmpty())
            return true;
        errors.addIfNotAlreadyThere ((rate > 0 ? juce::String (rate / 1000.0, 1) + " kHz" : juce::String ("natif")) + " : " + err);
        device.reset();
        return false;
    };

    juce::BigInteger stereo, mono;
    stereo.setRange (0, 2, true);
    mono.setBit (0);

    // Chaque essai crée un appareil WASAPI (Windows interroge tous ses formats) : trois essais au plus,
    // sinon un périphérique qui refuse fige l'interface.
    bool ok = attempt (0.0, stereo);   // 0 = fréquence native de l'endpoint
    if (! ok && engineRate > 0)
        ok = attempt (engineRate, stereo);
    if (! ok)
        ok = attempt (0.0, mono);   // endpoint mono

    if (! ok)
    {
        status = deviceName + " : " + errors.joinIntoString (" ; ") + (nativeInfo.isNotEmpty() ? " (" + nativeInfo + ")" : juce::String());
        return false;
    }

    const int devBlock = device->getCurrentBufferSizeSamples();
    const double devRate = device->getCurrentSampleRate();
    const int maxBlock = juce::jmax (2048, devBlock, engineBlock);
    const int target = devBlock * 2 + engineBlock * 2 + 128;

    if (isInput) bridge.prepare (devRate, engineRate, maxBlock, target);   // périphérique → moteur
    else         bridge.prepare (engineRate, devRate, maxBlock, target);   // moteur → périphérique

    device->start (this);
    status = juce::String (devRate / 1000.0, 1) + " kHz, " + juce::String (devBlock) + fr (" éch.");
    return true;
}

void ExternalDevice::close()
{
    if (daw != nullptr)
    {
        daw->stop();
        daw.reset();
    }
    if (vban != nullptr)
    {
        vban->stop();
        vban.reset();
    }
    if (device != nullptr)
    {
        device->stop();
        device->close();
        device.reset();
    }
    status = "Libre";
}

void ExternalDevice::audioDeviceIOCallbackWithContext (const float* const* in, int numIn, float* const* out, int numOut, int n,
                                                       const juce::AudioIODeviceCallbackContext&)
{
    for (int i = 0; i < numOut; ++i)
        if (out[i] != nullptr)
            juce::FloatVectorOperations::clear (out[i], n);

    if (input)
    {
        if (numIn >= 1 && in[0] != nullptr)
            bridge.push (in[0], numIn >= 2 ? in[1] : nullptr, n);   // mono → copié à droite
        return;
    }

    if (numOut >= 2 && out[0] != nullptr && out[1] != nullptr)
        bridge.pull (out[0], out[1], n);
}

} // namespace diligence
