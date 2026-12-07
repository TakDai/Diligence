#pragma once

#include "Controls.h"
#include "../Core/AppCore.h"
#include "FxView.h"

namespace diligence
{

/**
    Vue « Groupes » du patch : une carte par groupe (bus), lue de haut en bas.

        REÇOIT          ce qui entre dans le groupe (voies de la console, applis, micros virtuels…)
          ▼
        VOLUME          effets (FX) + fader + mute + vu-mètre du groupe
          ▼
        ENVOIE VERS     où part le groupe (sorties TASCAM, haut-parleurs / micros virtuels, OBS)

    C'est une façade de la matrice : chaque ligne d'une carte = des points de la grille.
    La première carte est le MASTER (le mix de la console).
*/
class GroupCard : public juce::Component, public juce::TooltipClient
{
public:
    GroupCard (AppCore& core, int bus);   // bus = -1 : Master

    void paint (juce::Graphics& g) override;
    void resized() override;
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseMove (const juce::MouseEvent& e) override;
    void mouseExit (const juce::MouseEvent& e) override;
    juce::String getTooltip() override;

    /** Relit la matrice ; renvoie vrai si le contenu a changé (hauteur à recalculer). */
    bool refresh();
    void updateMeters();
    int getIdealHeight() const;
    bool isUsed() const;
    int getBus() const noexcept { return bus; }

    bool isCollapsed() const noexcept { return collapsed; }
    void setCollapsed (bool c);
    int getCardWidth() const noexcept { return collapsed ? collapsedWidth : width; }
    int getSourceCount() const noexcept { return (int) sources.size(); }
    int getDestCount() const noexcept   { return (int) dests.size(); }
    std::function<void()> onLayoutChanged;
    std::function<void (int)> onDeleteRequested;

    static constexpr int width = 296;
    static constexpr int collapsedWidth = 112;

private:
    struct Row
    {
        juce::String label, detail, tip;
        juce::Colour colour;
        float gain = 1.0f;          // gain linéaire du point (L)
        bool fixed = false;         // ligne d'information (OBS, voies du master) : ni gain ni ✕
        std::function<void()> remove;
        std::function<void (float)> setGain;
        juce::Rectangle<int> bounds;
        // points de la grille de cette ligne ; canDry = la source a des effets possibles (voie, groupe) :
        // bouton FX = avec ou sans effets, envoi par envoi
        std::vector<std::pair<int, int>> points;
        bool canDry = false, dry = false;
        bool rawInput = false;   // entrée brute (IN n) : le bouton FX prend les effets de sa voie (BRUT par défaut)
        bool canMono = false, mono = false;   // bouton ST / MONO : envoi en stéréo ou (G+D)/2
    };
    void setRowDry (const Row& row, bool dry);
    void setRowMono (const Row& row, bool mono);
    static juce::Rectangle<int> fxPillArea (juce::Rectangle<int> rowBounds);
    static juce::Rectangle<int> monoPillArea (juce::Rectangle<int> rowBounds);

    void addSourceMenu();
    void addDestinationMenu();
    void showGainMenu (Row& row);
    void connectSource (int srcL, int srcR);
    int srcL() const;
    int srcR() const;
    int destL() const;
    int destR() const;
    juce::Colour accent() const;

    AppCore& core;
    const int bus;
    bool collapsed = false;
    float livePeak = 0.0f;
    juce::Label nameLabel;
    juce::TextButton collapseBtn { juce::String (juce::CharPointer_UTF8 ("\xe2\x88\x92")) };   // − / +
    juce::TextButton deleteBtn { juce::String (juce::CharPointer_UTF8 ("\xc3\x97")) };         // × supprimer
    juce::TextButton addSource { fr ("+  Ajouter une source") }, addDest { fr ("+  Ajouter une destination") };
    ParamSlider fader;
    ParamButton mute;
    LevelMeter meterL, meterR;
    std::unique_ptr<FxSlots> fxSlots;   // effets du groupe (pas pour le Master)

    std::vector<Row> sources, dests;
    juce::String signature;
    juce::Rectangle<int> srcTitle, volTitle, dstTitle;
    int hoverRow = -1;          // index dans sources puis dests
    bool hoverRemove = false;
};

class FlowView : public juce::Component
{
public:
    explicit FlowView (AppCore& core);

    void paint (juce::Graphics& g) override;
    void resized() override;
    void refresh();
    void updateMeters();

    /** Hauteur minimale (celle du viewport) : les cartes s'étirent jusqu'en bas. */
    void setMinimumHeight (int h) { minHeight = h; layout(); }

private:
    void layout();
    void paintCableDiagram (juce::Graphics& g, juce::Rectangle<int> area);

    AppCore& core;
    juce::OwnedArray<GroupCard> cards;
    std::array<bool, AudioEngine::numBuses> revealed {};
    juce::TextButton newGroup { fr ("+  Nouveau groupe") };
    juce::TextButton toggleAllCollapse { fr ("Tout réduire") };
    juce::TextButton toggleDiagram { fr ("Schéma câblage") };
    bool showDiagram = true;
    juce::Rectangle<int> diagramBounds;
    int minHeight = 400;
};

} // namespace diligence
