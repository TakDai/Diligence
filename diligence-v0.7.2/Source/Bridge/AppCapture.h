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

    /** Démarre la capture de tout le son de Windows, sauf celui de Diligence (pas de boucle). */
    bool startSystem (double sampleRate);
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

/** Une session audio Windows (une appli, ou les sons système de Windows). */
struct AudioSessionInfo
{
    juce::uint32 pid = 0;
    juce::String name;
    bool isSystemSounds = false;
};

/**
    Sortie Windows de chaque appli (comme « Volume des applis et préférences de périphérique » de Windows).
    Utilise l'interface interne de Windows « AudioPolicyConfig » (non documentée, la même qu'EarTrumpet) :
    Windows mémorise ensuite le choix pour cette appli.
*/
namespace AppRouting
{
    bool isSupported();
    /** Toutes les sessions audio (applis + sons système), une entrée par processus. */
    juce::Array<AudioSessionInfo> listSessions();
    /** Envoie le son du processus vers ce périphérique de sortie (nom Windows) ; vide = sortie par défaut.
        Renvoie un message d'erreur, vide si tout va bien. */
    juce::String setOutput (juce::uint32 pid, const juce::String& deviceName);
    /** Sortie choisie pour ce processus (nom Windows), vide = sortie par défaut. */
    juce::String getOutput (juce::uint32 pid);
    /** Nom affiché pour les sons système de Windows. */
    inline juce::String systemSoundsName() { return juce::String (juce::CharPointer_UTF8 ("Sons syst\xc3\xa8me de Windows")); }
}

} // namespace diligence
