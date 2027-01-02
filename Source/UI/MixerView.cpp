#include "MixerView.h"
#include "Modules.h"

namespace diligence
{

namespace
{
    /** Boîte de nom façon console (gris clair, texte sombre) ; sélectionnée = bleu. */
    void paintNameBox (juce::Graphics& g, juce::Rectangle<int> r, const juce::String& name, bool selected, juce::Colour group)
    {
        auto base = selected ? Colours::accent : juce::Colour (0xff8f8f8f);
        juce::ColourGradient grad (base.brighter (0.25f), 0.0f, (float) r.getY(), base.darker (0.3f), 0.0f, (float) r.getBottom(), false);
        g.setGradientFill (grad);
        g.fillRect (r);
        g.setColour (juce::Colours::black);
        g.drawRect (r, 1);
        g.setColour (group);
        g.fillRect (r.getX() + 1, r.getBottom() - 3, r.getWidth() - 2, 2);
        g.setColour (juce::Colours::black);
        g.setFont (juce::FontOptions (11.5f, juce::Font::bold));
        g.drawFittedText (name, r.reduced (2, 0).withTrimmedBottom (2), juce::Justification::centred, 1, 0.75f);
    }

    void paintStripFrame (juce::Graphics& g, juce::Rectangle<int> r)
    {
        paintTexture (g, r, Colours::panel);
        g.setColour (juce::Colours::black);
        g.drawRect (r, 1);
        g.setColour (juce::Colours::white.withAlpha (0.06f));
        g.drawVerticalLine (r.getX() + 1, (float) r.getY() + 1.0f, (float) r.getBottom() - 1.0f);
    }

    void paintPanLegend (juce::Graphics& g, juce::Rectangle<int> r)
    {
        g.setColour (Colours::textDim);
        g.setFont (juce::FontOptions (9.0f, juce::Font::bold));
        g.drawText ("L", r, juce::Justification::centredLeft);
        g.drawText ("C", r, juce::Justification::centred);
        g.drawText ("R", r, juce::Justification::centredRight);
    }
}

//==============================================================================
ChannelStripComponent::ChannelStripComponent (AppCore& c, int ch)
    : channel (ch), core (c),
      phase        (c.midi, juce::String (juce::CharPointer_UTF8 ("\xc3\x98")), Colours::accent),   // Ø : inversion de phase
      fxMono       (c.midi, "MONO", Colours::solo),
      monitor      (c.midi, "MON", Colours::on),
      solo         (c.midi, "SOLO", Colours::solo),
      mute         (c.midi, "MUTE", Colours::mute),
      link         (c.midi, "LINK", Colours::accent),
      fxSlots      (c, [&c, ch] { return c.fxTargetForStrip (ch); }),
      monitorLevel (c.midi, juce::Slider::RotaryHorizontalVerticalDrag),
      pan          (c.midi, juce::Slider::LinearHorizontal),
      fader        (c.midi, juce::Slider::LinearVertical)
{
    const auto& p = core.engine.getChannelParams (ch);
    groupColour = juce::isPositiveAndBelow (ch, core.profile.numInputs())
                    && ! core.profile.inputs[ch].name.startsWithIgnoreCase ("Mic") ? Colours::line : Colours::mic;

    phase.setParameter (p.phase);
    fxMono.setParameter (p.fxMono);
    fxMono.setTooltip (fr ("MONO allumé : les effets (et les envois) de la voie sont en mono, gauche et droite mélangées. "
                           "Éteint : stéréo dès qu'un effet stéréo est chargé."));
    monitor.setParameter (p.monitor);
    monitor.setTooltip (fr ("Retour casque très basse latence : envoie directement cette voie dans la sortie « Retour casque » "
                            "sans passer par les bus (idéal pour entendre votre micro en direct)."));
    monitorLevel.setParameter (p.monitorLevel);
    monitorLevel.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    monitorLevel.setPopupDisplayEnabled (true, true, nullptr);
    setGroupColour (monitorLevel, Colours::on);
    monitorLevel.setTooltip (fr ("Volume individuel de cette voie dans le retour casque (dB). "
                                 "Glisser verticalement pour régler, double-clic = 0 dB, clic droit = MIDI Learn."));
    lastMonitorOn = p.monitor->isOn();
    monitorLevel.setAlpha (lastMonitorOn ? 1.0f : 0.45f);
    solo.setParameter (p.solo);
    mute.setParameter (p.mute);
    link.setParameter (p.link);
    pan.setParameter (p.pan);
    fader.setParameter (p.fader);

    pan.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    fader.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 54, 18);

    for (auto* comp : std::initializer_list<juce::Component*> { &phase, &fxMono, &fxSlots, &monitor, &monitorLevel, &solo, &mute, &pan, &fader, &inMeter, &outMeter })
        addAndMakeVisible (comp);

    // LINK sur les voies impaires (1, 3, 5…) : lie la paire stéréo (1-2, 3-4…)
    if (ch % 2 == 0)
        addAndMakeVisible (link);

    inMeter.setTooltip (fr ("Niveau d'entrée"));
    outMeter.setTooltip (fr ("Niveau de sortie (après fader)"));
}

void ChannelStripComponent::paint (juce::Graphics& g)
{
    paintStripFrame (g, getLocalBounds());

    const bool linkedWithNext = channel % 2 == 0 && core.engine.getChannelParams (channel).link->isOn();
    const bool linkedWithPrev = channel % 2 == 1 && core.engine.getChannelParams (channel - 1).link->isOn();
    if (linkedWithNext || linkedWithPrev)
    {
        g.setColour (Colours::accent.withAlpha (0.8f));
        g.fillRect (linkedWithNext ? getWidth() - 2 : 0, nameBox.getBottom() + 2, 2, getHeight() - nameBox.getBottom() - 6);
    }

    paintNameBox (g, nameBox, core.engine.getChannelName (channel), false, groupColour);
    paintPanLegend (g, panLegend);
}

void ChannelStripComponent::resized()
{
    auto r = getLocalBounds().reduced (4, 4);
    nameBox = r.removeFromTop (20);
    r.removeFromTop (6);

    auto button = [&r] (juce::Component& b, int gapAfter = 4) { b.setBounds (r.removeFromTop (17)); r.removeFromTop (gapAfter); };
    {
        auto row = r.removeFromTop (18);
        r.removeFromTop (5);
        const int half = (row.getWidth() - 4) / 2;
        phase.setBounds (row.removeFromLeft (half));
        fxMono.setBounds (row.withTrimmedLeft (4));
    }
    fxSlots.setBounds (r.removeFromTop (fxSlots.getIdealHeight()));
    r.removeFromTop (5);
    {
        auto monRow = r.removeFromTop (24);
        r.removeFromTop (3);
        monitorLevel.setBounds (monRow.removeFromRight (24));
        monRow.removeFromRight (3);
        monitor.setBounds (monRow.withSizeKeepingCentre (monRow.getWidth(), 18));
    }
    button (solo, 3);
    button (mute, 6);

    panLegend = r.removeFromTop (10).reduced (2, 0);
    pan.setBounds (r.removeFromTop (16));
    r.removeFromTop (6);

    auto bottom = r.removeFromBottom (17);
    if (channel % 2 == 0)
        link.setBounds (bottom);
    r.removeFromBottom (6);

    auto meters = r.removeFromRight (12).withTrimmedBottom (22);
    inMeter.setBounds (meters.removeFromLeft (5));
    meters.removeFromLeft (2);
    outMeter.setBounds (meters);
    fader.setBounds (r);
}

void ChannelStripComponent::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())
    {
        juce::PopupMenu m;
        m.addSectionHeader (core.engine.getChannelName (channel));
        m.addItem (1, fr ("Masquer cette voie (le son continue)"));
        m.addItem (2, fr ("Effets (FX)…"));
        m.showMenuAsync (juce::PopupMenu::Options(), [this] (int r)
        {
            if (r == 1) core.setStripHidden (channel, true);
            if (r == 2) FxWindow::show (core, core.fxTargetForStrip (channel));
        });
    }
}

void ChannelStripComponent::updateMeter()
{
    inMeter.pushPeak (core.engine.getStrip (channel).takeInputPeak());
    outMeter.pushPeak (core.engine.getStrip (channel).takeOutputPeak());
    fxSlots.refresh();

    const bool monOn = core.engine.getChannelParams (channel).monitor->isOn();
    if (monOn != lastMonitorOn)
    {
        lastMonitorOn = monOn;
        monitorLevel.setAlpha (monOn ? 1.0f : 0.45f);
        monitorLevel.repaint();
    }

    const bool linkShown = core.engine.getChannelParams (channel).link->isOn()
                        || (channel % 2 == 1 && core.engine.getChannelParams (channel - 1).link->isOn());
    if (linkShown != lastLinkShown)
    {
        lastLinkShown = linkShown;
        repaint();
    }
}

//==============================================================================
BusStripComponent::BusStripComponent (AppCore& c, int b)
    : core (c), bus (b),
      fxSlots (c, [b] { return AppCore::fxTargetForBus (b); }),
      mute (c.midi, "MUTE", Colours::mute),
      fxMono (c.midi, "MONO", Colours::solo),
      fader (c.midi, juce::Slider::LinearVertical)
{
    nameLabel.setText (core.engine.getBusName (b), juce::dontSendNotification);
    nameLabel.setJustificationType (juce::Justification::centred);
    nameLabel.setFont (juce::FontOptions (11.5f, juce::Font::bold));
    nameLabel.setColour (juce::Label::textColourId, juce::Colours::black);
    nameLabel.setEditable (false, true);
    nameLabel.setMinimumHorizontalScale (0.75f);
    nameLabel.setTooltip (fr ("Groupe ") + juce::String (b + 1) + fr (" : double-clic pour renommer, clic droit pour masquer"));
    nameLabel.addMouseListener (this, false);
    nameLabel.onTextChange = [this] { core.engine.setBusName (bus, nameLabel.getText()); };

    fader.setParameter (&core.engine.getBusFader (b));
    fader.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 54, 18);
    setCapColour (fader, juce::Colour (0xfff0b44a));
    mute.setParameter (&core.engine.getBusMute (b));
    fxMono.setParameter (core.engine.getBusFxParams (b).fxMono);
    fxMono.setTooltip (fr ("MONO allumé : le groupe (après ses effets) part en mono, gauche et droite mélangées. Éteint : stéréo."));

    sendButton.onClick = [this] { showSendMenu(); };
    refreshSendButton();

    for (auto* comp : std::initializer_list<juce::Component*> { &nameLabel, &sendButton, &fxSlots, &fader, &mute, &fxMono, &meterL, &meterR })
        addAndMakeVisible (comp);
}

void BusStripComponent::mouseDown (const juce::MouseEvent& e)
{
    if (! e.mods.isPopupMenu())
        return;
    juce::PopupMenu m;
    m.addSectionHeader (core.engine.getBusName (bus));
    m.addItem (1, fr ("Masquer ce groupe (le son continue)"));
    m.addItem (2, fr ("Effets (FX)…"));
    m.addSeparator();
    m.addItem (3, fr ("Supprimer ce groupe (débrancher et réinitialiser)"));
    m.showMenuAsync (juce::PopupMenu::Options(), [this] (int r)
    {
        if (r == 1) core.setBusHidden (bus, true);
        if (r == 2) FxWindow::show (core, AppCore::fxTargetForBus (bus));
        if (r == 3) core.deleteBus (bus);
    });
}

void BusStripComponent::refreshSendButton()
{
    const auto sends = core.describeBusSends (bus);
    const auto first = sends.upToFirstOccurrenceOf (",", false, false);
    sendButton.setButtonText (sends.isEmpty() ? fr ("ENVOI ▾") : fr ("→ ") + first + (sends.contains (",") ? "+" : ""));
    sendButton.setTooltip (fr ("Bus ") + juce::String (bus + 1) + fr (" : où envoyer ce groupe de pistes.\n")
                           + (sends.isEmpty() ? fr ("Pour l'instant, il ne va nulle part.")
                                              : fr ("Envoyé vers : ") + sends)
                           + fr ("\nClic : sorties de l'interface, OBS Studio et autres sorties Windows."));
}

void BusStripComponent::showSendMenu()
{
    juce::PopupMenu m;
    m.addSectionHeader (fr ("Envoyer « ") + core.engine.getBusName (bus) + fr (" » vers"));

    m.addSectionHeader (fr ("SORTIES DE L'INTERFACE"));
    const int pairs = core.engine.getNumOutputs() / 2;
    for (int p = 0; p < pairs; ++p)
        m.addItem (1 + p, "Out " + juce::String (p * 2 + 1) + "-" + juce::String (p * 2 + 2), true, core.isBusSentToOutputPair (bus, p));

    const auto devices = core.listOutputDevices();
    juce::StringArray virtuals, others;
    for (auto& d : devices)
        (AppCore::isVirtualDevice (d) ? virtuals : others).add (d);

    if (Modules::isEnabled (Modules::vbMatrix) || ! virtuals.isEmpty())
    {
        m.addSectionHeader (fr ("MICROS VIRTUELS (Discord, jeux, appels…)"));
        if (virtuals.isEmpty())
            m.addItem (-1, fr ("Aucun périphérique virtuel installé (VB-Cable, VB-Matrix…)"), false);
        for (int i = 0; i < virtuals.size(); ++i)
        {
            const auto mic = AppCore::micForVirtualOutput (virtuals[i]);
            m.addItem (100 + i, AppCore::shortName (virtuals[i]) + (mic.isNotEmpty() ? fr ("   → micro « ") + mic + fr (" »") : juce::String()),
                       true, core.isBusSentToDevice (bus, virtuals[i]));
        }
    }

    juce::PopupMenu otherMenu;
    for (int i = 0; i < others.size(); ++i)
        otherMenu.addItem (300 + i, AppCore::shortName (others[i]), true, core.isBusSentToDevice (bus, others[i]));
    m.addSubMenu (fr ("Autres sorties Windows (haut-parleurs, HDMI…)"), otherMenu, ! others.isEmpty());

    if (Modules::isEnabled (Modules::obs) && bus < (int) busshare::maxBuses)
    {
        m.addSectionHeader (fr ("OBS STUDIO"));
        m.addItem (400, fr ("OBS Studio  —  piste ") + juce::String (bus + 1)
                       + (core.isObsShareActive() ? juce::String() : fr ("  [pont inactif]")),
                   true, core.engine.isBusSentToObs (bus));
    }

    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&sendButton),
                     [this, virtuals, others] (int r)
                     {
                         juce::String err;
                         if (r >= 1 && r < 100)
                             core.setBusSentToOutputPair (bus, r - 1, ! core.isBusSentToOutputPair (bus, r - 1));
                         else if (r >= 100 && r < 300 && juce::isPositiveAndBelow (r - 100, virtuals.size()))
                             err = core.setBusSentToDevice (bus, virtuals[r - 100], ! core.isBusSentToDevice (bus, virtuals[r - 100]));
                         else if (r >= 300 && r < 400 && juce::isPositiveAndBelow (r - 300, others.size()))
                             err = core.setBusSentToDevice (bus, others[r - 300], ! core.isBusSentToDevice (bus, others[r - 300]));
                         else if (r == 400)
                             core.engine.setBusSendToObs (bus, ! core.engine.isBusSentToObs (bus));
                         if (err.isNotEmpty())
                             juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, fr ("Envoyer vers"), err);
                         refreshSendButton();
                     });
}

void BusStripComponent::paint (juce::Graphics& g)
{
    paintStripFrame (g, getLocalBounds());
    auto nb = nameLabel.getBounds();
    juce::ColourGradient grad (Colours::bus.brighter (0.2f), 0.0f, (float) nb.getY(), Colours::bus.darker (0.35f), 0.0f, (float) nb.getBottom(), false);
    g.setGradientFill (grad);
    g.fillRect (nb);
    g.setColour (juce::Colours::black);
    g.drawRect (nb, 1);

}

void BusStripComponent::resized()
{
    auto r = getLocalBounds().reduced (4, 4);
    nameLabel.setBounds (r.removeFromTop (20));
    r.removeFromTop (2);
    sendButton.setBounds (r.removeFromTop (15));
    r.removeFromTop (4);
    fxSlots.setBounds (r.removeFromTop (fxSlots.getIdealHeight()));
    r.removeFromTop (8);
    {
        auto row = r.removeFromTop (18);
        const int half = (row.getWidth() - 4) / 2;
        mute.setBounds (row.removeFromLeft (half));
        fxMono.setBounds (row.withTrimmedLeft (4));
    }
    r.removeFromTop (8);
    r.removeFromBottom (23);   // aligné sur la ligne LINK des voies
    auto meters = r.removeFromRight (12).withTrimmedBottom (22);
    meterL.setBounds (meters.removeFromLeft (5));
    meters.removeFromLeft (2);
    meterR.setBounds (meters);
    fader.setBounds (r);
}

void BusStripComponent::updateMeter()
{
    const bool muted = core.engine.getBusMute (bus).isOn();
    meterL.setMuted (muted);
    meterR.setMuted (muted);
    meterL.pushPeak (core.engine.getBusPeak (bus, 0));
    meterR.pushPeak (core.engine.getBusPeak (bus, 1));
    fxSlots.refresh();

    if (--refreshCountdown <= 0)   // la matrice a pu changer ailleurs
    {
        refreshCountdown = 10;
        refreshSendButton();
    }

    if (! nameLabel.isBeingEdited() && nameLabel.getText() != core.engine.getBusName (bus))
        nameLabel.setText (core.engine.getBusName (bus), juce::dontSendNotification);   // session rechargée
}

//==============================================================================
MixerView::MixerView (AppCore& c)
    : core (c),
      monitorPreFx (c.midi, fr ("PRÉ-FX"), Colours::on),
      monitorDim   (c.midi, "DIM", Colours::solo),
      monitorMute  (c.midi, "MUTE", Colours::mute),
      monitorGain  (c.midi, juce::Slider::LinearVertical),
      masterFader  (c.midi, juce::Slider::LinearVertical),
      masterMute   (c.midi, "MUTE", Colours::mute)
{
    for (int i = 0; i < core.engine.getNumChannels(); ++i)
    {
        stripHolder.addAndMakeVisible (strips.add (new ChannelStripComponent (core, i)));
    }

    for (int b = 0; b < AudioEngine::numBuses; ++b)
        stripHolder.addAndMakeVisible (busStrips.add (new BusStripComponent (core, b)));

    viewport.setViewedComponent (&stripHolder, false);
    viewport.setScrollBarsShown (false, true);
    addAndMakeVisible (viewport);

    showButton.setTooltip (fr ("Choisir les voies et les groupes affichés (les voies masquées continuent de sonner). "
                               "Raccourci : clic droit sur le nom d'une voie ou d'un groupe."));
    showButton.onClick = [this] { showVisibilityMenu(); };
    showAllButton.onClick = [this]
    {
        for (int i = 0; i < core.engine.getNumChannels(); ++i) core.setStripHidden (i, false);
        for (int b = 0; b < AudioEngine::numBuses; ++b)
            if (b < 8 || core.isBusUsed (b))
                core.setBusHidden (b, false);
    };
    for (auto* comp : std::initializer_list<juce::Component*> { &showButton, &showAllButton })
        addAndMakeVisible (comp);

    monitorOutBox.setTooltip (fr ("Paire de sorties physiques recevant le retour casque très basse latence "
                                  "(voies dont le bouton MON est allumé)."));
    monitorOutBox.onChange = [this]
    {
        const int id = monitorOutBox.getSelectedId();
        if (id >= 1)
            core.engine.setMonitorOutputPair (id - 1);
    };
    monitorPreFx.setParameter (&core.engine.monitorPreFx);
    monitorPreFx.setTooltip (fr ("PRÉ-FX allumé (recommandé) : prend le son directement à l'entrée avec 0 ms de latence d'effets. "
                                 "Éteint (POST-FX) : inclut l'EQ, le compresseur et les plugins de la voie."));
    monitorDim.setParameter (&core.engine.monitorDim);
    monitorDim.setTooltip (fr ("Atténue le retour casque de 15 dB en un clic (pratique pour parler sans couper le retour)."));
    monitorMute.setParameter (&core.engine.monitorMute);
    monitorMute.setTooltip (fr ("Coupe le retour casque direct."));
    monitorGain.setParameter (&core.engine.monitorGain);
    monitorGain.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 60, 18);
    setCapColour (monitorGain, Colours::on);
    for (auto* comp : std::initializer_list<juce::Component*> { &monitorOutBox, &monitorPreFx, &monitorDim, &monitorMute, &monitorGain })
        addAndMakeVisible (comp);
    refreshMonitorOutputs();

    masterFader.setParameter (&core.engine.masterFader);
    masterFader.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 60, 18);
    setCapColour (masterFader, juce::Colour (0xffd23a3a));
    masterMute.setParameter (&core.engine.masterMute);
    for (auto* comp : std::initializer_list<juce::Component*> { &masterFader, &masterMute, &masterMeterL, &masterMeterR })
        addAndMakeVisible (comp);

    startTimerHz (30);
}

void MixerView::refreshMonitorOutputs()
{
    const int nOut = core.engine.getNumOutputs();
    const int pairs = juce::jmax (1, nOut / 2);
    const int selected = juce::jlimit (0, pairs - 1, core.engine.getMonitorOutputPair());
    if (nOut == lastMonitorOutputs && monitorOutBox.getNumItems() == pairs)
    {
        if (monitorOutBox.getSelectedId() != selected + 1)
            monitorOutBox.setSelectedId (selected + 1, juce::dontSendNotification);
        return;
    }

    lastMonitorOutputs = nOut;
    monitorOutBox.clear (juce::dontSendNotification);
    for (int p = 0; p < pairs; ++p)
        monitorOutBox.addItem ("Out " + juce::String (p * 2 + 1) + "-" + juce::String (p * 2 + 2), p + 1);
    monitorOutBox.setSelectedId (selected + 1, juce::dontSendNotification);
}

void MixerView::showVisibilityMenu()
{
    juce::PopupMenu m;
    m.addSectionHeader (fr ("VOIES AFFICHÉES"));
    if (core.engine.getNumChannels() <= 16)
    {
        for (int i = 0; i < core.engine.getNumChannels(); ++i)
            m.addItem (1 + i, core.engine.getChannelName (i), true, ! core.isStripHidden (i));
    }
    else
    {
        juce::PopupMenu stripsMenu;
        for (int i = 0; i < core.engine.getNumChannels(); ++i)
            stripsMenu.addItem (1 + i, core.engine.getChannelName (i), true, ! core.isStripHidden (i));
        m.addSubMenu (fr ("Voies de la console (") + juce::String (core.engine.getNumChannels()) + ")", stripsMenu);
    }
    m.addSectionHeader (fr ("GROUPES AFFICHÉS"));
    for (int b = 0; b < AudioEngine::numBuses; ++b)
        if (b < 8 || core.isBusUsed (b) || ! core.isBusHidden (b))
            m.addItem (100 + b, core.engine.getBusName (b), true, ! core.isBusHidden (b));
    m.addSeparator();
    m.addItem (200, fr ("Masquer les groupes qui ne servent pas"));
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&showButton), [this] (int r)
    {
        if (r >= 1 && r < 100)        core.setStripHidden (r - 1, ! core.isStripHidden (r - 1));
        else if (r >= 100 && r < 200) core.setBusHidden (r - 100, ! core.isBusHidden (r - 100));
        else if (r == 200)
            for (int b = 0; b < AudioEngine::numBuses; ++b)
                if (! core.isBusUsed (b))
                    core.setBusHidden (b, true);
    });
}

void MixerView::StripHolder::paint (juce::Graphics& g)
{
    for (auto& s : sections)
    {
        auto r = s.area.reduced (2, 0);
        g.setColour (Colours::panelLight);
        g.fillRect (r);
        g.setColour (s.colour);
        g.fillRect (r.removeFromBottom (3));
        g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        g.drawText (s.name, r.reduced (6, 0), juce::Justification::centredLeft, true);
    }
}

void MixerView::paint (juce::Graphics& g)
{
    paintTexture (g, getLocalBounds(), Colours::background);

    // Panneau Retour casque très basse latence
    paintStripFrame (g, monitorArea);
    {
        auto hdr = monitorArea.withHeight (22).reduced (4, 3);
        g.setColour (Colours::on);
        g.fillRect (monitorArea.getX() + 1, monitorArea.getY() + 1, monitorArea.getWidth() - 2, 3);
        g.setColour (Colours::text);
        g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
        g.drawText (fr ("RETOUR"), hdr, juce::Justification::centred);

        auto badge = monitorArea.withTop (monitorArea.getBottom() - 24).reduced (8, 3);
        g.setColour (monitorLatencyColour.withAlpha (0.18f));
        g.fillRoundedRectangle (badge.toFloat(), 6.0f);
        g.setColour (monitorLatencyColour.withAlpha (0.65f));
        g.drawRoundedRectangle (badge.toFloat(), 6.0f, 1.0f);
        g.setColour (monitorLatencyColour);
        g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
        g.drawText (monitorLatencyText, badge, juce::Justification::centred);
    }

    paintStripFrame (g, masterArea);
    g.setColour (Colours::text);
    g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
    g.drawText ("MASTER L / R", masterArea.withTop (masterArea.getBottom() - 26), juce::Justification::centred);
}

void MixerView::resized()
{
    auto r = getLocalBounds().reduced (6);

    masterArea = r.removeFromRight (100);
    r.removeFromRight (8);
    monitorArea = r.removeFromRight (114);
    r.removeFromRight (8);
    {
        auto mon = monitorArea.reduced (7, 8);
        mon.removeFromTop (18);      // titre RETOUR
        mon.removeFromBottom (22);   // badge latence
        monitorOutBox.setBounds (mon.removeFromTop (22));
        mon.removeFromTop (6);
        monitorPreFx.setBounds (mon.removeFromTop (18));
        mon.removeFromTop (5);
        {
            auto row = mon.removeFromTop (18);
            const int half = (row.getWidth() - 4) / 2;
            monitorDim.setBounds (row.removeFromLeft (half));
            monitorMute.setBounds (row.withTrimmedLeft (4));
        }
        mon.removeFromTop (8);
        monitorGain.setBounds (mon);
    }
    {
        auto m = masterArea.reduced (8, 8);
        m.removeFromBottom (24);
        masterMute.setBounds (m.removeFromTop (17).reduced (10, 0));
        m.removeFromTop (12);
        auto meters = m.removeFromRight (16).withTrimmedBottom (22);
        masterMeterL.setBounds (meters.removeFromLeft (7));
        meters.removeFromLeft (2);
        masterMeterR.setBounds (meters);
        masterFader.setBounds (m);
    }

    auto bar = r.removeFromTop (28);
    showButton.setBounds (bar.removeFromLeft (224));
    bar.removeFromLeft (8);
    showAllButton.setBounds (bar.removeFromLeft (130));
    r.removeFromTop (6);

    int hiddenCount = 0;
    for (int i = 0; i < strips.size(); ++i) hiddenCount += core.isStripHidden (i) ? 1 : 0;
    for (int b = 0; b < busStrips.size(); ++b)
        if ((b < 8 || core.isBusUsed (b)) && core.isBusHidden (b))
            ++hiddenCount;
    showButton.setButtonText (hiddenCount == 0 ? fr ("AFFICHAGE ▾  (tout visible)")
                                               : fr ("AFFICHAGE ▾  (") + juce::String (hiddenCount) + fr (" masqué(s))"));
    showAllButton.setEnabled (hiddenCount > 0);

    viewport.setBounds (r);
    constexpr int stripW = 72, busW = 74, gap = 10, sectionH = 22;
    stripHolder.sections.clear();

    // tranches visibles, regroupées par famille consécutive (Micros / Lignes), puis les groupes
    int x = 0;
    juce::String currentFamily;
    auto family = [this] (int ch) { return core.engine.getChannelName (ch).startsWithIgnoreCase ("Mic") ? juce::String ("MICROS") : juce::String ("LIGNES"); };
    std::vector<std::pair<int, int>> placed;   // (index, x) pour les tranches
    for (int i = 0; i < strips.size(); ++i)
    {
        strips[i]->setVisible (! core.isStripHidden (i));
        if (core.isStripHidden (i))
            continue;
        const auto fam = family (i);
        if (fam != currentFamily || stripHolder.sections.empty())
        {
            stripHolder.sections.push_back ({ { x, 0, 0, sectionH }, fam == "MICROS" ? fr ("MICROS") : fr ("LIGNES"), fam == "MICROS" ? Colours::mic : Colours::line });
            currentFamily = fam;
        }
        placed.push_back ({ i, x });
        x += stripW;
        stripHolder.sections.back().area.setRight (x);
    }

    bool anyBus = false;
    std::vector<std::pair<int, int>> placedBus;
    for (int b = 0; b < busStrips.size(); ++b)
    {
        busStrips[b]->setVisible (! core.isBusHidden (b));
        if (core.isBusHidden (b))
            continue;
        if (! anyBus)
        {
            x += gap;
            stripHolder.sections.push_back ({ { x, 0, 0, sectionH }, fr ("GROUPES (bus)"), Colours::bus });
            anyBus = true;
        }
        placedBus.push_back ({ b, x });
        x += busW;
        stripHolder.sections.back().area.setRight (x);
    }

    // nombre de voies dans le bandeau : « MICROS · 8 »
    for (auto& sec : stripHolder.sections)
    {
        const int n = sec.area.getWidth() / (sec.colour == Colours::bus ? busW : stripW);
        sec.name << "  " << juce::String (juce::CharPointer_UTF8 ("\xc2\xb7")) << "  " << n;
    }

    const int totalW = juce::jmax (x, 1);
    const int h = r.getHeight() - (totalW > r.getWidth() ? viewport.getScrollBarThickness() : 0);
    stripHolder.setSize (totalW, h);
    for (auto& [i, sx] : placed)
        strips[i]->setBounds (sx, sectionH + 2, stripW, h - sectionH - 2);
    for (auto& [b, bx] : placedBus)
        busStrips[b]->setBounds (bx, sectionH + 2, busW, h - sectionH - 2);
    stripHolder.repaint();
    lastLayoutSerial = core.getLayoutSerial();
}

void MixerView::timerCallback()
{
    if (core.getLayoutSerial() != lastLayoutSerial)
        resized();

    refreshMonitorOutputs();

    juce::String latText = "--";
    juce::Colour latCol = Colours::textDim;
    if (auto* dev = core.deviceManager.getCurrentAudioDevice())
    {
        const double sr = dev->getCurrentSampleRate();
        if (sr > 0.0)
        {
            const int inLat = dev->getInputLatencyInSamples();
            const int outLat = dev->getOutputLatencyInSamples();
            const int buf = dev->getCurrentBufferSizeSamples();
            const int totalSamples = (inLat + outLat > 0) ? (inLat + outLat) : (buf * 2);
            const double ms = 1000.0 * (double) totalSamples / sr;
            latText = juce::String (ms, 1) + " ms";
            latCol = ms <= 8.0 ? Colours::on
                   : ms <= 18.0 ? Colours::solo
                   : Colours::mute;
        }
    }
    if (latText != monitorLatencyText || latCol != monitorLatencyColour)
    {
        monitorLatencyText = latText;
        monitorLatencyColour = latCol;
        repaint (monitorArea);
    }

    for (auto* s : strips)
        s->updateMeter();
    for (auto* b : busStrips)
        b->updateMeter();

    const bool masterMuted = core.engine.masterMute.isOn();
    masterMeterL.setMuted (masterMuted);
    masterMeterR.setMuted (masterMuted);
    masterMeterL.pushPeak (core.engine.getMasterPeak (0));
    masterMeterR.pushPeak (core.engine.getMasterPeak (1));
}

} // namespace diligence
