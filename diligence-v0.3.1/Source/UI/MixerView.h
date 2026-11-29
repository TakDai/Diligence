#pragma once

#include "Controls.h"
#include "../Core/AppCore.h"

namespace diligence
{

/** Tranche de console : phase, link, EQ/Comp on, pan, fader, vu-mètre, mute, solo. */
class ChannelStripComponent : public juce::Component
{
public:
    ChannelStripComponent (AppCore& core, int channelIndex);

    void paint (juce::Graphics& g) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent& e) override;

    void updateMeter();
    void setSelected (bool s) { selected = s; repaint(); }

    std::function<void (int)> onSelect;
    const int channel;

private:
    AppCore& core;
    juce::Label nameLabel;
    ParamButton phase, link, eqOn, compOn, mute, solo;
    ParamSlider pan, fader;
    LevelMeter meter;
    juce::Colour groupColour;
    bool selected = false;
    bool lastLinkShown = false;
};

/** Tranche de bus de routage : nom (double-clic pour renommer), fader, mute, vu-mètres L/R. */
class BusStripComponent : public juce::Component
{
public:
    BusStripComponent (AppCore& core, int busIndex);

    void paint (juce::Graphics& g) override;
    void resized() override;
    void updateMeter();

private:
    AppCore& core;
    const int bus;
    juce::Label nameLabel, typeLabel;
    ParamSlider fader;
    ParamButton mute;
    LevelMeter meterL, meterR;
};

/** Courbe de réponse de l'EQ 4 bandes. */
class EqCurve : public juce::Component, private juce::Timer
{
public:
    explicit EqCurve (AppCore& c) : core (c) { startTimerHz (20); }
    void setChannel (int ch) { channel = ch; repaint(); }
    void paint (juce::Graphics& g) override;

private:
    void timerCallback() override { repaint(); }
    AppCore& core;
    int channel = 0;
};

/** Panneau de détail du canal sélectionné : trim, EQ 4 bandes, compresseur. */
class ChannelDetailComponent : public juce::Component, private juce::Timer
{
public:
    explicit ChannelDetailComponent (AppCore& core);

    void setChannel (int ch);
    void paint (juce::Graphics& g) override;
    void resized() override;

private:
    void timerCallback() override;

    AppCore& core;
    int channel = 0;

    juce::Label title;
    ParamSlider trim;
    ParamButton eqOn, compOn;
    ParamSlider lowGain, lowFreq, lmGain, lmFreq, lmQ, hmGain, hmFreq, hmQ, highGain, highFreq;
    ParamSlider threshold, ratio, attack, release, makeup;
    LevelMeter grMeter;
    EqCurve curve;

    juce::OwnedArray<juce::Label> captions;
    void addCaption (const juce::String& text, juce::Component& under);
};

/** Onglet Mixeur : tranches + master + panneau de détail. */
class MixerView : public juce::Component, private juce::Timer
{
public:
    explicit MixerView (AppCore& core);

    void paint (juce::Graphics& g) override;
    void resized() override;

private:
    void timerCallback() override;
    void select (int ch);
    juce::Rectangle<int> getMasterArea() const;

    AppCore& core;
    juce::Viewport viewport;
    juce::Component stripHolder;
    juce::OwnedArray<ChannelStripComponent> strips;
    juce::OwnedArray<BusStripComponent> busStrips;

    // master
    juce::Label masterLabel;
    ParamSlider masterFader;
    ParamButton masterMute;
    LevelMeter masterMeterL, masterMeterR;

    ChannelDetailComponent detail;
};

} // namespace diligence
