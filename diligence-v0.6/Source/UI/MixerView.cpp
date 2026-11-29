#include "MixerView.h"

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
      phase  (c.midi, "PHASE", Colours::accent),
      eqOn   (c.midi, "EQ", Colours::on),
      compOn (c.midi, "COMP", Colours::on),
      solo   (c.midi, "SOLO", Colours::solo),
      mute   (c.midi, "MUTE", Colours::mute),
      link   (c.midi, "LINK", Colours::accent),
      pan    (c.midi, juce::Slider::LinearHorizontal),
      fader  (c.midi, juce::Slider::LinearVertical)
{
    const auto& p = core.engine.getChannelParams (ch);
    groupColour = juce::isPositiveAndBelow (ch, core.profile.numInputs())
                    && ! core.profile.inputs[ch].name.startsWithIgnoreCase ("Mic") ? Colours::line : Colours::mic;

    phase.setParameter (p.phase);
    eqOn.setParameter (p.eqOn);
    compOn.setParameter (p.compOn);
    solo.setParameter (p.solo);
    mute.setParameter (p.mute);
    link.setParameter (p.link);
    pan.setParameter (p.pan);
    fader.setParameter (p.fader);

    pan.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    fader.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 54, 18);

    for (auto* comp : std::initializer_list<juce::Component*> { &phase, &eqOn, &compOn, &solo, &mute, &pan, &fader, &inMeter, &outMeter })
        addAndMakeVisible (comp);

    // LINK sur les voies impaires (1, 3, 5…) : lie la paire, comme sur la console TASCAM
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

    paintNameBox (g, nameBox, core.engine.getChannelName (channel), selected, groupColour);
    paintPanLegend (g, panLegend);

    if (selected)
    {
        g.setColour (Colours::accent);
        g.drawRect (getLocalBounds(), 1);
    }
}

void ChannelStripComponent::resized()
{
    auto r = getLocalBounds().reduced (4, 4);
    nameBox = r.removeFromTop (20);
    r.removeFromTop (6);

    auto button = [&r] (juce::Component& b, int gapAfter = 2) { b.setBounds (r.removeFromTop (17)); r.removeFromTop (gapAfter); };
    button (phase);
    button (eqOn);
    button (compOn, 8);
    button (solo);
    button (mute, 8);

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
        m.addItem (2, fr ("Régler EQ / compresseur"));
        m.showMenuAsync (juce::PopupMenu::Options(), [this] (int r)
        {
            if (r == 1) core.setStripHidden (channel, true);
            if (r == 2 && onSelect) onSelect (channel);
        });
        return;
    }
    if (onSelect)
        onSelect (channel);
}

void ChannelStripComponent::updateMeter()
{
    inMeter.pushPeak (core.engine.getStrip (channel).takeInputPeak());
    outMeter.pushPeak (core.engine.getStrip (channel).takeOutputPeak());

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
      mute (c.midi, "MUTE", Colours::mute),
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

    sendButton.onClick = [this] { showSendMenu(); };
    refreshSendButton();

    for (auto* comp : std::initializer_list<juce::Component*> { &nameLabel, &sendButton, &fader, &mute, &meterL, &meterR })
        addAndMakeVisible (comp);
}

void BusStripComponent::mouseDown (const juce::MouseEvent& e)
{
    if (! e.mods.isPopupMenu())
        return;
    juce::PopupMenu m;
    m.addSectionHeader (core.engine.getBusName (bus));
    m.addItem (1, fr ("Masquer ce groupe (le son continue)"));
    m.showMenuAsync (juce::PopupMenu::Options(), [this] (int r) { if (r == 1) core.setBusHidden (bus, true); });
}

void BusStripComponent::refreshSendButton()
{
    const auto sends = core.describeBusSends (bus);
    const auto first = sends.upToFirstOccurrenceOf (",", false, false);
    sendButton.setButtonText (sends.isEmpty() ? fr ("ENVOI ▾") : fr ("→ ") + first + (sends.contains (",") ? "+" : ""));
    sendButton.setTooltip (fr ("Bus ") + juce::String (bus + 1) + fr (" : où envoyer ce groupe de pistes.\n")
                           + (sends.isEmpty() ? fr ("Pour l'instant, il ne va nulle part (sauf OBS, via la source « Diligence »).")
                                              : fr ("Envoyé vers : ") + sends)
                           + fr ("\nClic : sorties TASCAM, micros virtuels, autres sorties Windows."));
}

void BusStripComponent::showSendMenu()
{
    juce::PopupMenu m;
    m.addSectionHeader (fr ("Envoyer « ") + core.engine.getBusName (bus) + fr (" » vers"));

    m.addSectionHeader ("SORTIES DE L'INTERFACE");
    const int pairs = core.engine.getNumOutputs() / 2;
    for (int p = 0; p < pairs; ++p)
        m.addItem (1 + p, "Out " + juce::String (p * 2 + 1) + "-" + juce::String (p * 2 + 2), true, core.isBusSentToOutputPair (bus, p));

    const auto devices = core.listOutputDevices();
    juce::StringArray virtuals, others;
    for (auto& d : devices)
        (AppCore::isVirtualDevice (d) ? virtuals : others).add (d);

    m.addSectionHeader (fr ("MICROS VIRTUELS (Discord, jeux, appels…)"));
    if (virtuals.isEmpty())
        m.addItem (-1, fr ("Aucun périphérique virtuel installé (VB-Cable, VB-Matrix…)"), false);
    for (int i = 0; i < virtuals.size(); ++i)
    {
        const auto mic = AppCore::micForVirtualOutput (virtuals[i]);
        m.addItem (100 + i, AppCore::shortName (virtuals[i]) + (mic.isNotEmpty() ? fr ("   → micro « ") + mic + fr (" »") : juce::String()),
                   true, core.isBusSentToDevice (bus, virtuals[i]));
    }

    juce::PopupMenu otherMenu;
    for (int i = 0; i < others.size(); ++i)
        otherMenu.addItem (300 + i, AppCore::shortName (others[i]), true, core.isBusSentToDevice (bus, others[i]));
    m.addSubMenu ("Autres sorties Windows (haut-parleurs, HDMI…)", otherMenu, ! others.isEmpty());

    m.addSectionHeader ("OBS");
    m.addItem (-2, fr ("Source « Diligence (bus audio) » → bus ") + juce::String (bus + 1)
                   + (core.isObsShareActive() ? fr (" : disponible") : fr (" : indisponible")), false, core.isObsShareActive());

    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&sendButton),
                     [this, virtuals, others] (int r)
                     {
                         juce::String err;
                         if (r >= 1 && r < 100)
                             core.setBusSentToOutputPair (bus, r - 1, ! core.isBusSentToOutputPair (bus, r - 1));
                         else if (r >= 100 && r < 300 && juce::isPositiveAndBelow (r - 100, virtuals.size()))
                             err = core.setBusSentToDevice (bus, virtuals[r - 100], ! core.isBusSentToDevice (bus, virtuals[r - 100]));
                         else if (r >= 300 && juce::isPositiveAndBelow (r - 300, others.size()))
                             err = core.setBusSentToDevice (bus, others[r - 300], ! core.isBusSentToDevice (bus, others[r - 300]));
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
    r.removeFromTop (1);
    mute.setBounds (r.removeFromTop (17));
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
    meterL.pushPeak (core.engine.takeBusPeak (bus, 0));
    meterR.pushPeak (core.engine.takeBusPeak (bus, 1));

    if (--refreshCountdown <= 0)   // la matrice a pu changer ailleurs
    {
        refreshCountdown = 10;
        refreshSendButton();
    }

    if (! nameLabel.isBeingEdited() && nameLabel.getText() != core.engine.getBusName (bus))
        nameLabel.setText (core.engine.getBusName (bus), juce::dontSendNotification);   // session rechargée
}

//==============================================================================
static void paintGraphBackground (juce::Graphics& g, juce::Rectangle<float> r)
{
    g.setColour (Colours::lcdBack);
    g.fillRect (r);
    g.setColour (Colours::border);
    g.drawRect (r, 1.0f);
}

void EqCurve::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    paintGraphBackground (g, r);
    r = r.reduced (1.0f);

    const double sr = core.engine.getSampleRate() > 0 ? core.engine.getSampleRate() : 48000.0;
    const auto& p = core.engine.getChannelParams (channel);
    constexpr double fMin = 20.0, fMax = 20000.0, dbRange = 15.0;

    auto xForFreq = [&] (double f) { return r.getX() + (float) (std::log (f / fMin) / std::log (fMax / fMin)) * r.getWidth(); };
    auto yForDb = [&] (double db) { return r.getCentreY() - (float) (db / dbRange) * r.getHeight() * 0.5f; };

    g.setFont (juce::FontOptions (9.0f));
    for (double f : { 100.0, 1000.0, 10000.0 })
    {
        g.setColour (Colours::raised);
        g.drawVerticalLine ((int) xForFreq (f), r.getY(), r.getBottom());
        g.setColour (Colours::textDim);
        g.drawText (f >= 1000.0 ? juce::String ((int) (f / 1000.0)) + "k" : juce::String ((int) f),
                    (int) xForFreq (f) + 2, (int) r.getBottom() - 11, 30, 10, juce::Justification::left);
    }
    for (double db : { -12.0, -6.0, 0.0, 6.0, 12.0 })
    {
        g.setColour (juce::exactlyEqual (db, 0.0) ? Colours::textDim.withAlpha (0.6f) : Colours::raised);
        g.drawHorizontalLine ((int) yForDb (db), r.getX(), r.getRight());
    }

    juce::Path path;
    for (int x = 0; x <= (int) r.getWidth(); x += 2)
    {
        const double f = fMin * std::pow (fMax / fMin, x / (double) r.getWidth());
        const float y = yForDb (juce::jlimit (-dbRange, dbRange, ChannelStrip::eqResponseDb (p, f, sr)));
        if (x == 0) path.startNewSubPath (r.getX(), y);
        else        path.lineTo (r.getX() + (float) x, y);
    }
    g.setColour (p.eqOn->isOn() ? Colours::lcd : Colours::textDim);
    g.strokePath (path, juce::PathStrokeType (1.8f));
}

void CompCurve::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    paintGraphBackground (g, r);
    r = r.reduced (1.0f);

    const auto& p = core.engine.getChannelParams (channel);
    const float thr = p.compThreshold->get(), ratio = juce::jmax (1.0f, p.compRatio->get()), gain = p.compGain->get();
    constexpr float range = 48.0f;   // de -48 dB à 0 dB
    auto toX = [&] (float db) { return r.getX() + (db + range) / range * r.getWidth(); };
    auto toY = [&] (float db) { return r.getBottom() - (juce::jlimit (-range, 0.0f, db) + range) / range * r.getHeight(); };

    g.setColour (Colours::raised);
    for (float db : { -36.0f, -24.0f, -12.0f })
    {
        g.drawVerticalLine ((int) toX (db), r.getY(), r.getBottom());
        g.drawHorizontalLine ((int) toY (db), r.getX(), r.getRight());
    }

    juce::Path path;
    for (int i = 0; i <= 48; ++i)
    {
        const float in = -range + (float) i;
        const float out = (in > thr ? thr + (in - thr) / ratio : in) + gain;
        if (i == 0) path.startNewSubPath (toX (in), toY (out));
        else        path.lineTo (toX (in), toY (out));
    }
    g.setColour (p.compOn->isOn() ? Colours::lcd : Colours::textDim);
    g.strokePath (path, juce::PathStrokeType (1.8f));
}

//==============================================================================
ParamSlider& ChannelDetailComponent::knob (std::unique_ptr<ParamSlider>& s)
{
    s = std::make_unique<ParamSlider> (core.midi, juce::Slider::RotaryHorizontalVerticalDrag);
    s->setTextBoxStyle (juce::Slider::TextBoxRight, false, 58, 18);
    addAndMakeVisible (*s);
    return *s;
}

ChannelDetailComponent::ChannelDetailComponent (AppCore& c)
    : core (c),
      eqOn (c.midi, "EQ ON", Colours::on),
      compOn (c.midi, "COMP ON", Colours::on),
      curve (c), compCurve (c)
{
    for (auto* s : { &lowGain, &lowFreq, &lmGain, &lmFreq, &lmQ, &hmGain, &hmFreq, &hmQ, &highGain, &highFreq,
                     &threshold, &ratio, &attack, &release, &makeup, &trim })
        knob (*s);
    for (auto* s : { &trim, &lowGain, &lmGain, &hmGain, &highGain })
        setBipolar (**s);

    addAndMakeVisible (eqOn);
    addAndMakeVisible (compOn);
    addAndMakeVisible (curve);
    addAndMakeVisible (compCurve);
    grMeter.gainReductionMode = true;
    grMeter.setTooltip (fr ("Réduction de gain du compresseur"));
    addAndMakeVisible (grMeter);

    setChannel (0);
    startTimerHz (30);
}

void ChannelDetailComponent::setChannel (int ch)
{
    channel = ch;
    const auto& p = core.engine.getChannelParams (ch);

    trim->setParameter (p.trim);
    eqOn.setParameter (p.eqOn);           compOn.setParameter (p.compOn);
    lowGain->setParameter (p.lowGain);    lowFreq->setParameter (p.lowFreq);
    lmGain->setParameter (p.lmGain);      lmFreq->setParameter (p.lmFreq);   lmQ->setParameter (p.lmQ);
    hmGain->setParameter (p.hmGain);      hmFreq->setParameter (p.hmFreq);   hmQ->setParameter (p.hmQ);
    highGain->setParameter (p.highGain);  highFreq->setParameter (p.highFreq);
    threshold->setParameter (p.compThreshold); ratio->setParameter (p.compRatio);
    attack->setParameter (p.compAttack);  release->setParameter (p.compRelease); makeup->setParameter (p.compGain);
    curve.setChannel (ch);
    compCurve.setChannel (ch);
    repaint();
}

void ChannelDetailComponent::paint (juce::Graphics& g)
{
    paintTexture (g, getLocalBounds(), Colours::background);
    const auto name = core.engine.getChannelName (channel).toUpperCase();
    paintSectionFrame (g, eqArea, fr ("ÉGALISEUR  ·  ") + name);
    paintSectionFrame (g, compArea, fr ("COMPRESSEUR  ·  ") + name);

    g.setFont (juce::FontOptions (9.5f, juce::Font::bold));
    for (auto& [r, text] : captions)
    {
        g.setColour (text.startsWith ("#") ? Colours::text : Colours::textDim);
        g.setFont (juce::FontOptions (text.startsWith ("#") ? 12.0f : 9.5f, juce::Font::bold));
        g.drawText (text.startsWith ("#") ? text.substring (1) : text, r,
                    text.startsWith ("#") ? juce::Justification::centredLeft : juce::Justification::bottomLeft);
    }
}

void ChannelDetailComponent::resized()
{
    captions.clear();
    auto r = getLocalBounds().reduced (6, 6);
    compArea = r.removeFromRight (juce::jmin (560, r.getWidth() / 2 - 20));
    r.removeFromRight (8);
    eqArea = r;

    // ---- Égaliseur : courbe à gauche, 4 lignes HIGH / HIGH MID / LOW MID / LOW ----
    {
        auto a = eqArea.reduced (8, 6);
        auto head = a.removeFromTop (20);
        eqOn.setBounds (head.removeFromRight (80));
        a.removeFromTop (4);
        curve.setBounds (a.removeFromLeft (juce::jlimit (160, 300, a.getWidth() - 560)));
        a.removeFromLeft (12);

        const int knobW = 28, cellW = juce::jlimit (90, 110, (a.getWidth() - 76) / 3 - 10);
        const int rowH = juce::jmin (36, a.getHeight() / 4);
        struct Band { const char* name; ParamSlider* gain; ParamSlider* freq; ParamSlider* q; };
        const Band bands[] = { { "HIGH", highGain.get(), highFreq.get(), nullptr },
                               { "HIGH MID", hmGain.get(), hmFreq.get(), hmQ.get() },
                               { "LOW MID", lmGain.get(), lmFreq.get(), lmQ.get() },
                               { "LOW", lowGain.get(), lowFreq.get(), nullptr } };
        for (auto& b : bands)
        {
            auto row = a.removeFromTop (rowH);
            captions.push_back ({ row.removeFromLeft (76), juce::String ("#") + b.name });
            auto place = [&] (ParamSlider* s, const char* cap)
            {
                auto cell = row.removeFromLeft (cellW);
                row.removeFromLeft (10);
                if (s == nullptr) return;
                s->setTextBoxStyle (juce::Slider::TextBoxRight, false, juce::jmin (70, cellW - knobW - 4), 18);
                s->setBounds (cell.withHeight (rowH - 2));
                captions.push_back ({ cell.withTrimmedLeft (knobW + 2).withHeight (rowH - 20), cap });
            };
            place (b.gain, "GAIN dB");
            place (b.freq, "FREQ Hz");
            place (b.q, "Q");
        }
    }

    // ---- Compresseur : courbe + GR à gauche, 2 x 3 réglages ----
    {
        auto a = compArea.reduced (8, 6);
        auto head = a.removeFromTop (20);
        compOn.setBounds (head.removeFromRight (90));
        a.removeFromTop (4);
        const int graph = juce::jmin (a.getHeight(), 140);
        compCurve.setBounds (a.removeFromLeft (graph).withHeight (graph));
        a.removeFromLeft (4);
        grMeter.setBounds (a.removeFromLeft (8).withHeight (graph));
        a.removeFromLeft (14);

        const int cellW = juce::jlimit (90, 110, a.getWidth() / 3 - 14);
        const int rowH = juce::jmin (44, a.getHeight() / 2);
        struct Cell { ParamSlider* s; const char* cap; };
        const Cell rowsCells[2][3] = { { { threshold.get(), "THRESHOLD dB" }, { ratio.get(), "RATIO" }, { makeup.get(), "GAIN dB" } },
                                       { { attack.get(), "ATTACK ms" }, { release.get(), "RELEASE ms" }, { trim.get(), "TRIM dB" } } };
        for (auto& rowCells : rowsCells)
        {
            auto row = a.removeFromTop (rowH);
            for (auto& c : rowCells)
            {
                auto cell = row.removeFromLeft (cellW);
                row.removeFromLeft (14);
                c.s->setTextBoxStyle (juce::Slider::TextBoxRight, false, juce::jmin (70, cellW - 32), 18);
                c.s->setBounds (cell.withTrimmedTop (rowH - 36));
                captions.push_back ({ cell.withTrimmedLeft (30).withHeight (rowH - 18), c.cap });
            }
        }
    }
}

void ChannelDetailComponent::timerCallback()
{
    grMeter.setGainReductionDb (core.engine.getStrip (channel).getGainReductionDb());
}

//==============================================================================
MixerView::MixerView (AppCore& c)
    : core (c),
      masterFader (c.midi, juce::Slider::LinearVertical),
      masterMute (c.midi, "MUTE", Colours::mute),
      detail (c)
{
    for (int i = 0; i < core.engine.getNumChannels(); ++i)
    {
        auto* s = strips.add (new ChannelStripComponent (core, i));
        s->onSelect = [this] (int ch) { select (ch); };
        stripHolder.addAndMakeVisible (s);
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
        for (int b = 0; b < AudioEngine::numBuses; ++b) core.setBusHidden (b, false);
    };
    visibilityHint.setText (fr ("Clic droit sur le nom d'une voie ou d'un groupe pour la masquer.  Clic sur le nom = ses réglages en haut."),
                            juce::dontSendNotification);
    visibilityHint.setFont (juce::FontOptions (11.5f));
    visibilityHint.setColour (juce::Label::textColourId, Colours::textDim);
    for (auto* comp : std::initializer_list<juce::Component*> { &showButton, &showAllButton })
        addAndMakeVisible (comp);

    masterFader.setParameter (&core.engine.masterFader);
    masterFader.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 60, 18);
    setCapColour (masterFader, juce::Colour (0xffd23a3a));
    masterMute.setParameter (&core.engine.masterMute);
    for (auto* comp : std::initializer_list<juce::Component*> { &masterFader, &masterMute, &masterMeterL, &masterMeterR, &detail })
        addAndMakeVisible (comp);

    select (0);
    startTimerHz (30);
}

void MixerView::select (int ch)
{
    for (auto* s : strips)
        s->setSelected (s->channel == ch);
    detail.setChannel (ch);
}

void MixerView::showVisibilityMenu()
{
    juce::PopupMenu m;
    m.addSectionHeader (fr ("VOIES AFFICHÉES"));
    for (int i = 0; i < core.engine.getNumChannels(); ++i)
        m.addItem (1 + i, core.engine.getChannelName (i), true, ! core.isStripHidden (i));
    m.addSectionHeader (fr ("GROUPES AFFICHÉS"));
    for (int b = 0; b < AudioEngine::numBuses; ++b)
        m.addItem (100 + b, core.engine.getBusName (b), true, ! core.isBusHidden (b));
    m.addSeparator();
    m.addItem (200, fr ("Masquer les groupes qui ne servent pas"));
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&showButton), [this] (int r)
    {
        if (r >= 1 && r < 100)        core.setStripHidden (r - 1, ! core.isStripHidden (r - 1));
        else if (r >= 100 && r < 200) core.setBusHidden (r - 100, ! core.isBusHidden (r - 100));
        else if (r == 200)
            for (int b = 0; b < AudioEngine::numBuses; ++b)
            {
                bool used = core.describeBusSends (b).isNotEmpty();
                for (int src = 0; src < core.engine.getNumSources() && ! used; ++src)
                    used = core.matrix.isConnected (src, core.engine.destForBus (b, 0)) || core.matrix.isConnected (src, core.engine.destForBus (b, 1));
                if (! used) core.setBusHidden (b, true);
            }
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
    paintStripFrame (g, masterArea);
    g.setColour (Colours::text);
    g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
    g.drawText ("MASTER L / R", masterArea.withTop (masterArea.getBottom() - 26), juce::Justification::centred);
}

void MixerView::resized()
{
    auto r = getLocalBounds().reduced (6);
    detail.setBounds (r.removeFromTop (190));
    r.removeFromTop (6);

    masterArea = r.removeFromRight (100);
    r.removeFromRight (8);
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

    auto bar = r.removeFromTop (24);
    showButton.setBounds (bar.removeFromLeft (190));
    bar.removeFromLeft (4);
    showAllButton.setBounds (bar.removeFromLeft (110));
    bar.removeFromLeft (10);
    visibilityHint.setBounds (bar);
    r.removeFromTop (4);

    int hiddenCount = 0;
    for (int i = 0; i < strips.size(); ++i) hiddenCount += core.isStripHidden (i) ? 1 : 0;
    for (int b = 0; b < busStrips.size(); ++b) hiddenCount += core.isBusHidden (b) ? 1 : 0;
    showButton.setButtonText (hiddenCount == 0 ? fr ("AFFICHAGE ▾  (tout visible)")
                                               : fr ("AFFICHAGE ▾  (") + juce::String (hiddenCount) + fr (" masqués)"));
    showAllButton.setEnabled (hiddenCount > 0);

    viewport.setBounds (r);
    constexpr int stripW = 62, busW = 66, gap = 8, sectionH = 20;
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
            stripHolder.sections.push_back ({ { x, 0, 0, sectionH }, fam, fam == "MICROS" ? Colours::mic : Colours::line });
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
            stripHolder.sections.push_back ({ { x, 0, 0, sectionH }, "GROUPES (bus)", Colours::bus });
            anyBus = true;
        }
        placedBus.push_back ({ b, x });
        x += busW;
        stripHolder.sections.back().area.setRight (x);
    }

    // nombre de voies dans le bandeau : « MICROS · 8 »
    for (auto& sec : stripHolder.sections)
    {
        const int n = sec.area.getWidth() / (sec.name.startsWith ("GROUPES") ? busW : stripW);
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

    for (auto* s : strips)
        s->updateMeter();
    for (auto* b : busStrips)
        b->updateMeter();

    masterMeterL.pushPeak (core.engine.takeMasterPeak (0));
    masterMeterR.pushPeak (core.engine.takeMasterPeak (1));
}

} // namespace diligence
