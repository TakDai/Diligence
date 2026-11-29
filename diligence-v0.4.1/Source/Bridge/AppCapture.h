#pragma once

#include "ClockBridge.h"
#include <memory>

namespace diligence
{

/** Une appli Windows qui produit actuellement du son. */
struct AudioAppInfo
{
    juce::uint32 pid = 0;
    juce::String name;
};

/**
    Capture du son d'une appli Windows précise (Discord, navigateur, jeu…) sans pilote
    virtuel, grâce à la « capture de processus » WASAPI (Windows 10 2004 / build 19041 et +).
    Le son capturé est poussé dans un ClockBridge, lu ensuite par le moteur ASIO.

    Hors Windows, cette classe ne fait rien (listAudioApps() renvoie une liste vide).
*/
class AppCapture
{
public:
    explicit AppCapture (ClockBridge& bridge);
    ~AppCapture();

    /** Applis ayant une session audio ouverte, sur toutes les sorties actives. */
    static juce::Array<AudioAppInfo> listAudioApps();

    /** Démarre la capture de l'appli `pid` (et de ses sous-processus), au format float stéréo `sampleRate`. */
    bool start (juce::uint32 pid, const juce::String& appName, double sampleRate);
    void stop();

    bool isRunning() const;
    juce::uint32 getPid() const noexcept       { return pid; }
    juce::String getAppName() const            { return appName; }
    juce::String getLastError() const;

    static bool isSupported();

private:
    struct Impl;
    std::unique_ptr<Impl> impl;
    ClockBridge& bridge;
    juce::uint32 pid = 0;
    juce::String appName;
};

} // namespace diligence
