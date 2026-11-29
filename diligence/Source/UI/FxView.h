#pragma once

#include "Controls.h"
#include "../Core/AppCore.h"

namespace diligence
{

/** Courbe de réponse de l'égaliseur 4 bandes. */
class EqCurve : public juce::Component, private juce::Timer
{
public:
    EqCurve (AppCore& c, const ChannelParams& p) : core (c), params (p) { startTimerHz (20); }
    void paint (juce::Graphics& g) override;

private:
    void timerCallback() override { repaint(); }
    AppCore& core;
    const ChannelParams& params;
};

/** Courbe de transfert du compresseur (entrée / sortie). */
class CompCurve : public juce::Component, private juce::Timer
{
public:
    explicit CompCurve (const ChannelParams& p) : params (p) { startTimerHz (20); }
    void paint (juce::Graphics& g) override;

private:
    void timerCallback() override { repaint(); }
    const ChannelParams& params;
};

/** Réglages de l'égaliseur intégré. */
class EqEditor : public juce::Component
{
public:
    EqEditor (AppCore& core, const ChannelParams& p);
    void paint (juce::Graphics& g) override;
    void resized() override;

private:
    AppCore& core;
    EqCurve curve;
    std::unique_ptr<ParamSlider> lowGain, lowFreq, lmGain, lmFreq, lmQ, hmGain, hmFreq, hmQ, highGain, highFreq;
    std::vector<std::pair<juce::Rectangle<int>, juce::String>> captions;
};

/** Réglages du compresseur intégré. */
class CompEditor : public juce::Component, private juce::Timer
{
public:
    CompEditor (AppCore& core, CompUnit& unit);
    void paint (juce::Graphics& g) override;
    void resized() override;

private:
    void timerCallback() override { grMeter.setGainReductionDb (unit.getReductionDb()); }

    AppCore& core;
    CompUnit& unit;
    CompCurve curve;
    LevelMeter grMeter;
    std::unique_ptr<ParamSlider> threshold, ratio, attack, release, makeup;
    std::vector<std::pair<juce::Rectangle<int>, juce::String>> captions;
};

/**
    Fenêtre FX d'une piste, comme dans Reaper :
    à gauche la chaîne (ordre de traitement de haut en bas, case = actif / contourné, ▲▼ pour l'ordre, ✕ pour retirer),
    à droite les réglages de l'effet sélectionné (EQ, compresseur, ou l'interface du plugin VST3).
*/
class FxChainEditor : public juce::Component, public juce::TooltipClient, private juce::Timer
{
public:
    FxChainEditor (AppCore& core, int target);
    ~FxChainEditor() override;

    void paint (juce::Graphics& g) override;
    void resized() override;
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseMove (const juce::MouseEvent& e) override;
    void mouseExit (const juce::MouseEvent&) override  { hover = {}; repaint(); }
    void childBoundsChanged (juce::Component* child) override;
    juce::String getTooltip() override;

    void select (int index);
    int getTarget() const noexcept { return target; }

    /** Menu « Ajouter un effet » (aussi utilisé par la console). */
    static void showAddMenu (AppCore& core, int target, juce::Component* anchor, std::function<void (int)> onAdded);

    static constexpr int listWidth = 240;

private:
    void timerCallback() override;
    void rebuildEditor();
    void clearEditor();
    juce::Rectangle<int> rowBounds (int i) const;
    void resizeWindowToFit();

    struct Hover { int row = -1; int part = 0; };   // part : 1 = case, 2 = haut, 3 = bas, 4 = retirer, 0 = nom
    Hover hitRow (juce::Point<int> p) const;

    AppCore& core;
    const int target;
    int selected = 0;
    int lastSerial = -1;
    Hover hover;

    juce::TextButton addButton { fr ("+  Ajouter un effet") };
    std::shared_ptr<FxUnit> shownUnit;          // garde l'effet affiché en vie tant que son éditeur existe
    std::unique_ptr<juce::Component> editor;
    juce::Rectangle<int> editorArea;
    bool resizingFromEditor = false;
};

/** Recherche des plugins VST3 avec une fenêtre de progression ; `onDone` est appelé à la fin (fil message). */
void scanPluginsWithProgress (AppCore& core, std::function<void()> onDone = {});

/**
    Emplacements FX d'une tranche de console (comme les inserts de Reaper) : le nom des effets de la piste,
    clic = ouvrir la fenêtre FX sur cet effet, clic sur un emplacement vide = ajouter un effet.
*/
class FxSlots : public juce::Component, public juce::TooltipClient
{
public:
    FxSlots (AppCore& core, std::function<int()> targetGetter, int numRows = 2);

    void paint (juce::Graphics& g) override;
    void mouseUp (const juce::MouseEvent& e) override;
    juce::String getTooltip() override;
    /** À appeler régulièrement : repeint si la chaîne a changé. */
    void refresh();

    int getIdealHeight() const noexcept { return rows * 15 + (rows - 1) * 2; }

private:
    int rowAt (int y) const;

    AppCore& core;
    std::function<int()> getTarget;
    const int rows;
    juce::String signature;
};

/** Fenêtre flottante qui porte un FxChainEditor (une seule par piste). */
class FxWindow : public juce::DocumentWindow
{
public:
    /** Ouvre (ou ramène devant) la fenêtre FX de la cible, en sélectionnant l'effet `index` si >= 0. */
    static void show (AppCore& core, int target, int index = -1);
    /** Ferme toutes les fenêtres FX (avant de détruire le cœur). */
    static void closeAll();

    FxWindow (AppCore& core, int target);
    void closeButtonPressed() override;
    FxChainEditor& getEditor() { return *static_cast<FxChainEditor*> (getContentComponent()); }
};

} // namespace diligence
