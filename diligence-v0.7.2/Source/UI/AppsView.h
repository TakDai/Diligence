#pragma once

#include "Controls.h"
#include "../Core/AppCore.h"

namespace diligence
{

/**
    Grille VB-Matrix : « ce In va dans cette Out », comme la matrice de VB-Matrix, pilotée par Diligence.
    Lignes = VBMatrix In 1..8 (où jouent les applis), colonnes = VBMatrix Out 1..8 (micros que Diligence, Discord, OBS… écoutent).
    Double-clic sur un nom pour le renommer.
*/
class VbGrid : public juce::Component, public juce::TooltipClient
{
public:
    explicit VbGrid (AppCore& core);
    void paint (juce::Graphics& g) override;
    void resized() override;
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseMove (const juce::MouseEvent& e) override;
    void mouseExit (const juce::MouseEvent&) override   { hover = { -1, -1 }; repaint(); }
    juce::String getTooltip() override;
    void refreshNames();

    static constexpr int nameW = 250, cellW = 84, cellH = 34, headH = 58;
    int getIdealWidth() const  { return nameW + AppCore::numVb * cellW + 2; }
    int getIdealHeight() const { return headH + AppCore::numVb * cellH + 2; }

private:
    juce::Point<int> cellAt (juce::Point<int> p) const;
    AppCore& core;
    juce::OwnedArray<juce::Label> inLabels, outLabels;
    juce::Point<int> hover { -1, -1 };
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
    juce::TextButton refreshButton { "Actualiser" };
    juce::Rectangle<int> header, matrixArea;
    juce::ToggleButton matrixToggle { fr ("Diligence lance VB-Matrix (caché) et le ferme en quittant") };
    juce::TextButton matrixButton { fr ("Relancer / repatcher") };
    VbGrid grid;
    juce::Rectangle<int> appsTitle;
};

} // namespace diligence
