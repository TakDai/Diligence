#pragma once

#include "MixerView.h"
#include "RoutingView.h"
#include "SettingsView.h"

namespace diligence
{

/** Fenêtre principale sans barre Windows : « agrandir » remplit la zone de travail de l'écran (la barre des tâches
    reste visible) ; la barre du haut de Diligence s'en sert. */
struct MaximisableWindow
{
    virtual ~MaximisableWindow() = default;
    virtual void toggleMaximised() = 0;
    virtual bool isMaximisedToWorkArea() const = 0;
    /** Glisser la barre du haut d'une fenêtre agrandie : elle reprend sa taille sous la souris. */
    virtual void restoreForDrag (juce::Point<int> screenPos) = 0;
};

/** Barre du haut : logo, navigation, état de l'interface audio (fréquence, buffer, latence, CPU, MIDI). */
class HeaderBar : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    explicit HeaderBar (AppCore& core);

    void paint (juce::Graphics& g) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseMove (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseDoubleClick (const juce::MouseEvent& e) override;
    void paintOverChildren (juce::Graphics& g) override { navIndicator.paint (g); }

    std::function<void (int)> onPageSelected;
    std::function<void()> onOpenConfigs;   // « Gérer les configurations… » du menu CONFIG
    void setPage (int index);
    void refreshTheme();

private:
    void timerCallback() override;

    AppCore& core;
    juce::OwnedArray<juce::TextButton> pages;
    juce::String deviceText, rateText, bufferText, latencyText;
    float cpu = 0.0f;
    bool deviceOk = false;
    int midiFlash = 0;
    juce::String lastMidi;
    juce::Rectangle<int> ratePill, bufferPill, configPill, servicePill;   // cliquables : menu de réglage / configurations / réparation audio
    juce::OwnedArray<juce::TextButton> windowButtons;
    juce::TextButton bugReportButton { "Bug" };
    juce::TextButton supportButton { fr ("Soutenir") };   // visible seulement quand AppInfo::patreonUrl est rempli
    juce::ComponentDragger dragger;
    bool dragging = false;
    int pagesRight = 0;   // fin des onglets : les pastilles d'état ne vont pas plus à gauche
    void toggleMaximised();
    NavIndicator navIndicator { *this, false };
};

/** Barre d'infos (option « Aide au survol ») : décrit l'élément sous la souris. */
class InfoBar : public juce::Component, private juce::Timer
{
public:
    InfoBar() { startTimerHz (12); }
    void paint (juce::Graphics& g) override;

private:
    void timerCallback() override;
    juce::String text;
};

/** Voile qui s'efface en fondu après un changement de page (ne capte pas la souris). */
class PageFade : public juce::Component
{
public:
    PageFade();
    void start();
    void paint (juce::Graphics& g) override;

private:
    Tween tween;
};

/** Contenu de la fenêtre. Tout est dessiné dans `root`, agrandi ou réduit selon la taille d'affichage choisie
    (Paramètres → Affichage, ou Ctrl + / Ctrl - / Ctrl 0) : les menus et bulles suivent la même échelle. */
class MainComponent : public juce::Component, private juce::Timer, private juce::ChangeListener
{
public:
    explicit MainComponent (AppCore& core);
    ~MainComponent() override;

    void paint (juce::Graphics& g) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress& key) override;

    /** Ctrl + / Ctrl - / Ctrl 0 : taille d'affichage (aussi appelé par la fenêtre quand rien n'a le focus). */
    static bool handleZoomKey (const juce::KeyPress& key);
    /** Taille minimale de la fenêtre (en pixels de l'écran) à l'échelle actuelle. */
    static juce::Point<int> minimumWindowSize();
    std::function<void()> onScaleChanged;

    /** Ouvre la page PARAMÈTRES sur une section (SettingsView::Section). */
    void showSettingsSection (int section);

private:
    struct Root : public juce::Component
    {
        explicit Root (MainComponent& o) : owner (o) {}
        void resized() override { owner.layoutRoot(); }
        MainComponent& owner;
    };

    AppCore& core;
    DiligenceLookAndFeel lookAndFeel;
    void timerCallback() override;
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void layoutRoot();
    Root root { *this };
    HeaderBar header;
    InfoBar infoBar;
    PageFade pageFade;
    int lastLayoutSerial = -1, lastConfigSerial = 0;
    juce::String appliedTheme;
    int appRoutingCountdown = 0;
    void addPages();
    struct PeakTicker : private juce::Timer
    {
        explicit PeakTicker (AudioEngine& e) : engine (e) { startTimerHz (30); }
        void timerCallback() override { engine.snapshotPeaks(); }
        AudioEngine& engine;
    };
    PeakTicker peakTicker { core.engine };
    double appliedScale = 0.0;
    static constexpr int infoHeight = 26;
    juce::TabbedComponent tabs { juce::TabbedButtonBar::TabsAtTop };
};

} // namespace diligence
