#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "../Core/Parameter.h"
#include "../Midi/MidiMapper.h"

namespace diligence
{

namespace Colours
{
    // Fond et surfaces
    const juce::Colour background   { 0xff0e1014 };
    const juce::Colour panel        { 0xff161a21 };
    const juce::Colour panelLight   { 0xff1f242e };
    const juce::Colour raised       { 0xff272d39 };
    const juce::Colour border       { 0xff2c3341 };
    const juce::Colour text         { 0xffe8eaee };
    const juce::Colour textDim      { 0xff8a93a3 };

    // États
    const juce::Colour accent       { 0xff4ea1ff };
    const juce::Colour mute         { 0xffff5c63 };
    const juce::Colour solo         { 0xfffcc93a };
    const juce::Colour on           { 0xff35d07f };
    const juce::Colour learn        { 0xffd65cff };

    // Couleurs de groupe (tranches, matrice)
    const juce::Colour mic          { 0xff4ea1ff };
    const juce::Colour line         { 0xff2ec4b6 };
    const juce::Colour bus          { 0xfff5a524 };
    const juce::Colour ext          { 0xffb47cff };
    const juce::Colour master       { 0xffff7a7a };
    const juce::Colour output       { 0xff7bd88f };
}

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
    void drawScrollbar (juce::Graphics&, juce::ScrollBar&, int x, int y, int w, int h, bool vertical,
                        int thumbStart, int thumbSize, bool over, bool down) override;
    int getDefaultScrollbarWidth() override { return 10; }
};

/** Marque un slider rotatif comme bipolaire (arc depuis le centre : pan, gain d'EQ). */
inline void setBipolar (juce::Slider& s, bool b = true) { s.getProperties().set ("bipolar", b); }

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
class LevelMeter : public juce::Component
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
