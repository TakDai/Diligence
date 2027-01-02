#pragma once

#include <juce_audio_devices/juce_audio_devices.h>
#include <vector>
#include "../Core/Parameter.h"
#include "../Devices/DeviceProfile.h"
#include "../Dsp/ChannelStrip.h"
#include "../Dsp/FxUnit.h"
#include "../Routing/RoutingMatrix.h"
#include "../Bridge/ClockBridge.h"
#include "../Bridge/BusShare.h"

namespace diligence
{

/**
    Moteur audio temps réel.

    Flux du signal (équivalent DSP Mixer TASCAM + matrice VB-Audio) :

        Entrées ASIO 1..N ──► Tranches (trim, phase, chaîne FX, mute, fader)
                         │            │
                         │            └─ pan ─► Bus Master L/R (fader master)
                         ▼
        Sources de la matrice : [Master L, R] [Entrées brutes 1..N] [Tranches 1..N]
                         │
                         ▼
        Matrice de routage (gain par point) ──► Sorties ASIO 1..M

    Aucune allocation ni verrou dans audioDeviceIOCallbackWithContext.
*/
class AudioEngine : public juce::AudioIODeviceCallback
{
public:
    /** Thread message : libère les chaînes d'effets retirées pendant un callback bloqué, une fois ce callback fini. */
    void releaseRetiredRacks();

    static constexpr int maxChannels = 32;
    static constexpr int internalBlockSize = 2048;
    static constexpr int numBuses = 64;   // bus stéréo de routage (groupes dynamiques, seuls les actifs sont traités)
    static constexpr int numExtIns = 16;  // entrées externes stéréo : 1..8 = VBMatrix Out (fixes), 9..16 = autres micros / applis
    static constexpr int numExtOuts = 16; // sorties externes stéréo : 1..8 = VBMatrix In (fixes), 9..16 = casque, HDMI…

    AudioEngine (ParameterStore& store, RoutingMatrix& matrix, const DeviceProfile& profile);

    //==============================================================================
    void audioDeviceIOCallbackWithContext (const float* const* inputChannelData, int numInputChannels,
                                           float* const* outputChannelData, int numOutputChannels,
                                           int numSamples, const juce::AudioIODeviceCallbackContext& context) override;
    void audioDeviceAboutToStart (juce::AudioIODevice* device) override;
    void audioDeviceStopped() override;

    /** Préparation sans périphérique réel (appelée par audioDeviceAboutToStart, et par les tests). */
    void prepare (double sampleRate, int blockSize, const juce::BigInteger& activeInputs,
                  const juce::BigInteger& activeOutputs, const juce::StringArray& outputNames);

    //==============================================================================
    int getNumChannels() const noexcept                        { return numStrips; }
    ChannelStrip& getStrip (int i) noexcept                    { return strips[(size_t) i]; }
    const ChannelParams& getChannelParams (int i) const noexcept { return channelParams[(size_t) i]; }
    juce::String getChannelName (int i) const;

    //==============================================================================
    // Sources : [Master L,R] [Bus 1..B L,R] [Entrées externes 1..E L,R] [Entrées directes 1..N] [Tranches 1..N]
    int getNumSources() const noexcept                         { return 2 + numBuses * 2 + numExtIns * 2 + numStrips * 2; }
    juce::String getSourceName (int src) const;
    int sourceForMaster (int side) const noexcept              { return side; }
    int sourceForBus (int bus, int side) const noexcept        { return 2 + bus * 2 + side; }
    int sourceForExtIn (int slot, int side) const noexcept       { return 2 + numBuses * 2 + slot * 2 + side; }
    int sourceForInput (int ch) const noexcept                 { return 2 + numBuses * 2 + numExtIns * 2 + ch; }
    int sourceForStrip (int ch) const noexcept                 { return sourceForInput (numStrips) + ch; }
    bool isBusSource (int src) const noexcept                  { return src >= sourceForBus (0, 0) && src < sourceForExtIn (0, 0); }
    bool isExtInSource (int src) const noexcept                  { return src >= sourceForExtIn (0, 0) && src < sourceForInput (0); }

    // Destinations : [Entrées des bus 1..B L,R] [Sorties externes 1..E L,R] [Sorties physiques 1..M]
    int getNumDestinations() const noexcept                    { return destForOutput (numOutputs.load()); }
    int getNumOutputs() const noexcept                         { return numOutputs.load(); }
    juce::String getDestinationName (int dst) const;
    int destForBus (int bus, int side) const noexcept          { return bus * 2 + side; }
    int destForExtOut (int v, int side) const noexcept        { return numBuses * 2 + v * 2 + side; }
    int destForOutput (int out) const noexcept                 { return numBuses * 2 + numExtOuts * 2 + out; }
    bool isBusDestination (int dst) const noexcept             { return dst >= 0 && dst < numBuses * 2; }
    bool isExtOutDestination (int dst) const noexcept         { return dst >= destForExtOut (0, 0) && dst < destForOutput (0); }

    //==============================================================================
    // Chaînes d'effets (FX) : une par voie puis une par bus. Cible = voie (0..maxChannels-1) ou maxChannels + bus.
    static constexpr int numFxTargets = maxChannels + numBuses;
    static constexpr int fxTargetForBus (int bus) noexcept     { return maxChannels + bus; }

    /** Publie une nouvelle chaîne (thread message). Les effets doivent déjà être préparés (prepareFx).
        Attend que le fil audio ait lâché l'ancienne avant de rendre la main. */
    void setFxRack (int target, FxList units);
    /** Prépare un effet à la fréquence / taille de bloc actuelles (thread message, avant setFxRack). */
    void prepareFx (FxUnit& unit) const;
    /** Paramètres EQ / compresseur d'un bus (identifiants « bus1.eq.* », « bus1.comp.* »). */
    const ChannelParams& getBusFxParams (int bus) const noexcept { return busFxParams[(size_t) bus]; }

    //==============================================================================
    // Ponts vers d'autres horloges (thread message). Passer nullptr pour débrancher :
    // la fonction attend que le thread audio ait lâché l'ancien pont avant de rendre la main.
    void setExtInBridge (int slot, ClockBridge* bridge, const juce::String& name);
    void setExtOutBridge (int v, ClockBridge* bridge, const juce::String& name);
    /** Renomme une entrée (in = true) ou sortie externe sans toucher à son pont. */
    void setExtName (bool in, int slot, const juce::String& name)
    {
        if (in  && juce::isPositiveAndBelow (slot, numExtIns))  extInNames.set (slot, name);
        if (! in && juce::isPositiveAndBelow (slot, numExtOuts)) extOutNames.set (slot, name);
    }
    juce::String getExtInName (int slot) const                   { return extInNames[slot]; }
    juce::String getExtOutName (int v) const               { return extOutNames[v]; }
    int getCurrentBlockSize() const noexcept                   { return blockSize.load(); }

    /** Un bus ne peut pas alimenter un bus (pas de boucle). */
    bool isRoutable (int src, int dst) const noexcept          { return ! (isBusSource (src) && isBusDestination (dst)); }

    // Bus (thread message pour les noms)
    juce::String getBusName (int bus) const                    { return busNames[bus]; }
    void setBusName (int bus, const juce::String& name);

    /** Publie le son des bus dans la mémoire partagée lue par le plugin OBS (nullptr = arrêt). Thread message. */
    void setBusShare (busshare::Header* header);
    juce::StringArray getBusNames() const                      { return busNames; }
    Parameter& getBusFader (int bus) const noexcept            { return *busFader[(size_t) bus]; }
    Parameter& getBusMute (int bus) const noexcept             { return *busMute[(size_t) bus]; }

    /** Routage par défaut façon TASCAM : Master L/R → Out 1-2. */
    void applyDefaultRouting();

    float takeMasterPeak (int side) noexcept                   { return masterPeak[(size_t) side].exchange (0.0f); }
    float takeBusPeak (int bus, int side) noexcept             { return busPeak[(size_t) (bus * 2 + side)].exchange (0.0f); }
    float takeDestinationPeak (int dst) noexcept;

    /** Capture un instantané des crêtes une fois par image UI (évite que Console, Groupes, Grille et MegaDock se volent les crêtes). */
    void snapshotPeaks() noexcept;
    float getMasterPeak (int side) const noexcept              { return snapMasterPeak[(size_t) side]; }
    float getBusPeak (int bus, int side) const noexcept        { return juce::isPositiveAndBelow (bus, numBuses) ? snapBusPeak[(size_t) (bus * 2 + side)] : 0.0f; }
    float getDestinationPeak (int dst) const noexcept          { return juce::isPositiveAndBelow (dst, RoutingMatrix::maxDestinations) ? snapDestPeak[(size_t) dst] : 0.0f; }

    double getSampleRate() const noexcept                      { return sampleRate.load(); }
    bool isRunning() const noexcept                            { return running.load(); }

    Parameter& masterFader;
    Parameter& masterMute;

    // Retour casque très basse latence (Direct Monitor) : somme directe des entrées marquées MON vers une paire ASIO
    Parameter& monitorGain;
    Parameter& monitorMute;
    Parameter& monitorDim;     // -15 dB
    Parameter& monitorPreFx;   // ON = signal brut d'entrée (0 ms latence plugin), OFF = post-FX
    void setMonitorOutputPair (int pair) noexcept              { monitorOutputPair.store (pair, std::memory_order_relaxed); }
    int getMonitorOutputPair() const noexcept                  { return monitorOutputPair.load (std::memory_order_relaxed); }

    /** Active ou coupe l'envoi d'un groupe vers OBS (mémoire partagée BusShare) : plus d'attribution automatique. */
    void setBusSendToObs (int bus, bool on) noexcept
    {
        if (! juce::isPositiveAndBelow (bus, numBuses))
            return;
        busSendToObs[(size_t) bus].store (on, std::memory_order_relaxed);
        if (auto* h = busShare.load())
            if (bus < (int) busshare::maxBuses)
                h->buses[bus].active.store (on ? 1u : 0u, std::memory_order_release);
    }
    bool isBusSentToObs (int bus) const noexcept
    {
        return juce::isPositiveAndBelow (bus, numBuses)
            && busSendToObs[(size_t) bus].load (std::memory_order_relaxed);
    }

private:
    void processChunk (const float* const* in, int numIn, float* const* out, int numOut, int offset, int n) noexcept;

    ParameterStore& params;
    RoutingMatrix& matrix;
    const DeviceProfile& profile;

    const int numStrips;
    std::array<ChannelStrip, maxChannels> strips;
    std::array<ChannelParams, maxChannels> channelParams;

    juce::AudioBuffer<float> stripBuffer, masterBuffer, busBuffer;
    juce::AudioBuffer<float> stripFxBuffer, stripFxRightBuffer, stripFxMonoBuffer;   // voie après effets, avant fader (entrées brutes « avec effets »)
    juce::AudioBuffer<float> stripRightBuffer;   // côté droit d'une voie mono passée en stéréo par ses effets (plugin)
    juce::AudioBuffer<float> stripDryBuffer, busDryBuffer;
    juce::AudioBuffer<float> monoBuffer, monoDryBuffer;   // (G+D)/2 par source stéréo, pour les envois en mono   // copies « sans effets » (avant la chaîne, après trim / fader)
    std::array<Parameter*, numBuses> busFader {}, busMute {};
    std::array<ChannelParams, numBuses> busFxParams {};
    std::array<std::atomic<FxRack*>, numFxTargets> racks {};
    std::array<std::unique_ptr<FxRack>, numFxTargets> rackOwners;   // thread message
    std::array<float, numBuses> busGainSmoothed {};
    std::array<std::atomic<float>, numBuses * 2> busPeak {};
    juce::StringArray busNames;
    std::atomic<busshare::Header*> busShare { nullptr };
    std::array<std::atomic<bool>, numBuses> busSendToObs {};

    juce::AudioBuffer<float> extInBuffer, extOutBuffer;
    std::array<std::atomic<ClockBridge*>, numExtIns> extInBridges {};
    std::array<std::atomic<ClockBridge*>, numExtOuts> extOutBridges {};
    juce::StringArray extInNames, extOutNames;
    std::atomic<int> blockSize { 512 };
    // Numéro de passage du callback : impair pendant un callback, pair entre deux (#4).
    std::atomic<juce::uint64> callbackSeq { 0 };

    /** Attend qu'aucun callback commencé avant l'appel ne soit encore en cours.
        Renvoie faux (et le note dans le journal) si le thread audio est bloqué plus de timeoutMs. */
    bool waitForAudioThread (int timeoutMs = 2000) const;

    /** Chaînes d'effets retirées qu'un callback bloqué pourrait encore lire : libérées dès que c'est sûr. */
    std::vector<std::pair<juce::uint64, std::unique_ptr<FxRack>>> retiredRacks;   // thread message

    std::array<int, RoutingMatrix::maxSources> inputMap {};        // entrée physique → index dans le callback
    std::array<int, RoutingMatrix::maxDestinations> outputMap {};  // sortie physique (0..M-1) → index dans le callback
    juce::StringArray deviceOutputNames;

    std::atomic<int> numOutputs { 0 };
    std::atomic<double> sampleRate { 48000.0 };
    std::atomic<bool> running { false };

    float masterGainSmoothed = 0.0f;
    std::atomic<int> monitorOutputPair { 0 };
    std::array<float, maxChannels> monitorStripGainSmoothed {};
    std::array<std::atomic<float>, 2> masterPeak {};
    std::array<std::atomic<float>, RoutingMatrix::maxDestinations> destPeak {};
    std::array<float, 2> snapMasterPeak {};
    std::array<float, numBuses * 2> snapBusPeak {};
    std::array<float, RoutingMatrix::maxDestinations> snapDestPeak {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AudioEngine)
};

} // namespace diligence
