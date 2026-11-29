#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "Parameter.h"
#include "../Devices/DeviceProfile.h"
#include "../Routing/RoutingMatrix.h"
#include "../Audio/AudioEngine.h"
#include "../Midi/MidiMapper.h"
#include "../Bridge/AppCapture.h"
#include "../Bridge/ExternalDevice.h"
#include "../Dsp/PluginUnit.h"

namespace diligence
{

/**
    Cœur de l'application : possède les paramètres, la matrice, le moteur audio,
    le mappeur MIDI et le gestionnaire de périphériques. Indépendant de l'UI.
*/
class AppCore : private juce::ChangeListener
{
public:
    AppCore();
    ~AppCore() override;

    /** Ouvre l'ASIO de la Tascam si possible (sinon le dernier périphérique utilisé). */
    void initialiseAudio();

    void saveSession (const juce::File& file) const;
    bool loadSession (const juce::File& file);
    static juce::File getDefaultSessionFile();

    /** Ouvre toutes les entrées MIDI disponibles et les relie au mappeur. */
    void refreshMidiInputs();

    juce::String getStatusText() const;

    //==============================================================================
    // Réglages de l'interface, sans passer par le Settings Panel
    juce::Array<int> getAvailableBufferSizes() const;
    juce::Array<double> getAvailableSampleRates() const;
    /** Vrai si le pilote n'accepte qu'une seule taille : elle se change alors dans son propre panneau. */
    bool isBufferSizeLockedByDriver() const;
    /** Renvoie un message d'erreur, vide si tout va bien. */
    juce::String setBufferSize (int samples);
    juce::String setSampleRate (double rate);
    bool hasDriverPanel() const;
    void showDriverPanel();
    /** Rapport de diagnostic du pilote (voir DriverProbe), aussi écrit dans le dossier de session. */
    juce::String runDriverDiagnostic();

    //==============================================================================
    // Entrées / sorties externes (équivalent VB-Matrix)
    enum class ExtInKind { None = 0, App = 1, Device = 2 };

    /** Cible spéciale d'une entrée « App » : tout le son de Windows sauf Diligence. */
    static juce::String systemSoundTarget()            { return juce::String (juce::CharPointer_UTF8 ("Son de Windows (tout)")); }

    /** Entrée externe : son d'une appli (nom d'exécutable) ou périphérique d'entrée Windows. */
    void setExtIn (int slot, ExtInKind kind, const juce::String& target);
    ExtInKind getExtInKind (int slot) const            { return extIns[(size_t) slot].kind; }
    juce::String getExtInTarget (int slot) const       { return extIns[(size_t) slot].target; }
    juce::String getExtInStatus (int slot) const;

    /** Sortie externe : périphérique de sortie Windows (VB-Cable, carte intégrée, HDMI…). */
    void setExtOut (int slot, const juce::String& deviceName);
    juce::String getExtOutDevice (int slot) const      { return extOuts[(size_t) slot].deviceName; }
    juce::String getExtOutStatus (int slot) const;

    //==============================================================================
    // VB-Matrix fixe : entrée Windows n = « VBMatrix Out n », sortie Windows n = « VBMatrix In n » (n = 1..8),
    // plus le patch interne de VB-Matrix « ce In va dans cette Out », piloté par Diligence.
    static constexpr int numVb = 8;

    /** Vrai si VB-Matrix est installé : les 8 entrées / sorties Windows lui sont réservées, dans l'ordre. */
    bool isVbFixed() const noexcept                    { return vbFixed; }
    /** Nom donné par l'utilisateur à VBMatrix In n / Out n (index 0..7), vide = nom d'origine. */
    juce::String getVbInName (int i) const             { return vbInNames[(size_t) i]; }
    juce::String getVbOutName (int i) const            { return vbOutNames[(size_t) i]; }
    void setVbInName (int i, const juce::String& n);
    void setVbOutName (int i, const juce::String& n);
    /** Libellé affiché : « Discord (In 2) » ou « VBMatrix In 2 ». */
    juce::String vbInLabel (int i) const;
    juce::String vbOutLabel (int i) const;
    /** Patch de VB-Matrix : VBMatrix In i → VBMatrix Out o (index 0..7). Par défaut In n → Out n. */
    bool isVbPatched (int in, int out) const noexcept  { return vbPatch[(size_t) in][(size_t) out]; }
    void setVbPatched (int in, int out, bool on);
    /** Préfixe du slot VB-Matrix dans ses commandes (« VAIO » → VAIO1..VAIO8). */
    juce::String getVbSlotPrefix() const               { return vbSlotPrefix; }
    void setVbSlotPrefix (const juce::String& p)       { vbSlotPrefix = p.trim().isEmpty() ? juce::String ("VAIO") : p.trim(); sendVbPatch(); }
    /** Renvoie tout le patch à VB-Matrix (au démarrage, après un changement). */
    void sendVbPatch() const;

    //==============================================================================
    // « Envoyer vers » d'un bus : raccourcis au-dessus de la matrice (thread message)

    /** Le bus alimente-t-il la paire de sorties physiques `pair` (0 = Out 1-2) ? */
    bool isBusSentToOutputPair (int bus, int pair) const;
    void setBusSentToOutputPair (int bus, int pair, bool on);

    /** Le bus alimente-t-il le périphérique Windows `deviceName` (via une sortie externe) ? */
    bool isBusSentToDevice (int bus, const juce::String& deviceName) const;
    /** Branche / débranche : prend une sortie externe libre si besoin, la libère quand plus rien n'y va.
        Renvoie un message d'erreur, vide si tout va bien. */
    juce::String setBusSentToDevice (int bus, const juce::String& deviceName, bool on);

    /** Mêmes raccourcis pour n'importe quelle source stéréo (srcL, srcR ; mono : srcL == srcR). */
    bool isSourceSentToDevice (int srcL, int srcR, const juce::String& deviceName) const;
    juce::String setSourceSentToDevice (int srcL, int srcR, const juce::String& deviceName, bool on);
    bool isSourceSentToOutputPair (int srcL, int srcR, int pair) const;
    void setSourceSentToOutputPair (int srcL, int srcR, int pair, bool on);
    /** Sortie externe qui sert ce périphérique, -1 si aucune. */
    int extOutSlotFor (const juce::String& deviceName) const;

    /** Voies / groupes masqués sur la page CONSOLE (affichage seulement, le son continue). Sauvé dans la session. */
    bool isStripHidden (int ch) const noexcept         { return juce::isPositiveAndBelow (ch, AudioEngine::maxChannels) && hiddenStrips[(size_t) ch]; }
    void setStripHidden (int ch, bool h)               { if (juce::isPositiveAndBelow (ch, AudioEngine::maxChannels)) { hiddenStrips[(size_t) ch] = h; ++layoutSerial; } }
    bool isBusHidden (int b) const noexcept            { return juce::isPositiveAndBelow (b, AudioEngine::numBuses) && hiddenBuses[(size_t) b]; }
    void setBusHidden (int b, bool h)                  { if (juce::isPositiveAndBelow (b, AudioEngine::numBuses)) { hiddenBuses[(size_t) b] = h; ++layoutSerial; } }
    int getLayoutSerial() const noexcept               { return layoutSerial; }

    /** Aide au survol (barre d'infos en bas de la fenêtre, comme l'Info View d'Ableton). Désactivée par défaut. */
    /** Diligence lance VB-Matrix caché au démarrage, relie In n → Out n, et le ferme en quittant. Sauvé dans la session. */
    bool isMatrixAutoEnabled() const noexcept          { return matrixAuto; }
    void setMatrixAutoEnabled (bool on);

    /** Boutons réduire / fermer : vers la zone de notification (icône près de l'horloge) plutôt que la barre des tâches / quitter. */
    bool isTrayOnMinimise() const noexcept             { return trayOnMinimise; }
    void setTrayOnMinimise (bool on)                   { trayOnMinimise = on; }
    bool isTrayOnClose() const noexcept                { return trayOnClose; }
    void setTrayOnClose (bool on)                      { trayOnClose = on; }

    bool isInfoViewEnabled() const noexcept            { return infoView; }
    void setInfoViewEnabled (bool on)                  { infoView = on; ++layoutSerial; }

    //==============================================================================
    // Chaînes d'effets (FX) façon Reaper : une par voie et une par groupe (thread message)

    /** Cible FX d'une voie : une voie liée à la précédente partage la chaîne de celle-ci (stéréo). */
    int fxTargetForStrip (int ch) const;
    static int fxTargetForBus (int bus)                { return AudioEngine::fxTargetForBus (bus); }
    static bool isBusFxTarget (int target)             { return target >= AudioEngine::maxChannels; }
    juce::String getFxTargetName (int target) const;
    const FxList& getFx (int target) const             { return fxChains[(size_t) target]; }
    /** Paramètres EQ / compresseur de la cible (ceux de la voie ou du groupe). */
    const ChannelParams& getFxParams (int target) const;

    /** Ajoute l'EQ ou le compresseur intégré (un seul de chaque par piste). Renvoie un message d'erreur, vide si OK. */
    juce::String addBuiltInFx (int target, FxUnit::Kind kind);
    juce::String addPluginFx (int target, const juce::PluginDescription& desc);
    void removeFx (int target, int index);
    void moveFx (int target, int from, int to);
    void setFxBypassed (int target, int index, bool bypassed);
    /** Change à chaque modification d'une chaîne (pour rafraîchir l'affichage). */
    int getFxSerial() const noexcept                   { return fxSerial; }
    PluginHost& getPluginHost()                        { return pluginHost; }

    //==============================================================================
    // Sortie Windows de chaque appli (Spotify → VBMatrix In 3…), mémorisée dans la session et réappliquée

    /** Envoie toutes les instances de l'appli (nom d'exécutable, ou AppRouting::systemSoundsName()) vers ce
        périphérique de sortie ; vide = sortie par défaut de Windows. Renvoie un message d'erreur, vide si OK. */
    juce::String setAppOutput (const juce::String& appName, const juce::String& deviceName);
    /** Sortie choisie dans Diligence pour l'appli (vide = pas de choix : Windows décide). */
    juce::String getAppOutput (const juce::String& appName) const   { return appOutputs[appName]; }
    /** Applis envoyées sur cette sortie dans Diligence. */
    juce::StringArray appsOnOutput (const juce::String& device) const
    {
        juce::StringArray r;
        for (auto& k : appOutputs.getAllKeys())
            if (device.isNotEmpty() && appOutputs[k] == device)
                r.add (k);
        return r;
    }
    /** Nom de l'appli (autre que `except`) déjà envoyée sur cette sortie dans Diligence, vide si aucune. */
    juce::String appUsingOutput (const juce::String& device, const juce::String& except = {}) const
    {
        for (auto& k : appOutputs.getAllKeys())
            if (! k.equalsIgnoreCase (except) && appOutputs[k] == device)
                return k;
        return {};
    }
    /** Réapplique les choix aux applis lancées depuis (appelé régulièrement). */
    void applyAppOutputs();

    /** Première entrée externe libre (-1 si les 8 sont prises). */
    int firstFreeExtIn() const;

    /** Résumé court des destinations du bus (« Out 1-2, Discord »), vide s'il ne va nulle part. */
    juce::String describeBusSends (int bus) const;

    /** Vrai si le nom ressemble à un périphérique virtuel (VB-Cable, VB-Matrix VAIO, Voicemeeter…). */
    static bool isVirtualDevice (const juce::String& deviceName);

    /** Micro qui ressort ce qu'on envoie dans ce périphérique virtuel (« CABLE Input » -> « CABLE Output »,
        « VBMatrix In 3 » -> « VBMatrix Out 3 »), vide si inconnu. */
    static juce::String micForVirtualOutput (const juce::String& deviceName);

    juce::StringArray listInputDevices()               { return ExternalDevice::listDevices (deviceManager, true); }
    juce::StringArray listOutputDevices()              { return ExternalDevice::listDevices (deviceManager, false); }
    static juce::String shortName (const juce::String& deviceName);

    /** Relance les entrées / sorties externes en attente (appli lancée entre-temps, périphérique rebranché). */
    void retryPendingExternal();

    /** À rappeler quand la fréquence ou la taille de bloc du moteur change. */
    void reconfigureBridges();
    bool isProfileDeviceActive() const;
    /** Cherche et ouvre l'interface du profil (ASIO TASCAM). Vrai si elle est active ensuite. */
    bool connectProfileDevice() { selectProfileDeviceIfAvailable(); return isProfileDeviceActive(); }

    const DeviceProfile& profile;
    ParameterStore params;
    RoutingMatrix matrix;
    AudioEngine engine;

    /** Vrai si le son des bus est publié pour le plugin OBS « Diligence ». */
    bool isObsShareActive() const noexcept             { return obsShare.isOpen(); }
    MidiMapper midi;
    juce::AudioDeviceManager deviceManager;

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void selectProfileDeviceIfAvailable();

    juce::StringArray openedMidiInputs;

    struct ExtInSlot
    {
        ExtInKind kind = ExtInKind::None;
        juce::String target;
        ClockBridge bridge;
        std::unique_ptr<AppCapture> capture;
        std::unique_ptr<ExternalDevice> device;
    };

    struct ExtOutSlot
    {
        juce::String deviceName;
        ClockBridge bridge;
        std::unique_ptr<ExternalDevice> device;
    };

    bool startExtIn (int slot);
    void stopExtIn (int slot);
    bool startExtOut (int slot);
    void stopExtOut (int slot);

    std::array<ExtInSlot, AudioEngine::numExtIns> extIns;
    std::array<ExtOutSlot, AudioEngine::numExtOuts> extOuts;
    bool externalConfigLoaded = false;
    double bridgedRate = 0.0;
    int bridgedBlock = 0;
    std::unique_ptr<juce::XmlElement> pendingDeviceState;
    busshare::Mapping obsShare;
    void publishFx (int target);
    juce::var fxToVar() const;
    void fxFromVar (const juce::var& v);

    juce::StringPairArray appOutputs;   // nom d'appli -> nom du périphérique de sortie
    PluginHost pluginHost;
    std::array<FxList, AudioEngine::numFxTargets> fxChains;
    int fxSerial = 0;
    std::array<bool, AudioEngine::maxChannels> hiddenStrips {};
    std::array<bool, AudioEngine::numBuses> hiddenBuses {};
    int layoutSerial = 0;
    bool matrixAuto = true;
    bool vbFixed = false;
    std::array<juce::String, numVb> vbInNames, vbOutNames;
    std::array<std::array<bool, numVb>, numVb> vbPatch {};
    juce::String vbSlotPrefix { "VAIO" };
    juce::StringArray vbPatchCommands() const;
    void applyVbFixedSlots();
    void refreshVbLabels();
    bool trayOnMinimise = true, trayOnClose = false;
    bool infoView = false;   // son des bus publié pour le plugin OBS
};

} // namespace diligence
