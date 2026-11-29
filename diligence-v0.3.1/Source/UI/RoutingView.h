#pragma once

#include "Controls.h"
#include "../Core/AppCore.h"

namespace diligence
{

/**
    Matrice de routage façon VB-Matrix : sources en lignes, destinations en colonnes,
    regroupées par familles repliables (clic sur l'en-tête d'un groupe).

    - Clic sur un point vide : connecter à 0 dB (glisser = peindre plusieurs points).
    - Clic sur un point connecté puis glisser vers le haut / bas : régler le gain (-60 à +12 dB).
    - Clic simple sur un point connecté : déconnecter.  Double-clic : remettre à 0 dB.
    - Clic droit : gains prédéfinis.
*/
class RoutingGrid : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit RoutingGrid (AppCore& core);

    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseMove (const juce::MouseEvent& e) override;
    void mouseExit (const juce::MouseEvent& e) override;
    void mouseDoubleClick (const juce::MouseEvent& e) override;

    /** Recalcule groupes et positions (après changement de nombre de voies ou repli). */
    void rebuildLayout();
    void updateMeters();
    void setAllCollapsed (bool collapsed);
    bool needsRebuild() const;

    static constexpr int cell = 24, groupBand = 22, rowHeader = 176, colHeader = 124;

private:
    struct Group { juce::String name; juce::Colour colour; int first = 0, count = 0; };
    struct Slot  { int index = -1; int group = 0; int pos = 0; int size = 0; bool header = false; };

    juce::Colour sourceColour (int src) const;
    juce::Colour destColour (int dst) const;
    const Slot* rowAt (int y) const;
    const Slot* colAt (int x) const;
    bool cellAt (juce::Point<int> p, int& src, int& dst) const;
    void showGainMenu (int src, int dst);

    AppCore& core;
    std::vector<Group> srcGroups, dstGroups;
    std::vector<Slot> rows, cols;
    std::array<bool, 8> srcCollapsed {}, dstCollapsed {};
    int layoutSources = -1, layoutDests = -1;

    enum class DragMode { None, Paint, Gain };
    DragMode dragMode = DragMode::None;
    bool dragConnect = true, dragMoved = false;
    int dragSrc = -1, dragDst = -1, lastDragSrc = -1, lastDragDst = -1;
    float dragStartDb = 0.0f;
    int hoverSrc = -1, hoverDst = -1;
    std::array<float, RoutingMatrix::maxDestinations> outLevels {};
};

/** Panneau « Entrées / sorties externes » : ce qui alimente les lignes Ext In et les colonnes Ext Out. */
class ExternalIoPanel : public juce::Component
{
public:
    explicit ExternalIoPanel (AppCore& core);

    void paint (juce::Graphics& g) override;
    void resized() override;
    void refreshLists();
    void updateStatus();
    int getIdealHeight() const;

    std::function<void()> onRoutingChanged;

private:
    struct Card
    {
        juce::Label title, status;
        juce::ComboBox box;
    };

    void fillInBox (int slot);
    void fillOutBox (int slot);

    AppCore& core;
    juce::Label inTitle, outTitle, help;
    juce::TextButton refreshButton { "Actualiser" };
    juce::OwnedArray<Card> inCards, outCards;
    juce::Array<AudioAppInfo> apps;
    juce::StringArray inDevices, outDevices;
};

class RoutingView : public juce::Component, private juce::Timer
{
public:
    explicit RoutingView (AppCore& core);
    void resized() override;
    void paint (juce::Graphics& g) override;

private:
    void timerCallback() override;

    AppCore& core;

    juce::Label title, help;
    juce::TextButton resetButton { fr ("Par défaut") };
    juce::TextButton directButton { fr ("Entrées → sorties") };
    juce::TextButton clearButton { "Tout effacer" };
    juce::TextButton foldButton { "Tout replier" }, unfoldButton { fr ("Tout déplier") };
    juce::Viewport viewport;
    RoutingGrid grid;

    juce::Viewport sideViewport;
    ExternalIoPanel ioPanel;
    int statusCountdown = 0, retryCountdown = 0;
};

} // namespace diligence
