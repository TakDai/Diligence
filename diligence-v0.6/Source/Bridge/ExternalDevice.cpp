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

juce::StringArray ExternalDevice::listDevices (juce::AudioDeviceManager& dm, bool inputs)
{
    if (auto* t = findType (dm))
    {
        t->scanForDevices();
        return t->getDeviceNames (inputs);
    }
    return {};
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

    auto* type = findType (dm);
    if (type == nullptr || deviceName.isEmpty())
    {
        status = fr ("Aucun périphérique");
        return false;
    }

    type->scanForDevices();
    if (! type->getDeviceNames (isInput).contains (deviceName))
    {
        status = deviceName + fr (" : non branché");
        return false;
    }

    device.reset (isInput ? type->createDevice ({}, deviceName) : type->createDevice (deviceName, {}));
    if (device == nullptr)
    {
        status = fr ("Impossible d'ouvrir ") + deviceName;
        return false;
    }

    juce::BigInteger chans;
    chans.setRange (0, 2, true);
    const juce::BigInteger none;

    // Même fréquence que le moteur si possible (pas de conversion), sinon celle du périphérique.
    auto err = device->open (isInput ? chans : none, isInput ? none : chans, engineRate, 0);
    if (err.isNotEmpty())
        err = device->open (isInput ? chans : none, isInput ? none : chans, 0.0, 0);

    if (err.isNotEmpty())
    {
        status = deviceName + " : " + err;
        device.reset();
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
