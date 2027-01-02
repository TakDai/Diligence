#include "MainComponent.h"
#include "../Core/AppInfo.h"
#include "Modules.h"
#include "Tray.h"
#include "Configs.h"
#include "BugReport.h"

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
        b->onClick = [this, i] { navIndicator.update(); if (onPageSelected) onPageSelected (i); };
        addAndMakeVisible (b);
    }
    pages[0]->setToggleState (true, juce::dontSendNotification);
    navIndicator.setButtons ({ pages[0], pages[1], pages[2] });

    // boutons de la fenêtre (réduire, agrandir, fermer)
    const char* glyphs[] = { "\xe2\x80\x94", "\xe2\x96\xa1", "\xe2\x9c\x95" };
    for (int i = 0; i < 3; ++i)
    {
        auto* b = windowButtons.add (new juce::TextButton (juce::String (juce::CharPointer_UTF8 (glyphs[i]))));
        b->getProperties().set ("winbtn", i);
        addAndMakeVisible (b);
    }
    windowButtons[0]->setTooltip (fr ("Réduire (dans la zone de notification si l'option est active, voir Paramètres → Session)"));
    windowButtons[1]->setTooltip (fr ("Agrandir / restaurer"));
    windowButtons[2]->setTooltip (fr ("Fermer"));
    windowButtons[0]->onClick = [this] { Tray::minimiseRequested (*this); };
    windowButtons[1]->onClick = [this] { toggleMaximised(); };
    windowButtons[2]->onClick = [] { Tray::closeRequested(); };

    bugReportButton.setTooltip (fr ("Signaler un bug sur GitHub (pré-remplit la version, l'interface audio et le journal)"));
    bugReportButton.setColour (juce::TextButton::buttonColourId, Colours::lcdBack);
    bugReportButton.setColour (juce::TextButton::textColourOffId, Colours::solo);
    bugReportButton.onClick = [this] { BugReport::openDialog (core); };
    addAndMakeVisible (bugReportButton);
    supportButton.setTooltip (fr ("Diligence est gratuit : soutenez son développement sur Patreon"));
    supportButton.setColour (juce::TextButton::buttonColourId, Colours::lcdBack);
    supportButton.setColour (juce::TextButton::textColourOffId, Colours::lcd);
    supportButton.onClick = [] { juce::URL (AppInfo::patreonUrl).launchInDefaultBrowser(); };
    addChildComponent (supportButton);
    supportButton.setVisible (AppInfo::hasPatreon());
    startTimerHz (5);
}

void HeaderBar::setPage (int index)
{
    if (juce::isPositiveAndBelow (index, pages.size()))
        pages[index]->setToggleState (true, juce::dontSendNotification);
    navIndicator.update();
}

void HeaderBar::refreshTheme()
{
    for (auto* b : pages)
        b->setColour (juce::TextButton::buttonOnColourId, Colours::accent);
    bugReportButton.setColour (juce::TextButton::buttonColourId, Colours::lcdBack);
    bugReportButton.setColour (juce::TextButton::textColourOffId, Colours::solo);
    supportButton.setColour (juce::TextButton::buttonColourId, Colours::lcdBack);
    supportButton.setColour (juce::TextButton::textColourOffId, Colours::lcd);
    repaint();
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
    paintTexture (g, r, Colours::panel);
    auto line = r.removeFromBottom (2).toFloat();
    juce::ColourGradient barGrad (Colours::accent.withAlpha (0.75f), line.getX(), line.getY(),
                                  Colours::accentInk.withAlpha (0.75f), line.getRight(), line.getY(), false);
    g.setGradientFill (barGrad);
    g.fillRect (line);

    // Logo géométrique officiel Diligence (cadre violet pastel + capuchons orange pastel)
    auto logo = r.removeFromLeft (170).reduced (14, 0);
    auto mark = logo.removeFromLeft (28).withSizeKeepingCentre (24, 24).toFloat();
    drawDiligenceLogo (g, mark, Colours::accentInk, Colours::accent);
    logo.removeFromLeft (8);
    g.setColour (Colours::text);
    g.setFont (juce::FontOptions (17.5f, juce::Font::bold));
    g.drawText ("DILIGENCE", logo, juce::Justification::centredLeft);

    // Pastilles d'état (à droite)
    auto right = getLocalBounds().withTrimmedBottom (3).reduced (8, 6);
    right.removeFromRight (3 * 40 + 58 + (supportButton.isVisible() ? 84 : 0));   // boutons de la fenêtre + Bug + Soutenir
    auto pill = [&] (const juce::String& label, const juce::String& value, int w, juce::Colour dot) -> juce::Rectangle<int>
    {
        const auto area = right.removeFromRight (w);
        auto p = area.toFloat();
        right.removeFromRight (6);
        g.setColour (Colours::lcdBack);
        g.fillRoundedRectangle (p.reduced (0.5f), 5.0f);
        g.setColour (Colours::border);
        g.drawRoundedRectangle (p.reduced (0.5f), 5.0f, 1.0f);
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

    // Fenêtre étroite : les pastilles ne passent jamais sous les onglets. On garde d'abord MIDI (si actif),
    // FRÉQUENCE et BUFFER (cliquables), puis CPU, LATENCE, et l'INTERFACE prend la place qui reste.
    right.setLeft (juce::jmax (right.getX(), pagesRight + 10));
    const int gap = 6;
    const bool showMidi = Modules::isEnabled (Modules::midi);
    int budget = right.getWidth() - ((showMidi ? 74 + gap : 0) + 86 + 82 + 2 * gap);
    const bool showConfig = budget >= 140 + gap;
    if (showConfig) budget -= 140 + gap;
    const bool showCpu = budget >= 110 + gap;
    if (showCpu) budget -= 110 + gap;
    const bool showLatency = budget >= 82 + gap;
    if (showLatency) budget -= 82 + gap;
    const int interfaceW = juce::jmin (300, budget - gap);
    ratePill = bufferPill = configPill = servicePill = {};

    bool midiOk = false;
    const auto midiText = core.getMidiSummary (midiOk);
    if (showMidi && right.getWidth() >= 74)
        pill ("MIDI", midiFlash > 0 ? fr ("reçu") : midiText, 74, midiFlash > 0 ? Colours::learn : midiOk ? Colours::on : Colours::raised);

    // CPU avec barre
    if (showCpu)
    {
        auto p = right.removeFromRight (110).toFloat();
        right.removeFromRight (6);
        g.setColour (Colours::lcdBack);
        g.fillRoundedRectangle (p.reduced (0.5f), 5.0f);
        g.setColour (Colours::border);
        g.drawRoundedRectangle (p.reduced (0.5f), 5.0f, 1.0f);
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

    if (showLatency)
        pill (fr ("LATENCE"), latencyText, 82, {});
    if (right.getWidth() >= 82)
        bufferPill = pill (juce::String ("BUFFER ") + juce::String (juce::CharPointer_UTF8 ("\xe2\x96\xbe")), bufferText, 82, {});
    if (right.getWidth() >= 86)
        ratePill = pill (fr ("FRÉQUENCE ▾"), rateText, 86, {});
    if (showConfig)   // configuration en cours : clic = rappeler / enregistrer
    {
        const auto name = core.getCurrentConfigName();
        configPill = pill (juce::String ("CONFIG ") + juce::String (juce::CharPointer_UTF8 ("\xe2\x96\xbe")),
                           name.isNotEmpty() ? name : fr ("aucune"), 140, {});
    }
    if (interfaceW >= 130)
    {
        const auto serviceProblem = core.getAudioServiceProblem();
        if (serviceProblem.isNotEmpty())   // Windows ne sert plus de son à personne : clic pour redémarrer le service
            servicePill = pill ("INTERFACE", fr ("Service audio en panne — cliquer pour réparer"), interfaceW, Colours::mute);
        else
            pill ("INTERFACE", deviceText, interfaceW,
                  deviceOk ? Colours::on : Colours::mute);
    }
}

void HeaderBar::mouseDrag (const juce::MouseEvent& e)
{
    auto* w = getTopLevelComponent();
    if (w == nullptr || ! dragging)
        return;
    if (auto* mw = dynamic_cast<MaximisableWindow*> (w); mw != nullptr && mw->isMaximisedToWorkArea())
    {
        // fenêtre agrandie : on la « décroche » (taille normale sous la souris), comme une fenêtre Windows
        if (e.getDistanceFromDragStart() < 6)
            return;
        mw->restoreForDrag (e.getScreenPosition());
        dragger.startDraggingComponent (w, e.getEventRelativeTo (w));
        return;
    }
    if (auto* rw = dynamic_cast<juce::ResizableWindow*> (w); rw == nullptr || ! rw->isFullScreen())
        dragger.dragComponent (w, e.getEventRelativeTo (w), nullptr);
}

void HeaderBar::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (! ratePill.contains (e.getPosition()) && ! bufferPill.contains (e.getPosition())
        && ! configPill.contains (e.getPosition()) && ! servicePill.contains (e.getPosition()))
        toggleMaximised();
}

void HeaderBar::toggleMaximised()
{
    if (auto* mw = dynamic_cast<MaximisableWindow*> (getTopLevelComponent()))
        mw->toggleMaximised();
    else if (auto* rw = dynamic_cast<juce::ResizableWindow*> (getTopLevelComponent()))
        rw->setFullScreen (! rw->isFullScreen());
}

void HeaderBar::mouseMove (const juce::MouseEvent& e)
{
    const bool overSvc = servicePill.contains (e.getPosition());
    const bool over = overSvc || ratePill.contains (e.getPosition()) || bufferPill.contains (e.getPosition()) || configPill.contains (e.getPosition());
    setMouseCursor (over ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
    setTooltip (overSvc ? fr ("Cliquer pour redémarrer le service audio Windows (AudioEndpointBuilder + Audiosrv)")
                        : over ? fr ("Cliquer pour régler") : juce::String());
}

void HeaderBar::mouseDown (const juce::MouseEvent& e)
{
    dragging = false;
    if (servicePill.contains (e.getPosition()))
    {
        core.restartWindowsAudioService ([] (const juce::String& err)
        {
            if (err.isNotEmpty())
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon,
                                                        fr ("Service audio Windows"), err);
        });
        return;
    }
    if (configPill.contains (e.getPosition()))
    {
        Configs::showMenu (core, localAreaToGlobal (configPill), onOpenConfigs);
        return;
    }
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
        m.addSectionHeader (fr ("Taille de buffer"));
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
    wb.removeFromRight (6);
    bugReportButton.setBounds (wb.removeFromRight (46).reduced (0, 3));
    if (supportButton.isVisible())
    {
        wb.removeFromRight (6);
        supportButton.setBounds (wb.removeFromRight (78).reduced (0, 3));
    }
    r.removeFromTop (8);
    r.removeFromLeft (176);
    const bool narrow = getWidth() < 1300;   // fenêtre étroite : onglets plus serrés, place pour les pastilles
    const int widths[] = { narrow ? 110 : 132, narrow ? 110 : 132, narrow ? 130 : 152 };
    for (int i = 0; i < pages.size(); ++i)
    {
        pages[i]->setBounds (r.removeFromLeft (widths[i]));
        r.removeFromLeft (6);
    }
    pagesRight = pages.getLast()->getRight();
    navIndicator.update (false);
}

//==============================================================================
MainComponent::MainComponent (AppCore& c) : core (c), header (c)
{
    setLookAndFeel (&lookAndFeel);
    juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);   // fenêtres FX, menus, boîtes de dialogue
    setOpaque (true);

    addPages();
    lastConfigSerial = core.getConfigSerial();
    tabs.setTabBarDepth (0);           // navigation dans la barre du haut
    tabs.setOutline (0);
    root.addAndMakeVisible (tabs);

    header.onPageSelected = [this] (int i)
    {
        if (i == tabs.getCurrentTabIndex())
            return;
        tabs.setCurrentTabIndex (i);
        pageFade.start();   // la nouvelle page apparaît en fondu (court, rien ne tourne ensuite)
    };
    header.onOpenConfigs = [this]
    {
        header.setPage (2);
        tabs.setCurrentTabIndex (2);
        if (auto* sv = dynamic_cast<SettingsView*> (tabs.getTabContentComponent (2)))
            sv->showSection (SettingsView::sessionSectionIndex);
        pageFade.start();
    };
    root.addAndMakeVisible (header);
    root.addChildComponent (infoBar);
    root.addChildComponent (pageFade);
    addAndMakeVisible (root);
    appliedTheme = UiPrefs::themeId();
    UiPrefs::changes().addChangeListener (this);
    startTimerHz (5);

    // taille de départ : 1720 x 960 au plus, sans dépasser l'écran (la fenêtre la retouche si elle a une position gardée)
    auto area = juce::Rectangle<int> (1920, 1040);
    if (auto* d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
        area = d->userArea;
    setSize (juce::jmin (1720, area.getWidth() * 92 / 100), juce::jmin (960, area.getHeight() * 90 / 100));
}

void MainComponent::showSettingsSection (int section)
{
    header.setPage (2);
    tabs.setCurrentTabIndex (2);
    if (auto* sv = dynamic_cast<SettingsView*> (tabs.getTabContentComponent (2)))
        sv->showSection (section);
    pageFade.start();
}

void MainComponent::addPages()
{
    tabs.addTab ("Console", Colours::background, new MixerView (core), true);
    tabs.addTab ("Matrice", Colours::background, new RoutingView (core), true);
    tabs.addTab ("Interface & MIDI", Colours::background, new SettingsView (core), true);
}

MainComponent::~MainComponent()
{
    UiPrefs::changes().removeChangeListener (this);
    juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
    setLookAndFeel (nullptr);
}

void MainComponent::paint (juce::Graphics& g)
{
    g.fillAll (Colours::background);
}

void MainComponent::resized()
{
    const double s = UiPrefs::getScale();
    appliedScale = s;
    root.setTransform (juce::AffineTransform::scale ((float) s));
    root.setBounds (0, 0, (int) std::ceil (getWidth() / s), (int) std::ceil (getHeight() / s));
    layoutRoot();
}

void MainComponent::layoutRoot()
{
    auto r = root.getLocalBounds();
    header.setBounds (r.removeFromTop (44));
    infoBar.setVisible (core.isInfoViewEnabled());
    if (core.isInfoViewEnabled())
        infoBar.setBounds (r.removeFromBottom (infoHeight));
    tabs.setBounds (r);
    pageFade.setBounds (r);
    lastLayoutSerial = core.getLayoutSerial();
}

void MainComponent::changeListenerCallback (juce::ChangeBroadcaster*)
{
    const bool themeChanged = UiPrefs::themeId() != appliedTheme;
    if (themeChanged)
    {
        appliedTheme = UiPrefs::themeId();
        lookAndFeel.refreshColours();
        sendLookAndFeelChange();
        header.refreshTheme();
        const int page = tabs.getCurrentTabIndex();
        tabs.clearTabs();
        addPages();
        tabs.setCurrentTabIndex (page);
        if (page == 2)
            if (auto* sv = dynamic_cast<SettingsView*> (tabs.getTabContentComponent (2)))
                sv->showSection (SettingsView::displaySectionIndex);
        layoutRoot();
        repaint();
        return;
    }

    if (! juce::approximatelyEqual (appliedScale, UiPrefs::getScale()))
    {
        resized();
        if (onScaleChanged) onScaleChanged();   // la fenêtre adapte sa taille minimale
    }
    repaint();
    header.repaint();
    if (auto* mv = dynamic_cast<MixerView*> (tabs.getTabContentComponent (0)))
        mv->repaint();
    if (auto* rv = dynamic_cast<RoutingView*> (tabs.getTabContentComponent (1)))
    {
        rv->resized();
        rv->repaint();
    }
    if (auto* sv = dynamic_cast<SettingsView*> (tabs.getTabContentComponent (2)))
    {
        sv->resized();
        sv->repaint();
    }
}

juce::Point<int> MainComponent::minimumWindowSize()
{
    const double s = UiPrefs::getScale();
    return { juce::roundToInt (960 * s), juce::roundToInt (620 * s) };
}

bool MainComponent::handleZoomKey (const juce::KeyPress& key)
{
    if (! key.getModifiers().isCommandDown())
        return false;
    const auto code = key.getKeyCode();
    const auto ch = key.getTextCharacter();
    int dir = 0;
    if (ch == '+' || ch == '=' || code == juce::KeyPress::numberPadAdd || code == '=')               dir = 1;
    else if (ch == '-' || ch == '_' || code == juce::KeyPress::numberPadSubtract || code == '-')     dir = -1;
    else if (ch == '0' || code == '0' || code == juce::KeyPress::numberPad0)                         dir = 0;
    else return false;

    if (dir == 0)
    {
        UiPrefs::setScaleChoice (0.0);   // Ctrl 0 : taille automatique
        return true;
    }
    const auto& steps = UiPrefs::scaleSteps();
    const double cur = UiPrefs::getScale();
    double next = cur;
    if (dir > 0) { for (auto v : steps) if (v > cur + 0.001) { next = v; break; } }
    else         { for (int i = steps.size(); --i >= 0;) if (steps[i] < cur - 0.001) { next = steps[i]; break; } }
    UiPrefs::setScaleChoice (next);
    return true;
}

bool MainComponent::keyPressed (const juce::KeyPress& key)
{
    return handleZoomKey (key);
}

void MainComponent::timerCallback()
{
    if (++appRoutingCountdown >= 15)   // toutes les 3 s : sorties choisies pour les applis lancées depuis
    {
        appRoutingCountdown = 0;
        core.engine.releaseRetiredRacks();   // effets retirés pendant un callback bloqué (#4)
        core.retryPendingExternal();   // rouvre les entrées / sorties Windows en attente (VB-Matrix qui démarre…), sur toutes les pages
        core.retryBusyMidiInputs();   // contrôleur libéré par une autre appli (le rebranchement, JUCE le signale tout seul)
    }
    if (core.getConfigSerial() != lastConfigSerial)
    {
        // configuration chargée : les pages sont refaites avec le nouvel état (voies, groupes, effets, grille)
        lastConfigSerial = core.getConfigSerial();
        const int page = tabs.getCurrentTabIndex();
        tabs.clearTabs();
        addPages();
        tabs.setCurrentTabIndex (page);
        if (page == 2)
            if (auto* sv = dynamic_cast<SettingsView*> (tabs.getTabContentComponent (2)))
                sv->showSection (SettingsView::sessionSectionIndex);
        layoutRoot();
        pageFade.start();
    }
    if (core.getLayoutSerial() != lastLayoutSerial)
        layoutRoot();
}

//==============================================================================
PageFade::PageFade() : tween (*this, [this]
{
    setVisible (tween.value() > 0.01f);
    repaint();
}, 170.0)
{
    setInterceptsMouseClicks (false, false);
}

void PageFade::start()
{
    if (! UiPrefs::animationsEnabled())
        return;
    tween.jumpTo (1.0f);
    setVisible (true);
    toFront (false);
    tween.animateTo (0.0f);
}

void PageFade::paint (juce::Graphics& g)
{
    g.fillAll (Colours::background.withAlpha (tween.value() * 0.85f));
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
