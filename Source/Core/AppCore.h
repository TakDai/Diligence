#pragma once

#include <array>

#include <juce_audio_utils/juce_audio_utils.h>
#include <map>
#include "Parameter.h"
#include "../Devices/DeviceProfile.h"
#include "../Routing/RoutingMatrix.h"
#include "../Audio/AudioEngine.h"
#include "../Bridge/MatrixModel.h"
#include "../Midi/MidiMapper.h"
#include "../Bridge/AppCapture.h"
#include "../Bridge/ExternalDevice.h"
#include "../Bridge/ObsMegaDock.h"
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
    /** Les trois étapes d'initialiseAudio(), appelées une à une au démarrage pour que l'écran de démarrage avance :
        session et plugins, puis VB-Matrix, puis l'interface audio. */
    void startupLoadSession();
    void startupBridge();
    void startupAudioDevice();
    /** Journal : points VB-Matrix qui arrivent sur VAIOn.OUT (diagnostic du niveau du Monitoring). */
    void logVbPointsTo (int out) const;

    void saveSession (const juce::File& file) const;
    bool loadSession (const juce::File& file);
    static juce::File getDefaultSessionFile();

    /**
        Profil de départ, avant l'ouverture de l'interface audio : il fixe le nombre de voies de la console
        pour toute la durée du lancement. Au-delà de 16, le nombre vient de la dernière interface détectée
        (« consoleStrips » dans la session), plafonné à AudioEngine::maxChannels (#9).
    */
    static DeviceProfile makeStartupProfile (const juce::File& sessionFile);

    /** Entrées de l'interface détectée que la console ne peut pas afficher avant un redémarrage (0 = aucune). */
    int getInputsPendingRestart() const noexcept        { return juce::jmax (0, juce::jmin (detectedInputs, AudioEngine::maxChannels) - engine.getNumChannels()); }

    //==========================================================================
    // Configurations nommées : des copies de la session (console, effets, grille, VB-Matrix, applis, MIDI) dans
    // %APPDATA%\Diligence\Configurations, à rappeler en un clic. L'interface audio et les réglages propres au PC
    // (zone de notification, Windows suit Diligence…) ne changent pas quand on charge une configuration.
    static juce::File getConfigFolder();
    /** Les configurations enregistrées, triées par nom. */
    juce::Array<juce::File> listConfigs() const;
    static juce::String configNameOf (const juce::File& f)   { return f.getFileNameWithoutExtension(); }
    juce::File configFileFor (const juce::String& name) const;
    /** Enregistre l'état actuel sous ce nom (remplace une configuration du même nom) ; renvoie une erreur ou "". */
    juce::String saveConfig (const juce::String& name);
    /** Charge une configuration (ou une session exportée) sans couper l'interface audio ; renvoie une erreur ou "". */
    juce::String loadConfig (const juce::File& file);
    juce::String getCurrentConfigName() const          { return currentConfig; }
    void setCurrentConfigName (const juce::String& n)  { currentConfig = n; }
    /** Change à chaque chargement : l'interface se reconstruit alors avec le nouvel état. */
    int getConfigSerial() const noexcept               { return configSerial; }

    /** Ouvre toutes les entrées MIDI disponibles (sauf celles décochées) et les relie au mappeur.
        Appelée au démarrage, quand un contrôleur est branché / débranché, et toutes les 3 s (contrôleur occupé ailleurs). */
    void refreshMidiInputs();
    /** Appelé toutes les 3 s : ne retente d'ouvrir que les entrées occupées par une autre appli, une fois sur trois. */
    /** Message si le service audio de Windows est en panne (vérifié quand un périphérique Windows refuse de s'ouvrir), vide sinon. */
    juce::String getAudioServiceProblem() const   { return audioServiceProblem; }
    void retryBusyMidiInputs()
    {
        if (! busyMidiInputs.isEmpty() && ++midiRetryCountdown >= 3)
        {
            midiRetryCountdown = 0;
            refreshMidiInputs();
        }
    }

    struct MidiInputState
    {
        juce::String name, identifier;
        bool open = false;       // Diligence reçoit ses messages
        bool busy = false;       // Windows refuse de l'ouvrir : une autre appli l'utilise (Reaper, Ableton, M-Audio…)
        bool userDisabled = false;
    };
    std::vector<MidiInputState> getMidiInputStates() const;
    void setMidiInputUserEnabled (const juce::MidiDeviceInfo& info, bool enabled);
    /** Texte court pour la barre du haut : « Oxygen 49 », « 2 contrôleurs », « occupé », « aucun ». */
    juce::String getMidiSummary (bool& ok) const;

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
    enum class ExtInKind { None = 0, App = 1, Device = 2, Loopback = 3 };   // Loopback : écoute d'une sortie Windows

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
    /** VBMatrix In i → VBMatrix Out o (index 0..7), canal 1 → 1 (les 8 canaux sont reliés ensemble). */
    bool isVbPatched (int in, int out) const;
    void setVbPatched (int in, int out, bool on);

    /** Matrice VB-Matrix complète (VAIO, VASIO…), lue dans sa config au démarrage. */
    const MatrixModel& getMatrixModel() const noexcept { return vbModel; }
    /** Relie / coupe `count` canaux à la suite : slotIn[in..] → slotOut[out..]. Met les slots en ligne si besoin. */
    void setMatrixPoints (const juce::String& slotIn, int in, const juce::String& slotOut, int out, int count, bool on, float dBGain = 0.0f);
    void setMatrixSlotOnline (const juce::String& suid, bool online);
    void persistMatrixConfig();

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
    /** Vrai si le groupe a des branchements, des effets ou un nom personnalisé. */
    bool isBusUsed (int b) const;
    /** Supprime un groupe : débranche toutes ses entrées/sorties, retire ses effets, réinitialise fader/mute/nom et le masque. */
    void deleteBus (int b);
    int getLayoutSerial() const noexcept               { return layoutSerial; }

    /** Aide au survol (barre d'infos en bas de la fenêtre, comme l'Info View d'Ableton). Désactivée par défaut. */
    /** Diligence lance VB-Matrix caché au démarrage, relie In n → Out n, et le ferme en quittant. Sauvé dans la session. */
    bool isMatrixAutoEnabled() const noexcept          { return matrixAuto; }
    void setMatrixAutoEnabled (bool on);

    /** Boutons réduire / fermer : vers la zone de notification (icône près de l'horloge) plutôt que la barre des tâches / quitter. */
    bool isTrayOnMinimise() const noexcept             { return trayOnMinimise; }
    void setTrayOnMinimise (bool on)                   { trayOnMinimise = on; }
    bool isTrayOnClose() const noexcept                { return trayOnClose; }

    /** Windows suit Diligence : fréquence des VBMatrix et des périphériques Windows utilisés, volume des VBMatrix à 100 %. */
    bool isWindowsAlignEnabled() const noexcept       { return alignWindows; }
    void setWindowsAlignEnabled (bool on);
    /** Aligne maintenant (appelé aussi à chaque changement de fréquence) ; renvoie le résumé affiché dans Paramètres. */
    juce::String alignWindowsAudio (bool force = false);
    juce::String getWindowsAlignSummary() const        { return alignSummary; }
    void setTrayOnClose (bool on)                      { trayOnClose = on; }

    bool isInfoViewEnabled() const noexcept            { return infoView; }
    void setInfoViewEnabled (bool on)                  { infoView = on; ++layoutSerial; }

    bool isAutoCheckUpdatesEnabled() const noexcept    { return autoCheckUpdates; }
    void setAutoCheckUpdatesEnabled (bool on)          { autoCheckUpdates = on; }
    /** Canal de mise à jour : 0 = Stable, 1 = Bêta (pré-versions comprises). */
    int getUpdateChannel() const noexcept               { return updateChannel; }
    void setUpdateChannel (int c)                       { updateChannel = juce::jlimit (0, 1, c); }
    juce::String getSkippedUpdateVersion() const       { return skippedUpdateVersion; }
    void setSkippedUpdateVersion (const juce::String& v) { skippedUpdateVersion = v; }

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
    /** Réapplique les choix aux applis lancées depuis (appelé régulièrement ; seules les nouvelles applis coûtent). */
    void applyAppOutputs();
    /** Applis qui ont une session audio dans Windows, relues toutes les 2 s en arrière-plan (sans bloquer l'interface). */
    juce::Array<AudioSessionInfo> getAudioSessions() const;
    /** Relit tout de suite les sessions et les périphériques (bouton « Actualiser »). */
    void rescanSystem();

    /** Première entrée externe libre (-1 si les 8 sont prises). */
    int firstFreeExtIn() const;
    /** Les applis non réglées (et les sons système, que Windows ne sépare pas) jouent sur la sortie par défaut :
        Diligence en fait VBMatrix In `v` et renvoie l'entrée qui l'écoute (créée au besoin), -1 si impossible. */
    int routeDefaultAppsVia (int v);
    /** VAIO dont Windows a perdu le nom (Diligence les utilise quand même) ; renameVaioNow() demande l'autorisation
        administrateur pour leur rendre « VBMatrix In / Out n ». */
    int getUnnamedVaioCount() const                    { return pendingVaioRenames.size(); }
    void renameVaioNow();
    /** Écoutes (loopback) de VBMatrix In n remplacées par VBMatrix Out n via VB-Matrix (le loopback VAIO est muet). */
    void migrateVaioLoopbacks();
    /** Pareil sur n'importe quelle sortie Windows (VB-Cable, haut-parleurs…) : repli quand les VBMatrix ne rendent rien. */
    int routeDefaultAppsTo (const juce::String& renderDevice);
    juce::String getDefaultAppsDevice() const;
    /** VBMatrix In qui porte la sortie par défaut de Windows (applis non réglées + sons système), -1 sinon. */
    int defaultAppsVb() const;
    static juce::String defaultAppsLabel()             { return juce::String (juce::CharPointer_UTF8 ("Applis par d\xc3\xa9" "faut + sons Windows")); }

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

    /** Multi-interface : liste des interfaces matérielles Windows (hors virtuels VBMatrix/CABLE/VBAN/Diligence ASIO). */
    juce::StringArray listSecondaryHardwareDevices (bool isInput);
    bool isSecondaryDeviceEnabled (bool isInput, const juce::String& deviceName) const;
    juce::String getSecondaryDeviceStatus (bool isInput, const juce::String& deviceName) const;
    /** Active ou désactive une interface secondaire en simultané (synchronisée par ClockBridge). Renvoie une erreur ou vide. */
    juce::String setSecondaryDeviceEnabled (bool isInput, const juce::String& deviceName, bool enabled);

    /** Redémarre le service audio Windows (AudioEndpointBuilder + Audiosrv) en arrière-plan puis rouvre les ponts. */
    void restartWindowsAudioService (std::function<void (const juce::String&)> onDone = {});

    /** Relance les entrées / sorties externes en attente (appli lancée entre-temps, périphérique rebranché). */
    void retryPendingExternal();

    /** À rappeler quand la fréquence ou la taille de bloc du moteur change. */
    void reconfigureBridges();
    bool isProfileDeviceActive() const;
    /** Cherche et ouvre l'interface du profil (ASIO TASCAM). Vrai si elle est active ensuite. */
    bool connectProfileDevice() { selectProfileDeviceIfAvailable(); return isProfileDeviceActive(); }

    /** Profil actif : celui de la TASCAM si elle est ouverte, sinon un profil générique qui reprend les noms de canaux
        de l'interface choisie (n'importe quelle interface ASIO / WASAPI). Mis à jour à chaque changement de périphérique. */
    DeviceProfile activeProfile;
    const DeviceProfile& profile;
    void adaptProfileToDevice();
    int detectedInputs = 0;   // entrées de la dernière interface détectée
    juce::String lastWideDeviceNotice;
    void noteDetectedInputs (const juce::String& deviceName, int numInputs);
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
    juce::StringArray busyMidiInputs;       // identifiants que Windows a refusé d'ouvrir
    juce::StringArray midiDisabledNames;    // décochés par l'utilisateur (sauvé dans la session)
    juce::MidiDeviceListConnection midiListConnection;
    bool midiListening = false;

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
    asioshare::Mapping asioShare;
    std::unique_ptr<ObsMegaDockServer> obsMegaDock;
    void publishFx (int target);
    juce::var fxToVar() const;
    void fxFromVar (const juce::var& v);

    juce::StringPairArray appOutputs;

    // Sessions audio des applis lues hors du fil de l'interface (l'énumération COM prend des dizaines de ms)
    class SessionWatcher : public juce::Thread
    {
    public:
        explicit SessionWatcher (AppCore& c) : juce::Thread ("Diligence sessions"), core (c) {}
        void run() override;
    private:
        AppCore& core;
    };
    mutable juce::CriticalSection sessionLock;
    juce::Array<AudioSessionInfo> sessionCache;
    bool sessionsRead = false;
    std::unique_ptr<SessionWatcher> sessionWatcher;
    std::map<juce::uint32, std::pair<juce::String, juce::uint32>> appliedOutputs;   // pid -> (sortie, heure du dernier contrôle)
    int midiRetryCountdown = 0;
    juce::String windowsDefaultBefore;   // sortie par défaut de Windows avant que Diligence y mette les sons système
    juce::String applySystemSoundsOutput (const juce::String& device);   // nom d'appli -> nom du périphérique de sortie
    PluginHost pluginHost;
    std::array<FxList, AudioEngine::numFxTargets> fxChains;
    int fxSerial = 0;
    std::array<bool, AudioEngine::maxChannels> hiddenStrips {};
    std::array<bool, AudioEngine::numBuses> hiddenBuses {};
    int layoutSerial = 0;
    juce::String currentConfig;
    int configSerial = 0;
    bool matrixAuto = true;
    bool vbFixed = false;
    std::shared_ptr<std::atomic<bool>> matrixRestarting = std::make_shared<std::atomic<bool>> (false);
    void syncMatrixClock (int rate);
    void migrateVirtualAppSources();
    juce::uint32 appRootPid (const juce::String& appName, int& sessionCount) const;
    juce::String parkingSpeakerFor (const juce::String& app) const;
    void parkCapturedApp (const juce::String& app);
    void reparkCapturedApps();
    juce::StringArray fillUnnamedVaio (juce::StringArray& names, bool render);
    bool vaioRenameTried = false;
    bool vaioRenameAsked = false;   // gardé dans la session : l'autorisation n'est demandée d'office qu'une fois
    juce::StringArray pendingVaioRenames;
    bool isListenedByLoopback (const juce::String& device) const;
    std::array<int, AudioEngine::numExtIns> loopbackSignal {};
    std::array<float, AudioEngine::numExtIns> loopbackPeakDb {};
    juce::String pickClockMaster();
    juce::StringArray directCaptureReset;   // applis captées en direct déjà remises sur la sortie par défaut
    std::array<juce::String, numVb> vbInNames, vbOutNames;
    MatrixModel vbModel;
    // journal : une ligne par changement d'état
    std::map<juce::String, juce::String> extLogState;
    juce::String audioServiceProblem;
    juce::uint32 audioServiceCheckedAt = 0;
    int retryCursor = 0;
    struct Backoff { juce::uint32 next = 0, delay = 0; };
    std::array<Backoff, AudioEngine::numExtIns> extInBackoff {};
    std::array<Backoff, AudioEngine::numExtOuts> extOutBackoff {};
    juce::String lastAudioLog, lastVbLog;
    void logExtState (const juce::String& what, const juce::String& target, bool ok, const juce::String& status);
    // Patch VB-Matrix gardé aussi dans la session : Coconut n'écrit pas toujours sa config en quittant,
    // donc Diligence renvoie toute la grille à chaque lancement du moteur.
    bool vbModelReady = false, sessionHasVbPatch = false, sessionVbOnlineExplicit = false;
    std::shared_ptr<std::atomic<int>> vbSyncGeneration = std::make_shared<std::atomic<int>> (0);
    std::vector<MatrixModel::Point> sessionVbPoints;
    juce::StringArray sessionVbOnline, vbRemovals;
    void ensureActiveVbSlotsOnline();
    void applySessionVbPatch();
    juce::StringArray vbPatchCommands();
    void applyVbFixedSlots();
    void refreshVbLabels();
    bool trayOnMinimise = true, trayOnClose = false;
    bool alignWindows = true;
    struct AlignState { std::atomic<bool> running { false }; AppCore* core = nullptr; };
    std::shared_ptr<AlignState> alignState = [this] { auto s = std::make_shared<AlignState>(); s->core = this; return s; }();
    std::vector<int> openQueue;   // entrées (n) et sorties (1000 + n) Windows à ouvrir, une par tour de boucle
    bool openQueueScheduled = false;
    void openNextQueued();
    void windowsAlignDone (int rate, const juce::StringArray& changed, const juce::StringArray& failed, const juce::String& problem);
    int alignedRate = 0;
    juce::String alignSummary;
    bool infoView = false;   // son des bus publié pour le plugin OBS
    bool autoCheckUpdates = true;
    int updateChannel = 0;
    juce::String skippedUpdateVersion;
};

} // namespace diligence
