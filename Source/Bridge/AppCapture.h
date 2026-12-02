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
    /** Écoute une sortie Windows (loopback) : tout ce que les applis y jouent, sans pilote ni VB-Matrix. */
    bool startEndpoint (const juce::String& renderDeviceName, double sampleRate);
    void stop();

    bool isRunning() const;
    /** Échantillons reçus depuis le démarrage, et crête depuis le dernier appel : pour vérifier que le son arrive. */
    juce::uint64 getFramesReceived() const;
    float takePeak();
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
    /** Applis ouvertes avec une fenêtre (même si elles n'ont pas encore joué de son), une entrée par processus. */
    juce::Array<AudioSessionInfo> listWindowApps();
    /** Pour chaque PID, le processus le plus haut de son arbre qui porte le même exécutable (Discord, navigateurs :
        un processus principal et beaucoup d'enfants). Capturer cette racine avec ses enfants prend tout le son de l'appli. */
    juce::Array<juce::uint32> rootProcesses (const juce::Array<juce::uint32>& pids);

    /** Un périphérique VB-Matrix VAIO vu par Windows. `name` = nom tel que Diligence (JUCE) l'affiche, numéros de
        doublon compris ; `key` = référence stable du pilote (filtre et broche) qui donne l'ordre des VAIO même quand
        Windows a perdu leur nom (« Haut-parleurs (VB-Audio Matrix VAIO) » ×4) ; `number` = n de « VBMatrix In/Out n »
        si le nom est encore là, 0 sinon. */
    struct VaioEndpoint { juce::String id, name, friendlyName, key; int number = 0; };
    juce::Array<VaioEndpoint> listVaioEndpoints (bool render);
    /** Renomme un périphérique dans Windows (nom affiché dans Son). Il faut les droits administrateur. */
    juce::String renameEndpoint (const juce::String& endpointId, const juce::String& newDescription);
    bool isElevated();
    /** Relance Diligence en administrateur pour ces renommages (« id=nom » séparés par « | ») et attend la fin.
        Renvoie vide si c'est fait, sinon la raison (refusé par l'utilisateur…). Bloquant : hors fil de l'interface. */
    juce::String renameEndpointsElevated (const juce::StringArray& idEqualsName);
    /** Sortie choisie pour ce processus (nom Windows), vide = sortie par défaut. */
    juce::String getOutput (juce::uint32 pid);
    /** Sortie par défaut de Windows (nom Windows). Les sons système la suivent toujours : Windows ne permet pas de
        les envoyer ailleurs. Renvoie un message d'erreur, vide si tout va bien. */
    juce::String setDefaultOutput (const juce::String& deviceName);
    juce::String getDefaultOutput();
    /** Vérifie le service audio de Windows (ouverture partagée de la sortie par défaut).
        Renvoie un message clair s'il est en panne (0x800706CC, AUDCLNT_E_SERVICE_NOT_RUNNING…), vide sinon. */
    juce::String checkAudioService();
    /** Redémarre les services AudioEndpointBuilder + Audiosrv (demande une autorisation UAC). Bloquant : appeler hors fil UI. */
    juce::String restartAudioService();

    struct AlignReport { juce::StringArray changed, failed; };
    /** Aligne Windows sur Diligence, sans ouvrir le panneau Son : pour chaque périphérique actif dont le nom contient
        un des `formatFilters`, « Format par défaut » à `sampleRate` (canaux et bits conservés) ; pour ceux de
        `volumeFilters`, volume Windows à 100 % et son non coupé (un pont doit être transparent). */
    AlignReport alignEndpoints (int sampleRate, const juce::StringArray& formatFilters, const juce::StringArray& volumeFilters);
    /** Nom affiché pour les sons système de Windows. */
    inline juce::String systemSoundsName() { return juce::String (juce::CharPointer_UTF8 ("Sons syst\xc3\xa8me de Windows")); }
}

} // namespace diligence
