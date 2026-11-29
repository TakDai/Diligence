#include "MainComponent.h"

namespace diligence
{

//==============================================================================
HeaderBar::HeaderBar (AppCore& c) : core (c)
{
    const char* names[] = { "CONSOLE", "MATRICE", "INTERFACE & MIDI" };
    for (int i = 0; i < 3; ++i)
    {
        auto* b = pages.add (new juce::TextButton (fr (names[i])));
        b->setColour (juce::TextButton::buttonOnColourId, Colours::accent);
        b->setRadioGroupId (1001);
        b->setClickingTogglesState (true);
        b->onClick = [this, i] { if (onPageSelected) onPageSelected (i); };
        addAndMakeVisible (b);
    }
    pages[0]->setToggleState (true, juce::dontSendNotification);
    startTimerHz (5);
}

void HeaderBar::setPage (int index)
{
    if (juce::isPositiveAndBelow (index, pages.size()))
        pages[index]->setToggleState (true, juce::dontSendNotification);
}

void HeaderBar::timerCallback()
{
    auto* dev = core.deviceManager.getCurrentAudioDevice();
    deviceOk = dev != nullptr;
    if (dev != nullptr)
    {
        const double sr = dev->getCurrentSampleRate();
        const int bs = dev->getCurrentBufferSizeSamples();
        deviceText = core.deviceManager.getCurrentAudioDeviceType() + "  " + dev->getName();
        rateText = juce::String (sr / 1000.0, 1) + " kHz";
        bufferText = juce::String (bs) + fr (" éch.");
        const double ms = sr > 0 ? 1000.0 * (dev->getInputLatencyInSamples() + dev->getOutputLatencyInSamples() + bs) / sr : 0.0;
        latencyText = juce::String (ms, 1) + " ms";
        cpu = (float) core.deviceManager.getCpuUsage();
    }
    else
    {
        deviceText = fr ("Aucune interface audio");
        rateText = bufferText = latencyText = "--";
        cpu = 0.0f;
    }

    const auto m = core.midi.getLastMessageDescription();
    if (m != lastMidi) { lastMidi = m; midiFlash = 3; }
    else if (midiFlash > 0) --midiFlash;

    repaint();
}

void HeaderBar::paint (juce::Graphics& g)
{
    auto r = getLocalBounds();
    g.setColour (Colours::panel);
    g.fillRect (r);
    g.setColour (Colours::border);
    g.drawHorizontalLine (getHeight() - 1, 0.0f, (float) getWidth());

    // Logo
    auto logo = r.removeFromLeft (190).reduced (16, 0);
    auto mark = logo.removeFromLeft (26).withSizeKeepingCentre (22, 22).toFloat();
    juce::ColourGradient grad (Colours::accent, mark.getX(), mark.getY(), Colours::ext, mark.getRight(), mark.getBottom(), false);
    g.setGradientFill (grad);
    g.fillRoundedRectangle (mark, 6.0f);
    g.setColour (juce::Colours::black.withAlpha (0.7f));
    for (int i = 0; i < 3; ++i)
    {
        const float hgt = mark.getHeight() * (0.35f + 0.2f * (float) ((i + 1) % 3));
        g.fillRoundedRectangle (mark.getX() + 5.0f + (float) i * 5.0f, mark.getCentreY() - hgt * 0.5f, 2.5f, hgt, 1.0f);
    }
    logo.removeFromLeft (8);
    g.setColour (Colours::text);
    g.setFont (juce::FontOptions (17.0f, juce::Font::bold));
    g.drawText ("DILIGENCE", logo, juce::Justification::centredLeft);

    // Pastilles d'état (à droite)
    auto right = getLocalBounds().reduced (12, 10);
    auto pill = [&] (const juce::String& label, const juce::String& value, int w, juce::Colour dot) -> juce::Rectangle<int>
    {
        const auto area = right.removeFromRight (w);
        auto p = area.toFloat();
        right.removeFromRight (6);
        g.setColour (Colours::panelLight);
        g.fillRoundedRectangle (p, 6.0f);
        g.setColour (Colours::border);
        g.drawRoundedRectangle (p.reduced (0.5f), 6.0f, 1.0f);
        auto inner = p.reduced (8.0f, 0.0f);
        if (! dot.isTransparent())
        {
            g.setColour (dot);
            g.fillEllipse (inner.removeFromLeft (8.0f).withSizeKeepingCentre (7.0f, 7.0f));
            inner.removeFromLeft (5.0f);
        }
        g.setFont (juce::FontOptions (9.5f, juce::Font::bold));
        g.setColour (Colours::textDim);
        g.drawText (label, inner.removeFromTop (inner.getHeight() * 0.45f), juce::Justification::bottomLeft);
        g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        g.setColour (Colours::text);
        g.drawText (value, inner, juce::Justification::topLeft);
        return area;
    };

    pill ("MIDI", midiFlash > 0 ? "actif" : "--", 74, midiFlash > 0 ? Colours::learn : Colours::raised);

    // CPU avec barre
    {
        auto p = right.removeFromRight (110).toFloat();
        right.removeFromRight (6);
        g.setColour (Colours::panelLight);
        g.fillRoundedRectangle (p, 6.0f);
        g.setColour (Colours::border);
        g.drawRoundedRectangle (p.reduced (0.5f), 6.0f, 1.0f);
        auto inner = p.reduced (8.0f, 6.0f);
        g.setFont (juce::FontOptions (9.5f, juce::Font::bold));
        g.setColour (Colours::textDim);
        g.drawText ("CPU", inner.removeFromTop (11.0f), juce::Justification::left);
        g.setColour (Colours::text);
        g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        g.drawText (juce::String (cpu * 100.0f, 0) + " %", inner.removeFromRight (40.0f), juce::Justification::centredRight);
        auto bar = inner.withSizeKeepingCentre (inner.getWidth() - 4.0f, 5.0f);
        g.setColour (Colours::background);
        g.fillRoundedRectangle (bar, 2.5f);
        g.setColour (cpu > 0.7f ? Colours::mute : (cpu > 0.4f ? Colours::solo : Colours::on));
        g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * juce::jlimit (0.0f, 1.0f, cpu)), 2.5f);
    }

    pill ("LATENCE", latencyText, 82, {});
    bufferPill = pill (juce::String ("BUFFER ") + juce::String (juce::CharPointer_UTF8 ("\xe2\x96\xbe")), bufferText, 82, {});
    ratePill = pill (fr ("FRÉQUENCE ▾"), rateText, 86, {});
    pill ("INTERFACE", deviceText, juce::jmin (300, juce::jmax (160, right.getWidth() - 420)),
          deviceOk ? (core.isProfileDeviceActive() ? Colours::on : Colours::solo) : Colours::mute);
}

void HeaderBar::mouseMove (const juce::MouseEvent& e)
{
    const bool over = ratePill.contains (e.getPosition()) || bufferPill.contains (e.getPosition());
    setMouseCursor (over ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
    setTooltip (over ? fr ("Cliquer pour régler") : juce::String());
}

void HeaderBar::mouseDown (const juce::MouseEvent& e)
{
    auto* dev = core.deviceManager.getCurrentAudioDevice();
    if (dev == nullptr)
        return;

    juce::PopupMenu m;
    if (bufferPill.contains (e.getPosition()))
    {
        const double sr = dev->getCurrentSampleRate() > 0 ? dev->getCurrentSampleRate() : 48000.0;
        m.addSectionHeader ("Taille de buffer");
        for (auto b : core.getAvailableBufferSizes())
            m.addItem (b, juce::String (b) + fr (" éch.  (") + juce::String (1000.0 * b / sr, 1) + " ms)", true,
                       b == dev->getCurrentBufferSizeSamples());
        if (core.isBufferSizeLockedByDriver())
            m.addItem (-2, fr ("(imposé par le pilote)"), false);
        m.addSeparator();
        m.addItem (-1, fr ("Panneau du pilote…"), core.hasDriverPanel());
        m.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (bufferPill)),
                         [this] (int r)
                         {
                             if (r == -1)    core.showDriverPanel();
                             else if (r > 0) core.setBufferSize (r);
                         });
    }
    else if (ratePill.contains (e.getPosition()))
    {
        m.addSectionHeader (fr ("Fréquence d'échantillonnage"));
        for (auto r : core.getAvailableSampleRates())
            m.addItem (juce::roundToInt (r), juce::String (r / 1000.0, 1) + " kHz", true,
                       juce::approximatelyEqual (r, dev->getCurrentSampleRate()));
        m.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (ratePill)),
                         [this] (int r) { if (r > 0) core.setSampleRate ((double) r); });
    }
}

void HeaderBar::resized()
{
    auto r = getLocalBounds().reduced (0, 11);
    r.removeFromLeft (200);
    const int widths[] = { 104, 104, 156 };
    for (int i = 0; i < pages.size(); ++i)
    {
        pages[i]->setBounds (r.removeFromLeft (widths[i]));
        r.removeFromLeft (6);
    }
}

//==============================================================================
MainComponent::MainComponent (AppCore& c) : core (c), header (c)
{
    setLookAndFeel (&lookAndFeel);

    tabs.addTab ("Console", Colours::background, new MixerView (core), true);
    tabs.addTab ("Matrice", Colours::background, new RoutingView (core), true);
    tabs.addTab ("Interface & MIDI", Colours::background, new SettingsView (core), true);
    tabs.setTabBarDepth (0);           // navigation dans la barre du haut
    tabs.setOutline (0);
    addAndMakeVisible (tabs);

    header.onPageSelected = [this] (int i) { tabs.setCurrentTabIndex (i); };
    addAndMakeVisible (header);

    setSize (1720, 960);
}

MainComponent::~MainComponent()
{
    setLookAndFeel (nullptr);
}

void MainComponent::paint (juce::Graphics& g)
{
    g.fillAll (Colours::background);
}

void MainComponent::resized()
{
    auto r = getLocalBounds();
    header.setBounds (r.removeFromTop (58));
    tabs.setBounds (r);
}

} // namespace diligence
