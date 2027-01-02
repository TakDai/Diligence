#include <juce_gui_basics/juce_gui_basics.h>
#include "Core/AppInfo.h"
#include "Core/Language.h"
#include "Core/AppCore.h"
#include "Bridge/AppCapture.h"
#include "UI/MainComponent.h"
#include "UI/FxView.h"
#include "UI/Tray.h"
#include "UI/Splash.h"
#include "UI/Welcome.h"
#include "Core/Activity.h"
#include "Core/AutoUpdater.h"
#include "Core/Text.h"

namespace diligence
{

/** Détecteur de blocages : un fil à part vérifie que l'interface répond ; sinon le journal note combien de temps
    et pendant quoi (Activity), pour trouver la cause d'un « freeze » sur le PC de l'utilisateur. */
class StallWatch : private juce::Thread
{
public:
    StallWatch() : juce::Thread ("Diligence stall watch") { startThread (juce::Thread::Priority::low); }
    ~StallWatch() override { stopThread (2000); }

private:
    struct Beat { std::atomic<bool> answered { true }; };
    std::shared_ptr<Beat> beat = std::make_shared<Beat>();

    static juce::String activity()
    {
        auto* a = Activity::current().load();
        return a != nullptr ? juce::String (juce::CharPointer_UTF8 (a)) : juce::String ("(rien de connu : dessin, menu ou plugin ?)");
    }

    void run() override
    {
        juce::uint32 sentAt = 0;
        bool reported = false;
        juce::String lastActivity;
        while (! threadShouldExit())
        {
            const auto now = juce::Time::getMillisecondCounter();
            if (beat->answered.load())
            {
                if (reported)
                    juce::Logger::writeToLog (fr ("Interface de nouveau réactive après ")
                                              + juce::String ((int) (now - sentAt)) + " ms");
                reported = false;
                beat->answered = false;
                sentAt = now;
                juce::MessageManager::callAsync ([b = beat] { b->answered = true; });
            }
            else if (! reported && now - sentAt > 500)
            {
                reported = true;
                lastActivity = activity();
                juce::Logger::writeToLog (fr ("Interface bloquée depuis 500 ms, pendant : ") + lastActivity);
            }
            else if (reported && activity() != lastActivity)   // toujours bloquée, mais sur une autre étape
            {
                lastActivity = activity();
                juce::Logger::writeToLog ("  ... " + juce::String ((int) (now - sentAt)) + " ms : " + lastActivity);
            }
            wait (100);
        }
    }
};

class DiligenceApplication : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override    { return JUCE_APPLICATION_NAME_STRING; }
    const juce::String getApplicationVersion() override { return AppInfo::version(); }
    bool moreThanOneInstanceAllowed() override          // un seul accès à l'ASIO à la fois (sauf l'outil de renommage)
    {
        return getCommandLineParameters().contains ("--rename-endpoints");
    }

    void initialise (const juce::String& commandLine) override
    {
        // Lancé en administrateur par Diligence lui-même : renomme les périphériques VB-Matrix dont Windows a perdu
        // le nom (« id=VBMatrix In 2|id=… »), puis quitte. Aucune fenêtre.
        if (commandLine.contains ("--rename-endpoints"))
        {
            auto list = commandLine.fromFirstOccurrenceOf ("--rename-endpoints", false, false).trim().unquoted();
            int failures = 0;
            for (auto& item : juce::StringArray::fromTokens (list, "|", ""))
                if (item.contains ("="))
                    failures += AppRouting::renameEndpoint (item.upToFirstOccurrenceOf ("=", false, false),
                                                            item.fromFirstOccurrenceOf ("=", false, false)).isEmpty() ? 0 : 1;
            setApplicationReturnValue (failures);
            quit();
            return;
        }

        // journal lisible sur place : %APPDATA%\Diligence\diligence.log (gardé sous ~1 Mo)
        const auto logFile = AppInfo::dataFolder().getChildFile ("diligence.log");
        logFile.getParentDirectory().createDirectory();
        if (logFile.existsAsFile())   // le journal du lancement précédent est gardé à côté
            logFile.moveFileTo (logFile.getSiblingFile ("diligence-precedent.log"));
        logger = std::make_unique<juce::FileLogger> (logFile, "Diligence " + getApplicationVersion() + " : "
                                                     + juce::Time::getCurrentTime().toString (true, true), 1024 * 1024);
        juce::Logger::setCurrentLogger (logger.get());
        Language::apply (UiPrefs::languageChoice());   // avant toute fenêtre : les textes sont traduits à leur création
        Colours::applyTheme (UiPrefs::isLightTheme());
        juce::Logger::writeToLog ("Langue de l'interface : " + Language::resolve (UiPrefs::languageChoice()));
        stallWatch = std::make_unique<StallWatch>();

        // Démarrage en étapes : entre deux étapes la boucle des messages reprend la main, l'écran de démarrage se
        // dessine et avance (sinon rien ne s'affiche pendant les ~2 s d'ouverture de l'ASIO et de VB-Matrix).
        startHidden = commandLine.contains (Tray::startHiddenArg);   // démarrage avec Windows : directement dans la zone de notification
        if (! startHidden)
        {
            splash = std::make_unique<SplashWindow> ("v" + getApplicationVersion());
            splash->setStep (fr ("Chargement de la session et des plugins…"), 0.08f);
        }
        nextStartupStep (0, startHidden ? 0 : 90);   // 90 ms : le temps que l'écran de démarrage soit peint
    }

    void nextStartupStep (int step, int delayMs = 30)
    {
        juce::Timer::callAfterDelay (delayMs, [this, step] { startupStep (step); });
    }

    void startupStep (int step)
    {
        if (quitting)
            return;
        juce::Logger::writeToLog ("Démarrage : étape " + juce::String (step));
        auto setStep = [this] (const char* text, float progress) { if (splash != nullptr) splash->setStep (fr (text), progress); };
        switch (step)
        {
            case 0:
            {
                Activity::Scope act ("démarrage de Diligence (session, plugins)");
                firstRun = ! AppCore::getDefaultSessionFile().existsAsFile();
                if (! firstRun && ! Modules::welcomeDone())
                    Modules::setWelcomeDone (true);   // déjà utilisateur avant l'assistant : tout reste affiché
                core = std::make_unique<AppCore>();
                core->startupLoadSession();
                setStep ("Démarrage de VB-Matrix…", 0.4f);
                break;
            }
            case 1:
                core->startupBridge();
                setStep ("Ouverture de l'interface audio…", 0.62f);
                break;
            case 2:
                core->startupAudioDevice();
                setStep ("Préparation de la console…", 0.85f);
                break;
            default:
            {
                Activity::Scope act ("création de la fenêtre principale");
                window = std::make_unique<MainWindow> (getApplicationName(), *core);

                // icône dans la zone de notification (en bas à droite) : le son continue fenêtre cachée
                tray = std::make_unique<TrayIcon> ([this] { showWindow(); }, [this] { hideWindow(); },
                                                   [this] { return window != nullptr && window->isVisible() && ! window->isMinimised(); });
                Tray::install ([this] { hideWindow(); }, core.get());
                Tray::refreshStartWithWindows();
                if (startHidden)
                    hideWindow();

                // sauvegarde automatique toutes les 60 s (en cas de plantage)
                autosave = std::make_unique<Autosave> (*core);

                if (splash != nullptr)
                {
                    splash->toFront (false);   // s'efface au-dessus de la console déjà dessinée
                    splash->finish ([this] { splash.reset(); });
                }
                if (! startHidden && ! Modules::welcomeDone())
                {
                    // premier lancement : l'assistant s'ouvre une fois la console affichée
                    juce::Timer::callAfterDelay (900, [this]
                    {
                        if (window == nullptr || quitting)
                            return;
                        Welcome::open (*core, [this]
                        {
                            if (auto* mc = window != nullptr ? dynamic_cast<MainComponent*> (window->getContentComponent()) : nullptr)
                                mc->showSettingsSection (0);   // Interface audio
                        });
                    });
                }
                else if (! startHidden)
                    scheduleStartupUpdateCheck();
                return;
            }
        }
       #if ! JUCE_WINDOWS
        // captures d'écran de l'écran de démarrage (hors Windows) : DILIGENCE_SPLASH_MS ralentit les étapes
        if (const int hold = juce::SystemStats::getEnvironmentVariable ("DILIGENCE_SPLASH_MS", "0").getIntValue(); hold > 0)
        {
            nextStartupStep (step + 1, hold);
            return;
        }
       #endif
        nextStartupStep (step + 1);
    }

    void scheduleStartupUpdateCheck()
    {
        if (quitting || updateChecked || core == nullptr || ! core->isAutoCheckUpdatesEnabled())
            return;
        updateChecked = true;
        auto token = appAlive;
        juce::Timer::callAfterDelay (1500, [this, token]
        {
            if (! token->load() || quitting || core == nullptr)
                return;
            const auto current = AppInfo::version();
            AutoUpdater::checkAsync (current, (AutoUpdater::Channel) core->getUpdateChannel(), [this, token, current] (bool ok, bool hasUpdate,
                                                                      const AutoUpdater::ReleaseInfo& info,
                                                                      const juce::String&)
            {
                if (! token->load() || quitting || core == nullptr || ! ok || ! hasUpdate)
                    return;
                if (core->getSkippedUpdateVersion() == info.version)
                    return;
                AutoUpdater::promptUpdate (info, current, [this, token] (const juce::String& skipped)
                {
                    if (token->load() && core != nullptr)
                    {
                        core->setSkippedUpdateVersion (skipped);
                        core->saveSession (AppCore::getDefaultSessionFile());
                    }
                });
            });
        });
    }

    void shutdown() override
    {
        quitting = true;
        appAlive->store (false);
        splash.reset();
        if (window != nullptr)
        {
            window->savePlacement();
            window->setVisible (false);   // la fenêtre disparaît tout de suite ; la suite (VB-Matrix…) se fait sans elle
        }
        Tray::install ({}, nullptr);
        tray.reset();
        autosave.reset();
        if (core != nullptr)
            core->saveSession (AppCore::getDefaultSessionFile());
        FxWindow::closeAll();   // les interfaces des plugins avant les plugins
        window.reset();
        // Plus rien n'est affiché : l'attente de la fermeture de VB-Matrix (~1 s, il enregistre sa config) n'est pas
        // un blocage de l'interface, le détecteur s'arrête avant.
        stallWatch.reset();
        juce::Logger::writeToLog (fr ("Fenêtre fermée ; arrêt de l'audio et de VB-Matrix"));
        core.reset();
        juce::Logger::writeToLog ("Fermeture propre");
        juce::Logger::setCurrentLogger (nullptr);
        logger.reset();
    }

    void systemRequestedQuit() override { quit(); }

    // une 2e instance lancée (raccourci, menu Démarrer) ramène la fenêtre de la première
    void anotherInstanceStarted (const juce::String&) override { showWindow(); }

    void showWindow()
    {
        if (window == nullptr) return;
        window->setVisible (true);
        window->setMinimised (false);
        window->toFront (true);
        scheduleStartupUpdateCheck();
    }

    void hideWindow()
    {
        if (window != nullptr)
            window->setVisible (false);   // plus de bouton dans la barre des tâches, seulement l'icône
    }

private:
    class MainWindow : public juce::DocumentWindow, public MaximisableWindow
    {
    public:
        MainWindow (const juce::String& name, AppCore& core)
            : DocumentWindow (name, juce::Colour (0xff2a2e33), 0)   // couleur du liseré de 4 px (bords de redimensionnement)
        {
            // Pas de barre de titre Windows : la barre du haut de Diligence sert à déplacer,
            // réduire, agrandir (double-clic) et fermer la fenêtre.
            setUsingNativeTitleBar (false);
            setTitleBarHeight (0);
            auto* content = new MainComponent (core);
            content->onScaleChanged = [this] { updateLimits(); };
            setContentOwned (content, true);
            setResizable (true, false);   // bords redimensionnables
            updateLimits();
            restorePlacement();
            updateLimits();   // d'après l'écran où la fenêtre revient (le PC peut en avoir plusieurs)
            setVisible (true);
        }

        void closeButtonPressed() override { juce::JUCEApplication::getInstance()->systemRequestedQuit(); }

        bool keyPressed (const juce::KeyPress& key) override
        {
            return MainComponent::handleZoomKey (key) || DocumentWindow::keyPressed (key);
        }

        // --- agrandir dans la zone de travail (la barre des tâches reste visible) ---
        void toggleMaximised() override
        {
            if (maximised)
            {
                maximised = false;
                setBounds (normalBounds.isEmpty() ? workArea().reduced (workArea().getWidth() / 10, workArea().getHeight() / 10)
                                                  : normalBounds);
            }
            else
            {
                normalBounds = getBounds();
                maximised = true;
                setBounds (workArea());
            }
        }

        bool isMaximisedToWorkArea() const override { return maximised; }

        void restoreForDrag (juce::Point<int> screenPos) override
        {
            if (! maximised)
                return;
            const float frac = (float) (screenPos.x - getX()) / (float) juce::jmax (1, getWidth());
            maximised = false;
            auto nb = normalBounds.isEmpty() ? getBounds().reduced (getWidth() / 8, getHeight() / 8) : normalBounds;
            nb.setPosition (screenPos.x - juce::roundToInt ((float) nb.getWidth() * frac), getY());
            setBounds (nb);
        }

        juce::BorderSize<int> getBorderThickness() const override
        {
            return maximised ? juce::BorderSize<int>() : DocumentWindow::getBorderThickness();
        }

        void moved() override   { DocumentWindow::moved();   rememberBounds(); }
        void resized() override { DocumentWindow::resized(); rememberBounds(); }

        void savePlacement()
        {
            UiPrefs::props().setValue ("fenetre", normalBounds.isEmpty() ? getBounds().toString() : normalBounds.toString());
            UiPrefs::props().setValue ("agrandie", maximised);
            UiPrefs::props().saveIfNeeded();
        }

    private:
        juce::Rectangle<int> workArea() const
        {
            if (auto* d = juce::Desktop::getInstance().getDisplays().getDisplayForRect (getScreenBounds()))
                return d->userArea;
            return getScreenBounds();
        }

        void rememberBounds()
        {
            if (! maximised && isOnDesktop() && ! isMinimised() && getWidth() > 0)
                normalBounds = getBounds();
            else if (maximised && getBounds() != workArea() && ! isMinimised())
                maximised = false;   // l'utilisateur a changé la taille à la main
        }

        void updateLimits()
        {
            const auto m = MainComponent::minimumWindowSize();
            const auto area = workArea();
            setResizeLimits (juce::jmin (m.x, area.getWidth()), juce::jmin (m.y, area.getHeight()), 16384, 16384);
        }

        void restorePlacement()
        {
            // position et taille du dernier lancement, si elles tombent encore sur un écran branché
            const auto saved = juce::Rectangle<int>::fromString (UiPrefs::props().getValue ("fenetre"));
            bool visible = false;
            for (auto& d : juce::Desktop::getInstance().getDisplays().displays)
                if (const auto i = d.userArea.getIntersection (saved); i.getWidth() > 160 && i.getHeight() > 60)
                    visible = true;
            if (visible && saved.getWidth() >= 400 && saved.getHeight() >= 300)
                setBounds (saved);
            else
                centreWithSize (getWidth(), getHeight());
            normalBounds = getBounds();
            if (UiPrefs::props().getBoolValue ("agrandie", false))
            {
                maximised = true;
                setBounds (workArea());
            }
        }

        bool maximised = false;
        juce::Rectangle<int> normalBounds;
    };

    struct Autosave : private juce::Timer
    {
        explicit Autosave (AppCore& c) : core (c) { startTimer (60 * 1000); }
        void timerCallback() override { core.saveSession (AppCore::getDefaultSessionFile()); }
        AppCore& core;
    };

    std::unique_ptr<juce::FileLogger> logger;   // déclaré avant core : détruit après lui
    std::unique_ptr<StallWatch> stallWatch;
    std::unique_ptr<AppCore> core;
    std::unique_ptr<MainWindow> window;
    std::unique_ptr<Autosave> autosave;
    std::unique_ptr<TrayIcon> tray;
    std::unique_ptr<SplashWindow> splash;
    bool startHidden = false, quitting = false, updateChecked = false, firstRun = false;
    std::shared_ptr<std::atomic<bool>> appAlive = std::make_shared<std::atomic<bool>> (true);
};

} // namespace diligence

START_JUCE_APPLICATION (diligence::DiligenceApplication)
