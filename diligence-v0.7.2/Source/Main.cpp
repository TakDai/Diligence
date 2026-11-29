#include <juce_gui_basics/juce_gui_basics.h>
#include "Core/AppCore.h"
#include "UI/MainComponent.h"
#include "UI/FxView.h"
#include "UI/Tray.h"

namespace diligence
{

class DiligenceApplication : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override    { return JUCE_APPLICATION_NAME_STRING; }
    const juce::String getApplicationVersion() override { return JUCE_APPLICATION_VERSION_STRING; }
    bool moreThanOneInstanceAllowed() override          { return false; }   // un seul accès à l'ASIO à la fois

    void initialise (const juce::String& commandLine) override
    {
        core = std::make_unique<AppCore>();
        core->initialiseAudio();
        window = std::make_unique<MainWindow> (getApplicationName(), *core);

        // icône dans la zone de notification (en bas à droite) : le son continue fenêtre cachée
        tray = std::make_unique<TrayIcon> ([this] { showWindow(); }, [this] { hideWindow(); },
                                           [this] { return window != nullptr && window->isVisible() && ! window->isMinimised(); });
        Tray::install ([this] { hideWindow(); }, core.get());
        if (commandLine.contains (Tray::startHiddenArg))   // démarrage avec Windows : directement dans la zone de notification
            hideWindow();

        // sauvegarde automatique toutes les 60 s (en cas de plantage)
        autosave = std::make_unique<Autosave> (*core);
    }

    void shutdown() override
    {
        autosave.reset();
        if (core != nullptr)
            core->saveSession (AppCore::getDefaultSessionFile());
        FxWindow::closeAll();   // les interfaces des plugins avant les plugins
        Tray::install ({}, nullptr);
        tray.reset();
        window.reset();
        core.reset();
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
    }

    void hideWindow()
    {
        if (window != nullptr)
            window->setVisible (false);   // plus de bouton dans la barre des tâches, seulement l'icône
    }

private:
    class MainWindow : public juce::DocumentWindow
    {
    public:
        MainWindow (const juce::String& name, AppCore& core)
            : DocumentWindow (name, juce::Colour (0xff3a3a3a), 0)
        {
            // Pas de barre de titre Windows : la barre du haut de Diligence sert à déplacer,
            // réduire, agrandir (double-clic) et fermer la fenêtre.
            setUsingNativeTitleBar (false);
            setTitleBarHeight (0);
            setContentOwned (new MainComponent (core), true);
            setResizable (true, false);   // bords redimensionnables
            setResizeLimits (1000, 700, 10000, 10000);
            centreWithSize (getWidth(), getHeight());
            setVisible (true);
        }

        void closeButtonPressed() override { juce::JUCEApplication::getInstance()->systemRequestedQuit(); }
    };

    struct Autosave : private juce::Timer
    {
        explicit Autosave (AppCore& c) : core (c) { startTimer (60 * 1000); }
        void timerCallback() override { core.saveSession (AppCore::getDefaultSessionFile()); }
        AppCore& core;
    };

    std::unique_ptr<AppCore> core;
    std::unique_ptr<MainWindow> window;
    std::unique_ptr<Autosave> autosave;
    std::unique_ptr<TrayIcon> tray;
};

} // namespace diligence

START_JUCE_APPLICATION (diligence::DiligenceApplication)
