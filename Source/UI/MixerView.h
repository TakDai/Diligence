#pragma once

#include "Controls.h"
#include "../Core/AppCore.h"
#include "FxView.h"

namespace diligence
{

/** Tranche de console : nom, PHASE, emplacements FX, SOLO / MUTE, pan, fader, vu-mètres entrée / sortie, valeur, LINK. */
class ChannelStripComponent : public juce::Component
{
public:
    ChannelStripComponent (AppCore& core, int channelIndex);

    void paint (juce::Graphics& g) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent& e) override;

    void updateMeter();
    const int channel;

private:
    AppCore& core;
    juce::Colour groupColour;
    juce::Rectangle<int> nameBox, panLegend;
    ParamButton phase, fxMono, monitor, solo, mute, link;
    FxSlots fxSlots;
    ParamSlider monitorLevel, pan, fader;
    LevelMeter inMeter, outMeter;
    bool lastLinkShown = false;
    bool lastMonitorOn = false;
};

/** Tranche de bus de routage : nom (double-clic pour renommer), MUTE, fader, vu-mètres L / R. */
class BusStripComponent : public juce::Component
{
public:
    BusStripComponent (AppCore& core, int busIndex);

    void paint (juce::Graphics& g) override;
    void resized() override;
    void updateMeter();
    void mouseDown (const juce::MouseEvent& e) override;

private:
    AppCore& core;
    const int bus;
    void showSendMenu();
    void refreshSendButton();

    juce::Label nameLabel;
    juce::TextButton sendButton;
    FxSlots fxSlots;
    ParamButton mute, fxMono;
    ParamSlider fader;
    LevelMeter meterL, meterR;
    int refreshCountdown = 0;
};

/** Page CONSOLE : tranches + groupes au centre, Retour casque + Master à droite. */
class MixerView : public juce::Component, private juce::Timer
{
public:
    explicit MixerView (AppCore& core);

    void paint (juce::Graphics& g) override;
    void resized() override;

private:
    void timerCallback() override;
    void showVisibilityMenu();
    void refreshMonitorOutputs();

    /** Porte les tranches et peint les bandeaux de section (MICROS, LIGNES, GROUPES). */
    struct StripHolder : public juce::Component
    {
        struct Section { juce::Rectangle<int> area; juce::String name; juce::Colour colour; };
        std::vector<Section> sections;
        void paint (juce::Graphics& g) override;
    };

    AppCore& core;
    juce::Viewport viewport;
    StripHolder stripHolder;
    juce::TextButton showButton, showAllButton { fr ("Tout afficher") };
    int lastLayoutSerial = -1;
    int lastMonitorOutputs = -1;
    juce::OwnedArray<ChannelStripComponent> strips;
    juce::OwnedArray<BusStripComponent> busStrips;

    juce::Rectangle<int> monitorArea, masterArea;
    juce::ComboBox monitorOutBox;
    ParamButton monitorPreFx, monitorDim, monitorMute;
    ParamSlider monitorGain;
    juce::String monitorLatencyText { "--" };
    juce::Colour monitorLatencyColour { Colours::textDim };

    ParamSlider masterFader;
    ParamButton masterMute;
    LevelMeter masterMeterL, masterMeterR;
};

} // namespace diligence
