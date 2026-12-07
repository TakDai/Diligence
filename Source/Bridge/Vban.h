#pragma once

#include <juce_core/juce_core.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include "ClockBridge.h"

namespace diligence
{

/**
    VBAN natif (flux audio PCM sur UDP, protocole de VB-Audio) : Diligence reçoit et émet directement,
    sans VB-Matrix ni Voicemeeter. Compatible avec VBAN Receptor/Talkie, Voicemeeter, VB-Matrix, OBS (plugin VBAN)…

    Les points d'accès VBAN apparaissent comme des « périphériques » dans toutes les listes d'entrées / sorties :
      « VBAN IN  :6980/Stream1 »             reçoit le flux « Stream1 » sur le port UDP 6980 (« * » = n'importe quel nom)
      « VBAN OUT 192.168.1.20:6980/Stream1 » envoie vers cette adresse
    La liste est éditable dans Paramètres → VBAN réseau.
*/
namespace Vban
{
    struct Packet
    {
        juce::String stream;
        int sampleRate = 0, numSamples = 0, numChannels = 0, dataType = 0;
        const uint8_t* payload = nullptr;
        int payloadBytes = 0;
        uint32_t counter = 0;
    };

    /** Lit l'en-tête de 28 octets d'un paquet audio PCM. Faux si ce n'est pas du VBAN audio exploitable. */
    bool parsePacket (const void* data, int size, Packet& out);

    /** Convertit les 2 premiers canaux (mono : copié à droite) d'un paquet en flottants. Renvoie le nombre d'échantillons. */
    int decodeStereo (const Packet& p, float* left, float* right, int maxSamples);

    /** Construit un paquet audio int16 stéréo. Faux si la fréquence n'est pas une fréquence VBAN. */
    bool buildPacket (juce::MemoryBlock& out, const juce::String& stream, int sampleRate, const float* left, const float* right,
                      int numSamples, uint32_t counter);

    int sampleRateIndex (int sampleRate);   // -1 si inconnue

    struct Endpoint
    {
        bool input = true;
        juce::String host;       // sortie : adresse de destination
        int port = 6980;
        juce::String stream = "Stream1";
        juce::String name() const;                       // « VBAN IN  :6980/Stream1 »
        static bool parse (const juce::String& deviceName, Endpoint& out);
    };

    inline bool isVbanName (const juce::String& n) { return n.startsWith ("VBAN IN ") || n.startsWith ("VBAN OUT "); }

    /** Liste éditable (une ligne par point d'accès : « in 6980 Stream1 » ou « out 192.168.1.20 6980 Stream1 »). */
    juce::String defaultConfigText();
    juce::String getConfigText();
    void setConfigText (const juce::String& text);
    juce::StringArray listDevices (bool inputs);   // noms, prêts pour les listes de périphériques
    std::vector<Endpoint> getEntries();
    void setEntries (const std::vector<Endpoint>& entries);
    juce::StringArray localIpAddresses();

    /** Filtrage VBAN en réception : whitelist (si non vide, seuls ces IP/flux passent) et blacklist (toujours bloqués). */
    juce::StringArray getWhitelist();
    juce::StringArray getBlacklist();
    void setFilterLists (const juce::StringArray& whitelist, const juce::StringArray& blacklist);
    /** Vrai si un paquet venant de `senderIp` avec le nom `stream` est autorisé par la whitelist / blacklist. */
    bool isPacketAllowed (const juce::String& senderIp, const juce::String& stream,
                          const juce::StringArray& whitelist, const juce::StringArray& blacklist);

    /** Une réception ou une émission en cours. Même rôle qu'un périphérique audio : alimente / lit un ClockBridge. */
    class Session : private juce::Thread
    {
    public:
        Session (ClockBridge& b, const Endpoint& e, double engineRate, int engineBlock);
        ~Session() override;
        bool start();          // faux si le port est pris
        void stop();
        bool isRunning() const    { return isThreadRunning(); }
        juce::String getStatus() const;

    private:
        void run() override;
        void runReceive();
        void runSend();

        ClockBridge& bridge;
        Endpoint ep;
        double engineRate;
        int engineBlock;
        std::unique_ptr<juce::DatagramSocket> socket;
        std::atomic<int> packets { 0 }, blocked { 0 }, streamRate { 0 };
        std::atomic<bool> bindFailed { false };
    };
}

} // namespace diligence
