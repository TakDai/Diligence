#include "Controls.h"

namespace diligence
{

DiligenceLookAndFeel::DiligenceLookAndFeel()
{
    setColour (juce::ResizableWindow::backgroundColourId, Colours::background);
    setColour (juce::Slider::thumbColourId, Colours::text);
    setColour (juce::Slider::trackColourId, Colours::accent);
    setColour (juce::Slider::rotarySliderFillColourId, Colours::accent);
    setColour (juce::Slider::rotarySliderOutlineColourId, Colours::raised);
    setColour (juce::Slider::backgroundColourId, Colours::background);
    setColour (juce::Slider::textBoxTextColourId, Colours::text);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::Label::textColourId, Colours::text);
    setColour (juce::TextButton::buttonColourId, Colours::raised);
    setColour (juce::TextButton::textColourOffId, Colours::textDim);
    setColour (juce::TextButton::textColourOnId, juce::Colours::black);
    setColour (juce::TabbedButtonBar::tabOutlineColourId, Colours::panel);
    setColour (juce::TabbedComponent::backgroundColourId, Colours::background);
    setColour (juce::TabbedComponent::outlineColourId, juce::Colours::transparentBlack);
    setColour (juce::ListBox::backgroundColourId, Colours::panel);
    setColour (juce::ComboBox::backgroundColourId, Colours::panelLight);
    setColour (juce::ComboBox::outlineColourId, Colours::border);
    setColour (juce::ComboBox::textColourId, Colours::text);
    setColour (juce::ComboBox::arrowColourId, Colours::textDim);
    setColour (juce::PopupMenu::backgroundColourId, Colours::panelLight);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, Colours::accent.withAlpha (0.35f));
    setColour (juce::PopupMenu::textColourId, Colours::text);
    setColour (juce::PopupMenu::headerTextColourId, Colours::textDim);
    setColour (juce::TooltipWindow::backgroundColourId, Colours::raised);
    setColour (juce::TooltipWindow::textColourId, Colours::text);
    setColour (juce::TooltipWindow::outlineColourId, Colours::border);
    setColour (juce::TextEditor::backgroundColourId, Colours::background);
    setColour (juce::TextEditor::textColourId, Colours::text);
    setColour (juce::TextEditor::highlightColourId, Colours::accent.withAlpha (0.4f));
    setColour (juce::TextEditor::outlineColourId, Colours::border);
    setColour (juce::ScrollBar::thumbColourId, Colours::raised);
}

void DiligenceLookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float minPos, float maxPos,
                                             juce::Slider::SliderStyle style, juce::Slider& s)
{
    if (style != juce::Slider::LinearVertical)
    {
        LookAndFeel_V4::drawLinearSlider (g, x, y, w, h, pos, minPos, maxPos, style, s);
        return;
    }

    const auto colour = s.findColour (juce::Slider::trackColourId);
    const float cx = (float) x + (float) w * 0.5f;

    // Rainure
    auto groove = juce::Rectangle<float> (cx - 2.5f, (float) y, 5.0f, (float) h);
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.fillRoundedRectangle (groove, 2.5f);

    // Partie active (sous le curseur)
    g.setColour (colour.withAlpha (0.85f));
    g.fillRoundedRectangle (groove.withTop (pos), 2.5f);

    // Capuchon de fader façon console
    const float capW = juce::jmin (34.0f, (float) w - 4.0f), capH = 22.0f;
    auto cap = juce::Rectangle<float> (cx - capW * 0.5f, pos - capH * 0.5f, capW, capH);
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.fillRoundedRectangle (cap.translated (0.0f, 2.0f), 3.0f);
    juce::ColourGradient grad (juce::Colour (0xffd9dde4), cap.getX(), cap.getY(), juce::Colour (0xff8d95a3), cap.getX(), cap.getBottom(), false);
    g.setGradientFill (grad);
    g.fillRoundedRectangle (cap, 3.0f);
    g.setColour (juce::Colour (0xff5c6372));
    for (float dy : { -5.0f, 5.0f })
        g.drawHorizontalLine ((int) (pos + dy), cap.getX() + 4.0f, cap.getRight() - 4.0f);
    g.setColour (colour);
    g.fillRect (cap.getX() + 3.0f, pos - 1.0f, capW - 6.0f, 2.0f);
}

void DiligenceLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                             float startAngle, float endAngle, juce::Slider& s)
{
    const auto bounds = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (3.0f);
    const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto centre = bounds.getCentre();
    const float lineW = juce::jmax (2.5f, radius * 0.16f);
    const float arcR = radius - lineW * 0.5f;
    const auto colour = s.findColour (juce::Slider::rotarySliderFillColourId);
    const bool bipolar = (bool) s.getProperties().getWithDefault ("bipolar", false);

    // Piste
    juce::Path track;
    track.addCentredArc (centre.x, centre.y, arcR, arcR, 0.0f, startAngle, endAngle, true);
    g.setColour (Colours::raised);
    g.strokePath (track, juce::PathStrokeType (lineW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // Valeur
    const float angle = startAngle + pos * (endAngle - startAngle);
    const float from = bipolar ? (startAngle + endAngle) * 0.5f : startAngle;
    if (std::abs (angle - from) > 0.01f)
    {
        juce::Path value;
        value.addCentredArc (centre.x, centre.y, arcR, arcR, 0.0f, juce::jmin (from, angle), juce::jmax (from, angle), true);
        g.setColour (s.isEnabled() ? colour : Colours::textDim);
        g.strokePath (value, juce::PathStrokeType (lineW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // Bouton central + index
    const float knobR = arcR - lineW * 1.2f;
    juce::ColourGradient grad (Colours::raised.brighter (0.25f), centre.x, centre.y - knobR, Colours::panel, centre.x, centre.y + knobR, false);
    g.setGradientFill (grad);
    g.fillEllipse (centre.x - knobR, centre.y - knobR, knobR * 2.0f, knobR * 2.0f);
    g.setColour (Colours::border);
    g.drawEllipse (centre.x - knobR, centre.y - knobR, knobR * 2.0f, knobR * 2.0f, 1.0f);

    const auto tip = centre.getPointOnCircumference (knobR * 0.8f, angle);
    const auto base = centre.getPointOnCircumference (knobR * 0.25f, angle);
    g.setColour (Colours::text);
    g.drawLine ({ base, tip }, 2.0f);
}

void DiligenceLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    const bool on = b.getToggleState();
    auto base = on ? b.findColour (juce::TextButton::buttonOnColourId) : Colours::raised;
    if (down)      base = base.darker (0.2f);
    else if (over) base = base.brighter (0.12f);

    g.setColour (base);
    g.fillRoundedRectangle (r, 4.0f);
    if (! on)
    {
        g.setColour (Colours::border);
        g.drawRoundedRectangle (r, 4.0f, 1.0f);
    }
}

void DiligenceLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool)
{
    g.setFont (getTextButtonFont (b, b.getHeight()));
    g.setColour (b.getToggleState() ? juce::Colour (0xff0b0d10) : (b.isEnabled() ? Colours::text.withAlpha (0.85f) : Colours::textDim.withAlpha (0.5f)));
    g.drawFittedText (b.getButtonText(), b.getLocalBounds().reduced (3, 0), juce::Justification::centred, 1, 0.7f);
}

juce::Font DiligenceLookAndFeel::getTextButtonFont (juce::TextButton&, int h)
{
    return juce::FontOptions (juce::jlimit (10.0f, 14.0f, (float) h * 0.52f), juce::Font::bold);
}

void DiligenceLookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box)
{
    auto r = juce::Rectangle<int> (0, 0, w, h).toFloat().reduced (0.5f);
    g.setColour (box.findColour (juce::ComboBox::backgroundColourId));
    g.fillRoundedRectangle (r, 4.0f);
    g.setColour (box.hasKeyboardFocus (false) ? Colours::accent : Colours::border);
    g.drawRoundedRectangle (r, 4.0f, 1.0f);

    juce::Path arrow;
    const float ax = (float) w - 14.0f, ay = (float) h * 0.5f;
    arrow.addTriangle (ax - 4.0f, ay - 2.0f, ax + 4.0f, ay - 2.0f, ax, ay + 3.0f);
    g.setColour (Colours::textDim);
    g.fillPath (arrow);
}

juce::Font DiligenceLookAndFeel::getComboBoxFont (juce::ComboBox&) { return juce::FontOptions (13.0f); }

juce::Label* DiligenceLookAndFeel::createSliderTextBox (juce::Slider& s)
{
    auto* l = LookAndFeel_V4::createSliderTextBox (s);
    l->setFont (juce::FontOptions (11.0f));
    l->setColour (juce::Label::textColourId, Colours::text.withAlpha (0.8f));
    l->setColour (juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    l->setColour (juce::Label::outlineColourId, juce::Colours::transparentBlack);
    return l;
}

void DiligenceLookAndFeel::drawScrollbar (juce::Graphics& g, juce::ScrollBar&, int x, int y, int w, int h, bool vertical,
                                          int thumbStart, int thumbSize, bool over, bool down)
{
    auto thumb = vertical ? juce::Rectangle<int> (x + 2, thumbStart, w - 4, thumbSize)
                          : juce::Rectangle<int> (thumbStart, y + 2, thumbSize, h - 4);
    g.setColour (Colours::raised.brighter (over || down ? 0.3f : 0.0f));
    g.fillRoundedRectangle (thumb.toFloat(), 3.0f);
}

//==============================================================================
void showParameterMenu (juce::Component& target, Parameter& p, MidiMapper& midi)
{
    juce::PopupMenu menu;
    menu.addSectionHeader (p.name);

    const auto existing = midi.describeMappingFor (p.id);
    menu.addItem (1, fr ("MIDI Learn (bougez un contrôle)"));
    menu.addItem (2, "Oublier le lien MIDI" + (existing.isNotEmpty() ? " [" + existing + "]" : juce::String()),
                  existing.isNotEmpty());
    menu.addSeparator();
    menu.addItem (3, fr ("Valeur par défaut"));

    juce::Component::SafePointer<juce::Component> safe (&target);
    auto* param = &p;
    auto* mapper = &midi;

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&target),
                        [safe, param, mapper] (int result)
                        {
                            if (result == 1)      mapper->startLearning (param->id);
                            else if (result == 2) mapper->removeMappingsFor (param->id);
                            else if (result == 3) param->reset();

                            if (safe != nullptr)
                                safe->repaint();
                        });
}

//==============================================================================
ParamSlider::ParamSlider (MidiMapper& m, juce::Slider::SliderStyle style) : midi (m)
{
    setSliderStyle (style);
    setTextBoxStyle (juce::Slider::TextBoxBelow, false, 64, 16);
    setDoubleClickReturnValue (false, 0.0);
    onValueChange = [this]
    {
        if (param != nullptr)
            param->setNormalised ((float) getValue());
    };
    startTimerHz (30);
}

void ParamSlider::setParameter (Parameter* p)
{
    param = p;
    setRange (0.0, 1.0, 0.0);
    if (p != nullptr)
    {
        setDoubleClickReturnValue (true, p->range.convertTo0to1 (p->defaultValue));
        setValue (p->getNormalised(), juce::dontSendNotification);
        setTooltip (p->name);
    }
    updateText();
    repaint();
}

juce::String ParamSlider::getTextFromValue (double v)
{
    if (param == nullptr)
        return {};

    const float real = param->range.convertFrom0to1 ((float) v);
    if (param->unit == "dB" && real <= -95.9f)
        return "-inf";
    if (param->unit == "Hz")
        return real >= 1000.0f ? juce::String (real / 1000.0f, 2) + "k" : juce::String (juce::roundToInt (real));
    if (param->id.endsWith (".pan"))
        return std::abs (real) < 0.01f ? "C" : (real < 0 ? "L" : "R") + juce::String (juce::roundToInt (std::abs (real) * 100.0f));
    if (param->unit == ":1")
        return juce::String (real, 1) + ":1";
    return juce::String (real, std::abs (real) >= 100.0f ? 0 : 1) + (param->unit.isNotEmpty() ? " " + param->unit : juce::String());
}

void ParamSlider::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu() && param != nullptr)
        showParameterMenu (*this, *param, midi);
    else
        juce::Slider::mouseDown (e);
}

void ParamSlider::paint (juce::Graphics& g)
{
    // Graduation de fader (dB) à gauche de la rainure
    if (param != nullptr && getSliderStyle() == juce::Slider::LinearVertical && param->unit == "dB" && getWidth() >= 40)
    {
        g.setFont (juce::FontOptions (9.0f));
        const float cx = (float) getWidth() * 0.5f;
        for (float db : { 6.0f, 0.0f, -6.0f, -12.0f, -24.0f, -48.0f, -96.0f })
        {
            if (db < param->range.start || db > param->range.end)
                continue;
            const float y = (float) getPositionOfValue (param->range.convertTo0to1 (db));
            g.setColour (juce::exactlyEqual (db, 0.0f) ? Colours::text.withAlpha (0.6f) : Colours::textDim.withAlpha (0.45f));
            g.drawHorizontalLine ((int) y, cx + 6.0f, cx + 11.0f);
            g.drawText (db <= -95.0f ? juce::String (juce::CharPointer_UTF8 ("\xe2\x88\x9e")) : juce::String ((int) db),
                        juce::Rectangle<float> (cx + 12.0f, y - 6.0f, 20.0f, 12.0f), juce::Justification::centredLeft, false);
        }
    }

    juce::Slider::paint (g);
    if (param != nullptr && midi.getLearningParamId() == param->id)
    {
        g.setColour (Colours::learn);
        g.drawRect (getLocalBounds(), 2);
    }
}

void ParamSlider::timerCallback()
{
    if (param == nullptr || isMouseButtonDown())
        return;

    const double n = param->getNormalised();
    if (std::abs (n - getValue()) > 1.0e-5)
        setValue (n, juce::dontSendNotification);

    if (midi.isLearning())
        repaint();
}

//==============================================================================
ParamButton::ParamButton (MidiMapper& m, const juce::String& label, juce::Colour onColour) : juce::TextButton (label), midi (m)
{
    setClickingTogglesState (false);
    setColour (juce::TextButton::buttonOnColourId, onColour);
    startTimerHz (20);
}

void ParamButton::setParameter (Parameter* p)
{
    param = p;
    setToggleState (p != nullptr && p->isOn(), juce::dontSendNotification);
    if (p != nullptr)
        setTooltip (p->name);
}

void ParamButton::clicked (const juce::ModifierKeys& mods)
{
    if (param != nullptr && ! mods.isPopupMenu())
    {
        param->toggle();
        setToggleState (param->isOn(), juce::dontSendNotification);
    }
}

void ParamButton::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu() && param != nullptr)
        showParameterMenu (*this, *param, midi);
    else
        juce::TextButton::mouseDown (e);
}

void ParamButton::paintOverChildren (juce::Graphics& g)
{
    if (param != nullptr && midi.getLearningParamId() == param->id)
    {
        g.setColour (Colours::learn);
        g.drawRect (getLocalBounds(), 2);
    }
}

void ParamButton::timerCallback()
{
    if (param != nullptr && getToggleState() != param->isOn())
        setToggleState (param->isOn(), juce::dontSendNotification);

    if (midi.isLearning())
        repaint();
}

//==============================================================================
void LevelMeter::pushPeak (float peak)
{
    const float db = juce::Decibels::gainToDecibels (peak, -60.0f);
    const float target = juce::jmap (db, -60.0f, 6.0f, 0.0f, 1.0f);

    level = target > level ? target : juce::jmax (0.0f, level - 0.025f);   // retombée ≈ 20 dB/s à 30 Hz

    if (level >= hold) { hold = level; holdFrames = 45; }
    else if (--holdFrames <= 0) hold = juce::jmax (0.0f, hold - 0.02f);

    if (peak >= 1.0f) clip = true;
    repaint();
}

void LevelMeter::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.fillRoundedRectangle (r, 2.0f);

    if (gainReductionMode)
    {
        g.setColour (Colours::solo);
        g.fillRoundedRectangle (r.withHeight (r.getHeight() * level), 2.0f);
        return;
    }

    // LED segmentées : vert jusqu'à -12 dB, jaune jusqu'à -3 dB, rouge au-delà
    const float segH = 3.0f, gap = 1.0f;
    const int numSegs = juce::jmax (1, (int) ((r.getHeight() - 4.0f) / (segH + gap)));
    const int lit = juce::roundToInt (level * (float) numSegs);
    const int holdSeg = juce::roundToInt (hold * (float) numSegs);

    for (int i = 0; i < numSegs; ++i)
    {
        const float frac = (float) i / (float) numSegs;
        const float db = juce::jmap (frac, 0.0f, 1.0f, -60.0f, 6.0f);
        const auto c = db > -3.0f ? Colours::mute : (db > -12.0f ? Colours::solo : Colours::on);
        const bool isOn = i < lit || i == holdSeg - 1;
        g.setColour (isOn ? c : c.withAlpha (0.08f));
        const float yy = r.getBottom() - 2.0f - (float) (i + 1) * (segH + gap) + gap;
        g.fillRect (r.getX() + 1.0f, yy, r.getWidth() - 2.0f, segH);
    }

    if (clip)
    {
        g.setColour (Colours::mute);
        g.fillRoundedRectangle (r.withHeight (4.0f), 1.0f);
    }
}

} // namespace diligence
