#include "MixerView.h"

namespace diligence
{

//==============================================================================
ChannelStripComponent::ChannelStripComponent (AppCore& c, int ch)
    : channel (ch), core (c),
      phase  (c.midi, juce::CharPointer_UTF8 ("\xc3\x98"), Colours::accent),
      link   (c.midi, "LNK", Colours::accent),
      eqOn   (c.midi, "EQ", Colours::on),
      compOn (c.midi, "CP", Colours::on),
      mute   (c.midi, "M", Colours::mute),
      solo   (c.midi, "S", Colours::solo),
      pan    (c.midi, juce::Slider::RotaryHorizontalVerticalDrag),
      fader  (c.midi, juce::Slider::LinearVertical)
{
    const auto& p = core.engine.getChannelParams (ch);

    nameLabel.setText (core.engine.getChannelName (ch), juce::dontSendNotification);
    nameLabel.setJustificationType (juce::Justification::centred);
    nameLabel.setFont (juce::FontOptions (12.0f, juce::Font::bold));
    nameLabel.setEditable (false, true);   // double-clic pour renommer
    nameLabel.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (nameLabel);

    phase.setParameter (p.phase);
    link.setParameter (p.link);
    eqOn.setParameter (p.eqOn);
    compOn.setParameter (p.compOn);
    mute.setParameter (p.mute);
    solo.setParameter (p.solo);
    pan.setParameter (p.pan);
    fader.setParameter (p.fader);

    groupColour = juce::isPositiveAndBelow (ch, core.profile.numInputs())
                    && ! core.profile.inputs[ch].name.startsWithIgnoreCase ("Mic") ? Colours::line : Colours::mic;
    nameLabel.setColour (juce::Label::textColourId, Colours::text);
    setGroupColour (pan, groupColour);
    setGroupColour (fader, groupColour);
    setBipolar (pan);

    pan.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 40, 14);
    fader.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 50, 16);

    for (auto* comp : std::initializer_list<juce::Component*> { &phase, &eqOn, &compOn, &mute, &solo, &pan, &fader, &meter })
        addAndMakeVisible (comp);

    // Le link stéréo ne s'affiche que sur les canaux impairs (1, 3, 5…), comme sur la console TASCAM.
    if (ch % 2 == 0)
        addAndMakeVisible (link);
}

void ChannelStripComponent::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (selected ? Colours::panelLight : Colours::panel);
    g.fillRoundedRectangle (bounds, 5.0f);

    // bande de couleur du groupe (Mic / Line) + numéro
    auto band = bounds.removeFromTop (18.0f);
    g.setColour (groupColour.withAlpha (selected ? 0.95f : 0.75f));
    g.fillRoundedRectangle (band, 5.0f);
    g.fillRect (band.withTrimmedTop (10.0f));
    g.setColour (juce::Colours::black.withAlpha (0.8f));
    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    g.drawText (juce::String (channel + 1), band, juce::Justification::centred);

    if (selected)
    {
        g.setColour (groupColour);
        g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (1.0f), 5.0f, 1.5f);
    }

    const auto& p = core.engine.getChannelParams (channel);
    const bool followerLinked = channel % 2 == 1 && core.engine.getChannelParams (channel - 1).link->isOn();
    if (p.link->isOn() || followerLinked)
    {
        g.setColour (groupColour.withAlpha (0.6f));
        g.fillRect (channel % 2 == 0 ? getWidth() - 3 : 0, 20, 3, getHeight() - 24);
    }
}

void ChannelStripComponent::resized()
{
    auto r = getLocalBounds().reduced (4);
    r.removeFromTop (16);
    nameLabel.setBounds (r.removeFromTop (20));

    auto row = [&r] (int h) { auto x = r.removeFromTop (h); r.removeFromTop (3); return x; };

    auto r1 = row (20);
    phase.setBounds (r1.removeFromLeft (r1.getWidth() / 2).reduced (1, 0));
    link.setBounds (r1.reduced (1, 0));

    auto r2 = row (20);
    eqOn.setBounds (r2.removeFromLeft (r2.getWidth() / 2).reduced (1, 0));
    compOn.setBounds (r2.reduced (1, 0));

    pan.setBounds (row (62));

    auto bottom = r.removeFromBottom (22);
    mute.setBounds (bottom.removeFromLeft (bottom.getWidth() / 2).reduced (1, 0));
    solo.setBounds (bottom.reduced (1, 0));
    r.removeFromBottom (4);

    meter.setBounds (r.removeFromRight (8).withTrimmedBottom (18));
    fader.setBounds (r);
}

void ChannelStripComponent::mouseDown (const juce::MouseEvent&)
{
    if (onSelect)
        onSelect (channel);
}

void ChannelStripComponent::updateMeter()
{
    meter.pushPeak (core.engine.getStrip (channel).takeOutputPeak());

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
      fader (c.midi, juce::Slider::LinearVertical),
      mute (c.midi, "M", Colours::mute)
{
    nameLabel.setText (core.engine.getBusName (b), juce::dontSendNotification);
    nameLabel.setJustificationType (juce::Justification::centred);
    nameLabel.setFont (juce::FontOptions (12.0f, juce::Font::bold));
    nameLabel.setEditable (false, true);
    nameLabel.setTooltip (fr ("Double-clic pour renommer le bus"));
    nameLabel.onTextChange = [this] { core.engine.setBusName (bus, nameLabel.getText()); };

    typeLabel.setText ("BUS " + juce::String (b + 1), juce::dontSendNotification);
    typeLabel.setJustificationType (juce::Justification::centred);
    typeLabel.setFont (juce::FontOptions (10.0f));
    typeLabel.setColour (juce::Label::textColourId, juce::Colours::black.withAlpha (0.8f));
    typeLabel.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    setGroupColour (fader, Colours::bus);

    fader.setParameter (&core.engine.getBusFader (b));
    fader.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 50, 16);
    mute.setParameter (&core.engine.getBusMute (b));

    for (auto* comp : std::initializer_list<juce::Component*> { &nameLabel, &typeLabel, &fader, &mute, &meterL, &meterR })
        addAndMakeVisible (comp);
}

void BusStripComponent::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (Colours::panel);
    g.fillRoundedRectangle (bounds, 5.0f);
    auto band = bounds.removeFromTop (18.0f);
    g.setColour (Colours::bus.withAlpha (0.8f));
    g.fillRoundedRectangle (band, 5.0f);
    g.fillRect (band.withTrimmedTop (10.0f));
}

void BusStripComponent::resized()
{
    auto r = getLocalBounds().reduced (1);
    typeLabel.setBounds (r.removeFromTop (18));
    r = r.reduced (3, 2);
    nameLabel.setBounds (r.removeFromTop (20));
    r.removeFromTop (6);
    mute.setBounds (r.removeFromBottom (22).reduced (12, 0));
    r.removeFromBottom (4);
    auto meters = r.removeFromRight (16).withTrimmedBottom (18);
    meterL.setBounds (meters.removeFromLeft (7));
    meters.removeFromLeft (2);
    meterR.setBounds (meters);
    fader.setBounds (r);
}

void BusStripComponent::updateMeter()
{
    meterL.pushPeak (core.engine.takeBusPeak (bus, 0));
    meterR.pushPeak (core.engine.takeBusPeak (bus, 1));

    if (! nameLabel.isBeingEdited() && nameLabel.getText() != core.engine.getBusName (bus))
        nameLabel.setText (core.engine.getBusName (bus), juce::dontSendNotification);   // session rechargée
}

//==============================================================================
void EqCurve::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (Colours::background);
    g.fillRoundedRectangle (r, 4.0f);

    const double sr = core.engine.getSampleRate() > 0 ? core.engine.getSampleRate() : 48000.0;
    const auto& p = core.engine.getChannelParams (channel);
    constexpr double fMin = 20.0, fMax = 20000.0, dbRange = 15.0;

    auto xForFreq = [&] (double f) { return r.getX() + (float) (std::log (f / fMin) / std::log (fMax / fMin)) * r.getWidth(); };
    auto yForDb = [&] (double db) { return r.getCentreY() - (float) (db / dbRange) * r.getHeight() * 0.5f; };

    g.setColour (Colours::panelLight);
    for (double f : { 50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0 })
        g.drawVerticalLine ((int) xForFreq (f), r.getY(), r.getBottom());
    for (double db : { -12.0, -6.0, 0.0, 6.0, 12.0 })
        g.drawHorizontalLine ((int) yForDb (db), r.getX(), r.getRight());

    juce::Path path;
    for (int x = 0; x <= (int) r.getWidth(); x += 2)
    {
        const double f = fMin * std::pow (fMax / fMin, x / (double) r.getWidth());
        const float y = yForDb (juce::jlimit (-dbRange, dbRange, ChannelStrip::eqResponseDb (p, f, sr)));
        if (x == 0) path.startNewSubPath (r.getX(), y);
        else        path.lineTo (r.getX() + (float) x, y);
    }

    g.setColour (p.eqOn->isOn() ? Colours::accent : Colours::textDim);
    g.strokePath (path, juce::PathStrokeType (2.0f));
}

//==============================================================================
ChannelDetailComponent::ChannelDetailComponent (AppCore& c)
    : core (c),
      trim (c.midi, juce::Slider::RotaryHorizontalVerticalDrag),
      eqOn (c.midi, "EQ ON", Colours::on),
      compOn (c.midi, "COMP ON", Colours::on),
      lowGain (c.midi, juce::Slider::RotaryHorizontalVerticalDrag),  lowFreq (c.midi, juce::Slider::RotaryHorizontalVerticalDrag),
      lmGain (c.midi, juce::Slider::RotaryHorizontalVerticalDrag),   lmFreq (c.midi, juce::Slider::RotaryHorizontalVerticalDrag),
      lmQ (c.midi, juce::Slider::RotaryHorizontalVerticalDrag),
      hmGain (c.midi, juce::Slider::RotaryHorizontalVerticalDrag),   hmFreq (c.midi, juce::Slider::RotaryHorizontalVerticalDrag),
      hmQ (c.midi, juce::Slider::RotaryHorizontalVerticalDrag),
      highGain (c.midi, juce::Slider::RotaryHorizontalVerticalDrag), highFreq (c.midi, juce::Slider::RotaryHorizontalVerticalDrag),
      threshold (c.midi, juce::Slider::RotaryHorizontalVerticalDrag), ratio (c.midi, juce::Slider::RotaryHorizontalVerticalDrag),
      attack (c.midi, juce::Slider::RotaryHorizontalVerticalDrag),   release (c.midi, juce::Slider::RotaryHorizontalVerticalDrag),
      makeup (c.midi, juce::Slider::RotaryHorizontalVerticalDrag),
      curve (c)
{
    title.setFont (juce::FontOptions (15.0f, juce::Font::bold));
    addAndMakeVisible (title);
    addAndMakeVisible (eqOn);
    addAndMakeVisible (compOn);
    addAndMakeVisible (curve);
    grMeter.gainReductionMode = true;
    addAndMakeVisible (grMeter);

    addCaption ("Trim", trim);
    addCaption ("Low", lowGain);       addCaption ("Freq", lowFreq);
    addCaption ("Lo-Mid", lmGain);     addCaption ("Freq", lmFreq);   addCaption ("Q", lmQ);
    addCaption ("Hi-Mid", hmGain);     addCaption ("Freq", hmFreq);   addCaption ("Q", hmQ);
    addCaption ("High", highGain);     addCaption ("Freq", highFreq);
    addCaption ("Threshold", threshold); addCaption ("Ratio", ratio);
    addCaption ("Attack", attack);     addCaption ("Release", release); addCaption ("Gain", makeup);

    for (auto* s : { &trim, &lowGain, &lmGain, &hmGain, &highGain })
        setBipolar (*s);
    for (auto* s : { &lowGain, &lowFreq, &lmGain, &lmFreq, &lmQ, &hmGain, &hmFreq, &hmQ, &highGain, &highFreq })
        setGroupColour (*s, Colours::accent);
    for (auto* s : { &threshold, &ratio, &attack, &release, &makeup })
        setGroupColour (*s, Colours::bus);
    setGroupColour (trim, Colours::line);

    setChannel (0);
    startTimerHz (30);
}

void ChannelDetailComponent::addCaption (const juce::String& text, juce::Component& under)
{
    addAndMakeVisible (under);
    auto* l = captions.add (new juce::Label ({}, text));
    l->setJustificationType (juce::Justification::centred);
    l->setFont (juce::FontOptions (11.0f));
    l->setColour (juce::Label::textColourId, Colours::textDim);
    l->attachToComponent (&under, false);
    if (auto* s = dynamic_cast<juce::Slider*> (&under))
        s->setTextBoxStyle (juce::Slider::TextBoxBelow, false, 56, 14);
}

void ChannelDetailComponent::setChannel (int ch)
{
    channel = ch;
    const auto& p = core.engine.getChannelParams (ch);
    title.setText (juce::String (ch + 1) + "  " + core.engine.getChannelName (ch).toUpperCase() + fr ("   ·   EQ 4 bandes   ·   Compresseur"),
                   juce::dontSendNotification);

    trim.setParameter (p.trim);
    eqOn.setParameter (p.eqOn);       compOn.setParameter (p.compOn);
    lowGain.setParameter (p.lowGain); lowFreq.setParameter (p.lowFreq);
    lmGain.setParameter (p.lmGain);   lmFreq.setParameter (p.lmFreq);   lmQ.setParameter (p.lmQ);
    hmGain.setParameter (p.hmGain);   hmFreq.setParameter (p.hmFreq);   hmQ.setParameter (p.hmQ);
    highGain.setParameter (p.highGain); highFreq.setParameter (p.highFreq);
    threshold.setParameter (p.compThreshold); ratio.setParameter (p.compRatio);
    attack.setParameter (p.compAttack); release.setParameter (p.compRelease); makeup.setParameter (p.compGain);
    curve.setChannel (ch);
}

void ChannelDetailComponent::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (2.0f);
    g.setColour (Colours::panel);
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (Colours::border);
    g.drawRoundedRectangle (r, 6.0f, 1.0f);
    const bool mic = juce::isPositiveAndBelow (channel, core.profile.numInputs())
                     && core.profile.inputs[channel].name.startsWithIgnoreCase ("Mic");
    g.setColour (mic ? Colours::mic : Colours::line);
    g.fillRoundedRectangle (r.removeFromLeft (4.0f), 2.0f);
}

void ChannelDetailComponent::resized()
{
    auto r = getLocalBounds().reduced (10);
    auto header = r.removeFromTop (24);
    title.setBounds (header.removeFromLeft (360));
    r.removeFromTop (18);   // place pour les légendes

    const int knob = juce::jmin (58, r.getHeight());
    const int step = knob + 4;

    auto place = [&] (juce::Rectangle<int>& area, juce::Component& c) { c.setBounds (area.removeFromLeft (knob).withHeight (knob + 16)); area.removeFromLeft (4); };

    // Trim
    auto trimArea = r.removeFromLeft (step + 10);
    place (trimArea, trim);

    // EQ : 10 potards + courbe
    const int eqKnobsWidth = step * 10 + 3 * 8;
    const int curveWidth = juce::jlimit (160, 340, r.getWidth() - eqKnobsWidth - (step * 5 + 40));
    auto eqArea = r.removeFromLeft (eqKnobsWidth + curveWidth + 12);
    eqOn.setBounds (header.removeFromLeft (80).reduced (2));
    auto knobs = eqArea.removeFromLeft (eqKnobsWidth);
    for (auto* s : { &lowGain, &lowFreq })                  place (knobs, *s);
    knobs.removeFromLeft (8);
    for (auto* s : { &lmGain, &lmFreq, &lmQ })              place (knobs, *s);
    knobs.removeFromLeft (8);
    for (auto* s : { &hmGain, &hmFreq, &hmQ })              place (knobs, *s);
    knobs.removeFromLeft (8);
    for (auto* s : { &highGain, &highFreq })                place (knobs, *s);
    curve.setBounds (eqArea.withTrimmedLeft (12).withTop (eqArea.getY() - 18).withHeight (juce::jmin (eqArea.getHeight() + 18, 170)));

    // Compresseur
    r.removeFromLeft (16);
    header.removeFromLeft (juce::jmax (0, r.getX() - header.getX()));
    compOn.setBounds (header.removeFromLeft (90).reduced (2));
    for (auto* s : { &threshold, &ratio, &attack, &release, &makeup })
        place (r, *s);
    grMeter.setBounds (r.removeFromLeft (10).withHeight (knob + 16));
}

void ChannelDetailComponent::timerCallback()
{
    grMeter.setGainReductionDb (core.engine.getStrip (channel).getGainReductionDb());
}

//==============================================================================
MixerView::MixerView (AppCore& c)
    : core (c),
      masterFader (c.midi, juce::Slider::LinearVertical),
      masterMute (c.midi, "M", Colours::mute),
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

    masterLabel.setText ("MASTER", juce::dontSendNotification);
    masterLabel.setJustificationType (juce::Justification::centred);
    masterLabel.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    masterFader.setParameter (&core.engine.masterFader);
    masterMute.setParameter (&core.engine.masterMute);
    masterLabel.setColour (juce::Label::textColourId, juce::Colours::black.withAlpha (0.8f));
    setGroupColour (masterFader, Colours::master);
    for (auto* comp : std::initializer_list<juce::Component*> { &masterLabel, &masterFader, &masterMute, &masterMeterL, &masterMeterR, &detail })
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

void MixerView::paint (juce::Graphics& g)
{
    g.fillAll (Colours::background);
    auto m = getMasterArea().toFloat();
    g.setColour (Colours::panel);
    g.fillRoundedRectangle (m, 5.0f);
    auto band = m.removeFromTop (22.0f);
    g.setColour (Colours::master.withAlpha (0.85f));
    g.fillRoundedRectangle (band, 5.0f);
    g.fillRect (band.withTrimmedTop (12.0f));
}

juce::Rectangle<int> MixerView::getMasterArea() const
{
    return getLocalBounds().reduced (6).withTrimmedBottom (206).removeFromRight (110);
}

void MixerView::resized()
{
    auto r = getLocalBounds().reduced (6);
    detail.setBounds (r.removeFromBottom (200));
    r.removeFromBottom (6);

    auto master = r.removeFromRight (110).reduced (6);
    r.removeFromRight (6);
    masterLabel.setBounds (master.removeFromTop (22).translated (0, -6));
    masterMute.setBounds (master.removeFromBottom (22).reduced (20, 0));
    master.removeFromBottom (4);
    auto meters = master.removeFromRight (22).withTrimmedBottom (18);
    masterMeterL.setBounds (meters.removeFromLeft (10));
    meters.removeFromLeft (2);
    masterMeterR.setBounds (meters);
    masterFader.setBounds (master);

    viewport.setBounds (r);
    const int stripW = 64, busW = 68, gap = 12;
    const int totalW = stripW * strips.size() + gap + busW * busStrips.size();
    const int h = r.getHeight() - (totalW > r.getWidth() ? viewport.getScrollBarThickness() : 0);
    stripHolder.setSize (totalW, h);
    for (int i = 0; i < strips.size(); ++i)
        strips[i]->setBounds (i * stripW, 0, stripW, h);
    for (int b = 0; b < busStrips.size(); ++b)
        busStrips[b]->setBounds (stripW * strips.size() + gap + b * busW, 0, busW, h);
}

void MixerView::timerCallback()
{
    for (auto* s : strips)
        s->updateMeter();
    for (auto* b : busStrips)
        b->updateMeter();

    masterMeterL.pushPeak (core.engine.takeMasterPeak (0));
    masterMeterR.pushPeak (core.engine.takeMasterPeak (1));
}

} // namespace diligence
