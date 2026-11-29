#pragma once

#include "MixerView.h"
#include "RoutingView.h"
#include "SettingsView.h"

namespace diligence
{

/** Barre du haut : logo, navigation, état de l'interface audio (fréquence, buffer, latence, CPU, MIDI). */
class HeaderBar : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    explicit HeaderBar (AppCore& core);

    void paint (juce::Graphics& g) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseMove (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseDoubleClick (const juce::MouseEvent& e) override;

    std::function<void (int)> onPageSelected;
    void setPage (int index);

private:
    void timerCallback() override;

    AppCore& core;
    juce::OwnedArray<juce::TextButton> pages;
    juce::String deviceText, rateText, bufferText, latencyText;
    float cpu = 0.0f;
    bool deviceOk = false;
    int midiFlash = 0;
    juce::String lastMidi;
    juce::Rectangle<int> ratePill, bufferPill;   // cliquables : menu de réglage
    juce::OwnedArray<juce::TextButton> windowButtons;
    juce::ComponentDragger dragger;
    bool dragging = false;
    void toggleMaximised();
};

/** Barre d'infos (option « Aide au survol ») : décrit l'élément sous la souris. */
class InfoBar : public juce::Component, private juce::Timer
{
public:
    InfoBar() { startTimerHz (12); }
    void paint (juce::Graphics& g) override;

private:
    void timerCallback() override;
    juce::String text;
};

class MainComponent : public juce::Component, private juce::Timer
{
public:
    explicit MainComponent (AppCore& core);
    ~MainComponent() override;

    void paint (juce::Graphics& g) override;
    void resized() override;

private:
    AppCore& core;
    DiligenceLookAndFeel lookAndFeel;
    void timerCallback() override;
    HeaderBar header;
    InfoBar infoBar;
    int lastLayoutSerial = -1;
    int appRoutingCountdown = 0;
    static constexpr int infoHeight = 26;
    juce::TabbedComponent tabs { juce::TabbedButtonBar::TabsAtTop };
};

} // namespace diligence
