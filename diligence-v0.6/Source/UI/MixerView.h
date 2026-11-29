#pragma once

#include "Controls.h"
#include "../Core/AppCore.h"

namespace diligence
{

/** Tranche de console : nom, PHASE / EQ / COMP / SOLO / MUTE, pan, fader, vu-mètres entrée / sortie, valeur, LINK. */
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
    juce::Colour groupColour;
    juce::Rectangle<int> nameBox, panLegend;
    ParamButton phase, eqOn, compOn, solo, mute, link;
    ParamSlider pan, fader;
    LevelMeter inMeter, outMeter;
    bool selected = false;
    bool lastLinkShown = false;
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
    ParamButton mute;
    ParamSlider fader;
    LevelMeter meterL, meterR;
    int refreshCountdown = 0;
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

/** Courbe de transfert du compresseur (entrée / sortie) + réduction de gain. */
class CompCurve : public juce::Component, private juce::Timer
{
public:
    explicit CompCurve (AppCore& c) : core (c) { startTimerHz (20); }
    void setChannel (int ch) { channel = ch; repaint(); }
    void paint (juce::Graphics& g) override;

private:
    void timerCallback() override { repaint(); }
    AppCore& core;
    int channel = 0;
};

/** Panneau du haut : égaliseur 4 bandes et compresseur de la voie sélectionnée. */
class ChannelDetailComponent : public juce::Component, private juce::Timer
{
public:
    explicit ChannelDetailComponent (AppCore& core);

    void setChannel (int ch);
    void paint (juce::Graphics& g) override;
    void resized() override;

private:
    void timerCallback() override;
    ParamSlider& knob (std::unique_ptr<ParamSlider>& s);

    AppCore& core;
    int channel = 0;

    juce::Rectangle<int> eqArea, compArea;
    std::vector<std::pair<juce::Rectangle<int>, juce::String>> captions;   // petites légendes peintes
    ParamButton eqOn, compOn;
    std::unique_ptr<ParamSlider> trim, lowGain, lowFreq, lmGain, lmFreq, lmQ, hmGain, hmFreq, hmQ, highGain, highFreq;
    std::unique_ptr<ParamSlider> threshold, ratio, attack, release, makeup;
    LevelMeter grMeter;
    EqCurve curve;
    CompCurve compCurve;
};

/** Page CONSOLE : réglages de la voie en haut, tranches + bus au centre, Master à droite. */
class MixerView : public juce::Component, private juce::Timer
{
public:
    explicit MixerView (AppCore& core);

    void paint (juce::Graphics& g) override;
    void resized() override;

private:
    void timerCallback() override;
    void select (int ch);
    void showVisibilityMenu();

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
    juce::Label visibilityHint;
    int lastLayoutSerial = -1;
    juce::OwnedArray<ChannelStripComponent> strips;
    juce::OwnedArray<BusStripComponent> busStrips;

    juce::Rectangle<int> masterArea;
    ParamSlider masterFader;
    ParamButton masterMute;
    LevelMeter masterMeterL, masterMeterR;

    ChannelDetailComponent detail;
};

} // namespace diligence
