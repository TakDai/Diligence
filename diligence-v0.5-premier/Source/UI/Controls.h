#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "../Core/Parameter.h"
#include "../Midi/MidiMapper.h"

namespace diligence
{

namespace Colours
{
    // Fond et surfaces (style console : noir / gris anthracite)
    const juce::Colour background   { 0xff151515 };
    const juce::Colour panel        { 0xff1f1f1f };
    const juce::Colour panelLight   { 0xff2b2b2b };
    const juce::Colour raised       { 0xff3a3a3a };
    const juce::Colour border       { 0xff444444 };
    const juce::Colour text         { 0xffe8e8e8 };
    const juce::Colour textDim      { 0xff9c9c9c };

    // Afficheurs numériques (orange sur noir)
    const juce::Colour lcd          { 0xffff8f1f };
    const juce::Colour lcdBack      { 0xff080808 };

    // États
    const juce::Colour accent       { 0xff4aa8e8 };
    const juce::Colour mute         { 0xffff4d4d };
    const juce::Colour solo         { 0xffffc933 };
    const juce::Colour on           { 0xff4cd964 };
    const juce::Colour learn        { 0xffd65cff };

    // Couleurs de groupe (petits repères : tranches, matrice)
    const juce::Colour mic          { 0xff4aa8e8 };
    const juce::Colour line         { 0xff2ec4b6 };
    const juce::Colour bus          { 0xfff5a524 };
    const juce::Colour ext          { 0xffb47cff };
    const juce::Colour master       { 0xffff6060 };
    const juce::Colour output       { 0xff7bd88f };
}

/** Fond texturé (métal brossé sombre) pour les grands panneaux. */
void paintTexture (juce::Graphics& g, juce::Rectangle<int> area, juce::Colour base = Colours::background);

/** Cadre de section façon console : fond texturé + filet bleu + titre en capitales. */
void paintSectionFrame (juce::Graphics& g, juce::Rectangle<int> area, const juce::String& title);

class DiligenceLookAndFeel : public juce::LookAndFeel_V4
{
public:
    DiligenceLookAndFeel();

    void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float pos, float minPos, float maxPos,
                           juce::Slider::SliderStyle, juce::Slider&) override;
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float startAngle, float endAngle,
                           juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour& bg, bool over, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool over, bool down) override;
    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    juce::Label* createSliderTextBox (juce::Slider&) override;
    juce::Slider::SliderLayout getSliderLayout (juce::Slider&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool over, bool down) override;
    void drawPopupMenuBackground (juce::Graphics&, int w, int h) override;
    void drawScrollbar (juce::Graphics&, juce::ScrollBar&, int x, int y, int w, int h, bool vertical,
                        int thumbStart, int thumbSize, bool over, bool down) override;
    int getDefaultScrollbarWidth() override { return 10; }
};

/** Marque un slider rotatif comme bipolaire (arc depuis le centre : pan, gain d'EQ). */
inline void setBipolar (juce::Slider& s, bool b = true) { s.getProperties().set ("bipolar", b); }

/** Couleur du capuchon d'un fader (rouge pour le Master, comme sur une console). */
inline void setCapColour (juce::Slider& s, juce::Colour c) { s.getProperties().set ("cap", (juce::int64) c.getARGB()); }

/** Couleur de groupe d'un composant (barre de couleur, arc des potards). */
inline void setGroupColour (juce::Slider& s, juce::Colour c) { s.setColour (juce::Slider::rotarySliderFillColourId, c); s.setColour (juce::Slider::trackColourId, c); }

/** Menu clic droit commun : MIDI Learn / Oublier / Valeur par défaut. */
void showParameterMenu (juce::Component& target, Parameter& p, MidiMapper& midi);

/** Slider lié à un Parameter (rafraîchi à 30 Hz pour refléter le MIDI). */
class ParamSlider : public juce::Slider, private juce::Timer
{
public:
    ParamSlider (MidiMapper& midiIn, juce::Slider::SliderStyle style);

    void setParameter (Parameter* p);
    Parameter* getParameter() const noexcept { return param; }

    void mouseDown (const juce::MouseEvent& e) override;
    juce::String getTextFromValue (double v) override;
    void paint (juce::Graphics& g) override;

private:
    void timerCallback() override;

    MidiMapper& midi;
    Parameter* param = nullptr;
};

/** Bouton on/off lié à un Parameter. */
class ParamButton : public juce::TextButton, private juce::Timer
{
public:
    ParamButton (MidiMapper& midiIn, const juce::String& label, juce::Colour onColour);

    void setParameter (Parameter* p);
    void mouseDown (const juce::MouseEvent& e) override;
    void paintOverChildren (juce::Graphics& g) override;

private:
    using juce::TextButton::clicked;
    void clicked (const juce::ModifierKeys& mods) override;
    void timerCallback() override;

    MidiMapper& midi;
    Parameter* param = nullptr;
};

/** Vu-mètre vertical avec retombée et maintien de crête. */
class LevelMeter : public juce::Component, public juce::SettableTooltipClient
{
public:
    /** Appeler à intervalle régulier avec la crête linéaire mesurée. */
    void pushPeak (float linearPeak);
    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent&) override { clip = false; repaint(); }   // clic = effacer le témoin de saturation

    /** Mode réduction de gain (barre qui descend depuis le haut). */
    bool gainReductionMode = false;
    void setGainReductionDb (float db) { level = juce::jlimit (0.0f, 1.0f, -db / 24.0f); repaint(); }

private:
    float level = 0.0f, hold = 0.0f;
    int holdFrames = 0;
    bool clip = false;
};

} // namespace diligence
