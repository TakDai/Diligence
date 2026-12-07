#pragma once

#include "Controls.h"
#include "FlowView.h"
#include "AppsView.h"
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

    /** Recalcule groupes et positions (après changement de nombre de voies, repli ou mode). */
    void rebuildLayout();
    void updateMeters();
    void setAllCollapsed (bool collapsed);
    bool needsRebuild() const;

    /** Vue stéréo : une ligne par source stéréo, une colonne par paire de sorties (patch L/R en un clic). */
    void setStereoView (bool stereo);
    bool isStereoView() const noexcept { return stereo; }

    /** Masque les groupes, slots et canaux non utilisés. */
    void setHideUnused (bool hide);
    bool isHideUnused() const noexcept { return hideUnused; }
    void showAllHidden();
    bool hasHiddenItems() const noexcept { return ! srcHiddenGroups.isEmpty() || ! dstHiddenGroups.isEmpty() || ! hiddenVbInSlots.isEmpty() || ! hiddenVbOutSlots.isEmpty(); }

    void setScrollOffset (int x, int y);
    void repaintRowHeaders();
    int getRowHeaderWidth() const noexcept { return rowHeader; }
    int getColHeaderHeight() const noexcept { return colHeader; }

    static constexpr int cell = 24, groupBand = 22;

private:
    // vb : VAIO1..8 (lignes = VBMatrix In n / Out n, colonnes = VBMatrix Out n / In n).
    // vbExtra : VASIO8..VASIO512 et autres slots de VB-Matrix (ASIO, VBAN, WDM...).
    struct Group { juce::String id, name; juce::Colour colour; int first = 0, count = 0; bool stereo = false; bool vb = false; bool vbExtra = false; };
    struct Slot
    {
        int index = -1;
        int group = 0;
        int pos = 0;
        int size = 0;
        bool header = false;
        int width = 1;
        juce::String vbSuid;
        int vbFirst = 1;
        int vbCount = 0;
        bool vbSlotHeader = false;
    };
    struct CellState { int connected = 0, total = 0; float gain = 0.0f; bool dry = false, mono = false, fx = false; };
    bool canBeDry (const Slot& r) const;
    bool canBeFx (const Slot& r) const;    // entrée brute (IN n) : peut prendre les effets de sa voie   // source avec une chaîne d'effets possible : voie de la console, groupe

    std::vector<std::pair<int, int>> links (const Slot& r, const Slot& c) const;
    std::vector<std::pair<int, int>> vbLinks (const Slot& r, const Slot& c) const;
    CellState stateOf (const Slot& r, const Slot& c) const;
    void setGain (const Slot& r, const Slot& c, float gain);
    juce::String rowName (const Slot& r) const;
    juce::String colName (const Slot& c) const;
    juce::Colour sourceColour (int src) const;
    juce::Colour rowColour (const Slot& r) const;
    const Slot* rowAt (int y) const;
    const Slot* colAt (int x) const;
    bool isCellRoutable (const Slot& r, const Slot& c) const;
    bool cellAt (juce::Point<int> p, const Slot*& row, const Slot*& col) const;
    void showGainMenu (const Slot& r, const Slot& c);
    void showGroupMenu (bool isSource, const Group& grp);
    void showVbSlotMenu (bool isInput, const Slot& s);
    void renameVaio (const juce::String& suid, bool input);
    bool isVbRow (const Slot& r) const { return ! r.header && r.vbSuid.isNotEmpty(); }
    bool isVbCol (const Slot& c) const { return ! c.header && c.vbSuid.isNotEmpty(); }
    int vbOfRow (const Slot& r) const;
    int vbOfCol (const Slot& c) const;

    AppCore& core;
    bool stereo = true;
    bool hideUnused = false;
    int rowHeader = 240, colHeader = 160;
    int scrollX = 0, scrollY = 0;
    std::vector<Group> srcGroups, dstGroups;
    std::vector<Slot> rows, cols;
    juce::StringArray srcCollapsed, dstCollapsed;
    juce::StringArray srcHiddenGroups, dstHiddenGroups;
    juce::StringArray hiddenVbInSlots, hiddenVbOutSlots;
    juce::StringArray vbExpandedIn, vbExpandedOut;
    int layoutSources = -1, layoutDests = -1, layoutVbSlots = -1, layoutSerial = -1, layoutModuleMask = -1;
    bool layoutVbFixed = false;

    enum class DragMode { None, Paint, Gain, ResizeRowHeader, ResizeColHeader };
    DragMode dragMode = DragMode::None;
    bool dragMoved = false;
    int dragRow = -1, dragCol = -1, lastPaintRow = -1, lastPaintCol = -1;
    float dragStartDb = 0.0f;
    int hoverRow = -1, hoverCol = -1;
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
    juce::TextButton refreshButton { fr ("Actualiser") };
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
    void paintOverChildren (juce::Graphics& g) override { navIndicator.paint (g); }

private:
    void timerCallback() override;
    void setSimpleMode (bool simple);
    NavIndicator navIndicator { *this, false };
    Tween appsAnim;   // ouverture / fermeture du bandeau APPLIS WINDOWS

    AppCore& core;
    bool simpleMode = true;

    juce::TextButton groupsButton { fr ("GROUPES") }, gridButton { fr ("GRILLE") };
    juce::TextButton appsFold;   // bandeau repliable de la grille : VB-Matrix et sortie Windows de chaque appli
    bool appsShown = true;
    juce::Viewport flowViewport;
    FlowView flow;
    juce::Viewport appsViewport;
    AppsView apps;

    juce::Label title, help;
    juce::TextButton resetButton { fr ("Par défaut") };
    juce::TextButton directButton { fr ("Entrées → sorties") };
    juce::TextButton clearButton { fr ("Tout effacer") };
    juce::TextButton foldButton { fr ("Tout replier") }, unfoldButton { fr ("Tout déplier") };
    juce::TextButton hideUnusedButton { fr ("Masquer inutilisés") };
    juce::TextButton stereoButton { fr ("STÉRÉO") }, monoButton { "MONO (L / R)" };
    struct StickyViewport : public juce::Viewport
    {
        std::function<void (int, int)> onScroll;
        void visibleAreaChanged (const juce::Rectangle<int>& area) override
        {
            if (onScroll) onScroll (area.getX(), area.getY());
        }
    };
    StickyViewport viewport;
    RoutingGrid grid;

    juce::Viewport sideViewport;
    ExternalIoPanel ioPanel;
    int statusCountdown = 0, retryCountdown = 0;
};

} // namespace diligence
