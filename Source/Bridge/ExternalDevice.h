#pragma once

#include <juce_audio_devices/juce_audio_devices.h>
#include "ClockBridge.h"
#include "Vban.h"
#include "DawBridge.h"

namespace diligence
{

/**
    Périphérique audio Windows ouvert À CÔTÉ de l'ASIO de la TASCAM (équivalent des
    points d'entrée/sortie de VB-Matrix) : VB-Cable, micro USB, sortie HDMI, carte son
    intégrée, casque Bluetooth…

    Ouvert en WASAPI partagé (« Windows Audio »), il garde sa propre horloge ; le
    ClockBridge compense la dérive avec l'horloge de la TASCAM.
      - Entrée  : le périphérique écrit dans le pont, le moteur ASIO le lit.
      - Sortie  : le moteur ASIO écrit dans le pont, le périphérique le lit.
*/
class ExternalDevice : private juce::AudioIODeviceCallback
{
public:
    explicit ExternalDevice (ClockBridge& bridge);
    ~ExternalDevice() override;

    /** Type de périphérique utilisé pour les entrées/sorties externes (WASAPI partagé sous Windows). */
    static juce::AudioIODeviceType* findType (juce::AudioDeviceManager& dm);

    /** Relit la liste des périphériques de Windows (bouton « Actualiser ») ; sinon elle se met à jour toute seule. */
    static void rescan (juce::AudioDeviceManager& dm);

    /** Noms des périphériques disponibles (entrées ou sorties). */
    static juce::StringArray listDevices (juce::AudioDeviceManager& dm, bool inputs);

    /** Premier périphérique dont le nom contient `fragment` (ex. "CABLE Input"). */
    static juce::String findDevice (juce::AudioDeviceManager& dm, bool inputs, const juce::String& fragment);

    /** Ouvre le périphérique et prépare le pont. Le moteur ne doit pas utiliser le pont pendant l'appel. */
    bool open (juce::AudioDeviceManager& dm, const juce::String& deviceName, bool isInput, double engineRate, int engineBlock);
    void close();

    bool isOpen() const noexcept              { return (device != nullptr && device->isPlaying()) || (vban != nullptr && vban->isRunning()) || (daw != nullptr && daw->isRunning()); }
    juce::String getStatus() const            { return daw != nullptr ? daw->getStatus() : (vban != nullptr ? vban->getStatus() : status); }
    juce::String getDeviceName() const        { return name; }

private:
    void audioDeviceIOCallbackWithContext (const float* const* in, int numIn, float* const* out, int numOut, int n,
                                           const juce::AudioIODeviceCallbackContext&) override;
    void audioDeviceAboutToStart (juce::AudioIODevice*) override {}
    void audioDeviceStopped() override {}

    ClockBridge& bridge;
    std::unique_ptr<juce::AudioIODevice> device;
    std::unique_ptr<Vban::Session> vban;
    std::unique_ptr<DawBridge::Session> daw;   // pont « Diligence ASIO » vers Ableton / DAW   // point d'accès VBAN réseau au lieu d'une carte son
    juce::String name, status { "Libre" };
    bool input = false;
};

} // namespace diligence
