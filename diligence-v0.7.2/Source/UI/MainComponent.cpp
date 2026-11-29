#include "MainComponent.h"
#include "Tray.h"

namespace diligence
{

//==============================================================================
HeaderBar::HeaderBar (AppCore& c) : core (c)
{
    const char* names[] = { "CONSOLE", "MATRICE", "PARAMÈTRES" };
    for (int i = 0; i < 3; ++i)
    {
        auto* b = pages.add (new juce::TextButton (fr (names[i])));
        b->setColour (juce::TextButton::buttonOnColourId, Colours::accent);
        b->setRadioGroupId (1001);
        b->getProperties().set ("nav", true);
        b->setClickingTogglesState (true);
        b->onClick = [this, i] { if (onPageSelected) onPageSelected (i); };
        addAndMakeVisible (b);
    }
    pages[0]->setToggleState (true, juce::dontSendNotification);

    // boutons de la fenêtre (réduire, agrandir, fermer)
    const char* glyphs[] = { "\xe2\x80\x94", "\xe2\x96\xa1", "\xe2\x9c\x95" };
    for (int i = 0; i < 3; ++i)
    {
        auto* b = windowButtons.add (new juce::TextButton (juce::String (juce::CharPointer_UTF8 (glyphs[i]))));
        b->getProperties().set ("winbtn", i);
        addAndMakeVisible (b);
    }
    windowButtons[0]->setTooltip (fr ("Réduire (dans la zone de notification si l'option est active, voir Paramètres → Session)"));
    windowButtons[1]->setTooltip ("Agrandir / restaurer");
    windowButtons[2]->setTooltip ("Fermer");
    windowButtons[0]->onClick = [this] { Tray::minimiseRequested (*this); };
    windowButtons[1]->onClick = [this] { toggleMaximised(); };
    windowButtons[2]->onClick = [] { Tray::closeRequested(); };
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
    paintTexture (g, r, juce::Colour (0xff262626));
    g.setColour (juce::Colours::black);
    g.fillRect (r.removeFromBottom (3));   // les onglets se posent sur ce filet

    // Logo
    auto logo = r.removeFromLeft (170).reduced (14, 0);
    auto mark = logo.removeFromLeft (26).withSizeKeepingCentre (22, 22).toFloat();
    g.setColour (Colours::lcd);
    g.fillRect (mark);
    g.setColour (juce::Colours::black.withAlpha (0.7f));
    for (int i = 0; i < 3; ++i)
    {
        const float hgt = mark.getHeight() * (0.35f + 0.2f * (float) ((i + 1) % 3));
        g.fillRect (mark.getX() + 5.0f + (float) i * 5.0f, mark.getCentreY() - hgt * 0.5f, 2.5f, hgt);
    }
    logo.removeFromLeft (8);
    g.setColour (Colours::text);
    g.setFont (juce::FontOptions (17.0f, juce::Font::bold));
    g.drawText ("DILIGENCE", logo, juce::Justification::centredLeft);

    // Pastilles d'état (à droite)
    auto right = getLocalBounds().withTrimmedBottom (3).reduced (8, 6);
    right.removeFromRight (3 * 40 + 8);   // boutons de la fenêtre
    auto pill = [&] (const juce::String& label, const juce::String& value, int w, juce::Colour dot) -> juce::Rectangle<int>
    {
        const auto area = right.removeFromRight (w);
        auto p = area.toFloat();
        right.removeFromRight (6);
        g.setColour (Colours::lcdBack);
        g.fillRect (p);
        g.setColour (Colours::border);
        g.drawRect (p, 1.0f);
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
        g.setColour (Colours::lcd);
        g.drawText (value, inner, juce::Justification::topLeft);
        return area;
    };

    pill ("MIDI", midiFlash > 0 ? "actif" : "--", 74, midiFlash > 0 ? Colours::learn : Colours::raised);

    // CPU avec barre
    {
        auto p = right.removeFromRight (110).toFloat();
        right.removeFromRight (6);
        g.setColour (Colours::lcdBack);
        g.fillRect (p);
        g.setColour (Colours::border);
        g.drawRect (p, 1.0f);
        auto inner = p.reduced (8.0f, 6.0f);
        g.setFont (juce::FontOptions (9.5f, juce::Font::bold));
        g.setColour (Colours::textDim);
        g.drawText ("CPU", inner.removeFromTop (11.0f), juce::Justification::left);
        g.setColour (Colours::lcd);
        g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        g.drawText (juce::String (cpu * 100.0f, 0) + " %", inner.removeFromRight (40.0f), juce::Justification::centredRight);
        auto bar = inner.withSizeKeepingCentre (inner.getWidth() - 4.0f, 5.0f);
        g.setColour (Colours::background);
        g.fillRect (bar);
        g.setColour (cpu > 0.7f ? Colours::mute : (cpu > 0.4f ? Colours::solo : Colours::on));
        g.fillRect (bar.withWidth (bar.getWidth() * juce::jlimit (0.0f, 1.0f, cpu)));
    }

    pill ("LATENCE", latencyText, 82, {});
    bufferPill = pill (juce::String ("BUFFER ") + juce::String (juce::CharPointer_UTF8 ("\xe2\x96\xbe")), bufferText, 82, {});
    ratePill = pill (fr ("FRÉQUENCE ▾"), rateText, 86, {});
    pill ("INTERFACE", deviceText, juce::jmin (300, juce::jmax (160, right.getWidth() - 420)),
          deviceOk ? (core.isProfileDeviceActive() ? Colours::on : Colours::solo) : Colours::mute);
}

void HeaderBar::mouseDrag (const juce::MouseEvent& e)
{
    if (auto* w = getTopLevelComponent(); w != nullptr && dragging)
        if (auto* rw = dynamic_cast<juce::ResizableWindow*> (w); rw == nullptr || ! rw->isFullScreen())
            dragger.dragComponent (w, e.getEventRelativeTo (w), nullptr);
}

void HeaderBar::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (! ratePill.contains (e.getPosition()) && ! bufferPill.contains (e.getPosition()))
        toggleMaximised();
}

void HeaderBar::toggleMaximised()
{
    if (auto* rw = dynamic_cast<juce::ResizableWindow*> (getTopLevelComponent()))
        rw->setFullScreen (! rw->isFullScreen());
}

void HeaderBar::mouseMove (const juce::MouseEvent& e)
{
    const bool over = ratePill.contains (e.getPosition()) || bufferPill.contains (e.getPosition());
    setMouseCursor (over ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
    setTooltip (over ? fr ("Cliquer pour régler") : juce::String());
}

void HeaderBar::mouseDown (const juce::MouseEvent& e)
{
    dragging = false;
    auto* dev = core.deviceManager.getCurrentAudioDevice();
    if (dev == nullptr || (! bufferPill.contains (e.getPosition()) && ! ratePill.contains (e.getPosition())))
    {
        // clic sur la barre : déplacer la fenêtre (pas de barre de titre Windows)
        dragging = true;
        if (auto* w = getTopLevelComponent())
            dragger.startDraggingComponent (w, e.getEventRelativeTo (w));
        return;
    }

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
    auto r = getLocalBounds();
    auto wb = r.reduced (0, 8).withTrimmedBottom (3);
    for (int i = windowButtons.size(); --i >= 0;)
        windowButtons[i]->setBounds (wb.removeFromRight (40));
    r.removeFromTop (8);
    r.removeFromLeft (176);
    const int widths[] = { 150, 150, 170 };
    for (int i = 0; i < pages.size(); ++i)
    {
        pages[i]->setBounds (r.removeFromLeft (widths[i]));
        r.removeFromLeft (-16);   // onglets trapézoïdaux qui se chevauchent
    }
}

//==============================================================================
MainComponent::MainComponent (AppCore& c) : core (c), header (c)
{
    setLookAndFeel (&lookAndFeel);
    juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);   // fenêtres FX, menus, boîtes de dialogue

    tabs.addTab ("Console", Colours::background, new MixerView (core), true);
    tabs.addTab ("Matrice", Colours::background, new RoutingView (core), true);
    tabs.addTab ("Interface & MIDI", Colours::background, new SettingsView (core), true);
    tabs.setTabBarDepth (0);           // navigation dans la barre du haut
    tabs.setOutline (0);
    addAndMakeVisible (tabs);

    header.onPageSelected = [this] (int i) { tabs.setCurrentTabIndex (i); repaint(); };
    addAndMakeVisible (header);
    addChildComponent (infoBar);
    startTimerHz (5);

    setSize (1720, 960);
}

MainComponent::~MainComponent()
{
    juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
    setLookAndFeel (nullptr);
}

void MainComponent::paint (juce::Graphics& g)
{
    g.fillAll (Colours::background);
}

void MainComponent::resized()
{
    auto r = getLocalBounds();
    header.setBounds (r.removeFromTop (44));
    infoBar.setVisible (core.isInfoViewEnabled());
    if (core.isInfoViewEnabled())
        infoBar.setBounds (r.removeFromBottom (infoHeight));
    tabs.setBounds (r);
    lastLayoutSerial = core.getLayoutSerial();
}

void MainComponent::timerCallback()
{
    if (++appRoutingCountdown >= 15)   // toutes les 3 s : sorties choisies pour les applis lancées depuis
    {
        appRoutingCountdown = 0;
        core.applyAppOutputs();
    }
    if (core.getLayoutSerial() != lastLayoutSerial)
        resized();
}

//==============================================================================
void InfoBar::timerCallback()
{
    juce::String t;
    auto* c = juce::Desktop::getInstance().getMainMouseSource().getComponentUnderMouse();
    for (; c != nullptr && t.isEmpty(); c = c->getParentComponent())
        if (auto* tc = dynamic_cast<juce::TooltipClient*> (c))
            t = tc->getTooltip();
    if (t.isEmpty() && c == nullptr)
        t = text;   // souris hors de tout élément décrit : on garde le dernier texte
    if (t != text)
    {
        text = t;
        repaint();
    }
}

void InfoBar::paint (juce::Graphics& g)
{
    auto r = getLocalBounds();
    g.setColour (Colours::panel.darker (0.3f));
    g.fillRect (r);
    g.setColour (juce::Colours::black);
    g.drawHorizontalLine (0, 0.0f, (float) getWidth());
    g.setColour (Colours::accent);
    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    g.drawText ("INFO", r.removeFromLeft (60).reduced (12, 0), juce::Justification::centredLeft);
    g.setColour (Colours::text);
    g.setFont (juce::FontOptions (12.0f));
    g.drawText (text.isEmpty() ? fr ("Survolez un élément pour savoir à quoi il sert.") : text.replace ("\n", "  "),
                r.reduced (4, 0), juce::Justification::centredLeft, true);
}

} // namespace diligence
