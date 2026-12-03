#pragma once

#include "Controls.h"
#include "../Core/AppCore.h"

namespace diligence
{

/**
    Grille VB-Matrix complète, comme celle de Coconut : lignes = entrées (IN) de chaque slot, colonnes = sorties (OUT).
    Slots : VAIO 1..8 (« VBMatrix In / Out n »), VASIO-8 … VASIO-512, lus dans la config de VB-Matrix.
    Un slot replié = une seule ligne / colonne : la case relie les deux slots canal par canal (1→1, 2→2…).
    Clic sur le nom d'un slot = le déplier (canaux par paires). Clic droit sur un nom VAIO = le renommer.
*/
class VbGrid : public juce::Component, public juce::TooltipClient
{
public:
    explicit VbGrid (AppCore& core);
    void paint (juce::Graphics& g) override;
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseMove (const juce::MouseEvent& e) override;
    void mouseExit (const juce::MouseEvent&) override   { hoverRow = hoverCol = -1; repaint(); }
    juce::String getTooltip() override;
    void refreshNames()                                 { rebuild(); }
    /** Relit la matrice (après un changement ailleurs) ; renvoie vrai si la taille a changé. */
    bool rebuild();
    /** Appelé quand la grille change de taille (slot déplié, slot ajouté…). */
    std::function<void()> onSizeChanged;

    static constexpr int nameW = 210, cell = 26, headH = 120;
    int getIdealWidth() const  { return nameW + (int) cols.size() * cell + 2; }
    int getIdealHeight() const { return headH + (int) rows.size() * cell + 2; }

private:
    struct Item
    {
        juce::String suid, label;
        int first = 1, count = 1;      // canaux first..first+count-1
        bool header = false, expanded = false, online = false;
        int slotChannels = 0;
    };
    std::vector<Item> buildItems (bool inputs) const;
    juce::String slotLabel (const MatrixModel::Slot& s, bool input) const;
    int rowAt (int y) const;
    int colAt (int x) const;
    /** 0 = rien, 1 = en partie, 2 = relié. */
    int cellState (const Item& r, const Item& c) const;
    void toggleCell (const Item& r, const Item& c);
    void renameVaio (const juce::String& suid, bool input);

    AppCore& core;
    std::vector<Item> rows, cols;
    juce::StringArray expandedIn, expandedOut;
    int hoverRow = -1, hoverCol = -1;
};

/**
    Vue « APPLIS → SORTIES » du patch : sur quelle sortie Windows joue chaque appli
    (Spotify → VBMatrix In 3, Discord → casque…), sons système de Windows compris.
    Même réglage que « Volume des applis et préférences de périphérique » de Windows, mais dans Diligence.
*/
class AppsView : public juce::Component, private juce::Timer
{
public:
    explicit AppsView (AppCore& core);

    void paint (juce::Graphics& g) override;
    void resized() override;
    void refresh (bool force = false);
    int getIdealHeight() const;
    int getIdealWidth() const;
    /** Appelé quand la taille idéale change : le conteneur (viewport) se remet à la bonne taille. */
    std::function<void()> onIdealSizeChanged;
    /** Faux : la grille VB-Matrix est dans la grille principale (GRILLE), ce panneau ne garde que les applis. */
    bool showVbGrid = true;

private:
    void timerCallback() override
    {
        matrixToggle.setToggleState (core.isMatrixAutoEnabled(), juce::dontSendNotification);   // la session peut être chargée après
        refresh();
        repaint (matrixArea);
    }
    void fillBox (juce::ComboBox& box, const juce::String& current);

    struct Row
    {
        juce::String name;
        bool running = false, system = false;
        juce::uint32 pid = 0;
        std::unique_ptr<juce::ComboBox> box;
        juce::Rectangle<int> area;
    };

    AppCore& core;
    std::vector<Row> rows;
    juce::StringArray outputs;
    juce::String signature;
    juce::TextButton refreshButton { fr ("Actualiser") };
    juce::Rectangle<int> header, matrixArea;
    juce::ToggleButton matrixToggle { fr ("Diligence lance VB-Matrix (caché) et le ferme en quittant") };
    juce::TextButton matrixButton { fr ("Relancer / repatcher") };
    VbGrid grid;
    juce::Rectangle<int> appsTitle;
};

} // namespace diligence
