#include "Controls.h"

namespace diligence
{

void paintTexture (juce::Graphics& g, juce::Rectangle<int> area, juce::Colour base)
{
    // petite tuile de « métal brossé » générée une fois, répétée
    static juce::Image tile = []
    {
        juce::Image img (juce::Image::ARGB, 96, 96, true);
        juce::Graphics tg (img);
        juce::Random rng (1234);
        for (int y = 0; y < 96; ++y)
        {
            tg.setColour (juce::Colours::white.withAlpha (rng.nextFloat() * 0.035f));
            tg.drawHorizontalLine (y, 0.0f, 96.0f);
        }
        for (int i = 0; i < 900; ++i)
        {
            tg.setColour ((rng.nextBool() ? juce::Colours::white : juce::Colours::black).withAlpha (0.05f));
            tg.fillRect (rng.nextInt (96), rng.nextInt (96), 1, 1);
        }
        return img;
    }();

    g.setColour (base);
    g.fillRect (area);
    g.setTiledImageFill (tile, 0, 0, 1.0f);
    g.fillRect (area);
}

void paintSectionFrame (juce::Graphics& g, juce::Rectangle<int> area, const juce::String& title)
{
    paintTexture (g, area, Colours::panel);
    g.setColour (Colours::accent.withAlpha (0.75f));
    g.drawRect (area, 1);
    if (title.isNotEmpty())
    {
        g.setColour (Colours::text);
        g.setFont (juce::FontOptions (14.0f, juce::Font::bold));
        g.drawText (title, area.reduced (8, 4).withHeight (18), juce::Justification::topLeft);
    }
}

DiligenceLookAndFeel::DiligenceLookAndFeel()
{
    setColour (juce::ResizableWindow::backgroundColourId, Colours::background);
    setColour (juce::Slider::thumbColourId, Colours::text);
    setColour (juce::Slider::trackColourId, Colours::accent);
    setColour (juce::Slider::rotarySliderFillColourId, Colours::lcd);
    setColour (juce::Slider::rotarySliderOutlineColourId, Colours::raised);
    setColour (juce::Slider::backgroundColourId, Colours::background);
    setColour (juce::Slider::textBoxTextColourId, Colours::lcd);
    setColour (juce::Slider::textBoxOutlineColourId, Colours::border);
    setColour (juce::Slider::textBoxBackgroundColourId, Colours::lcdBack);
    setColour (juce::Label::textColourId, Colours::text);
    setColour (juce::TextButton::buttonColourId, Colours::raised);
    setColour (juce::TextButton::textColourOffId, juce::Colours::black);
    setColour (juce::TextButton::textColourOnId, juce::Colours::black);
    setColour (juce::TabbedButtonBar::tabOutlineColourId, Colours::panel);
    setColour (juce::TabbedComponent::backgroundColourId, Colours::background);
    setColour (juce::TabbedComponent::outlineColourId, juce::Colours::transparentBlack);
    setColour (juce::ListBox::backgroundColourId, Colours::panel);
    setColour (juce::ComboBox::backgroundColourId, Colours::lcdBack);
    setColour (juce::ComboBox::outlineColourId, Colours::border);
    setColour (juce::ComboBox::textColourId, Colours::text);
    setColour (juce::ComboBox::arrowColourId, Colours::textDim);
    setColour (juce::PopupMenu::backgroundColourId, Colours::panelLight);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, Colours::accent.withAlpha (0.45f));
    setColour (juce::PopupMenu::textColourId, Colours::text);
    setColour (juce::PopupMenu::headerTextColourId, Colours::lcd);
    setColour (juce::TooltipWindow::backgroundColourId, Colours::lcdBack);
    setColour (juce::TooltipWindow::textColourId, Colours::text);
    setColour (juce::TooltipWindow::outlineColourId, Colours::border);
    setColour (juce::TextEditor::backgroundColourId, Colours::lcdBack);
    setColour (juce::TextEditor::textColourId, Colours::lcd);
    setColour (juce::TextEditor::highlightColourId, Colours::accent.withAlpha (0.4f));
    setColour (juce::TextEditor::outlineColourId, Colours::border);
    setColour (juce::TextEditor::focusedOutlineColourId, Colours::accent);
    setColour (juce::ScrollBar::thumbColourId, Colours::raised);
    setColour (juce::AlertWindow::backgroundColourId, Colours::panelLight);
    setColour (juce::AlertWindow::textColourId, Colours::text);
}

void DiligenceLookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float minPos, float maxPos,
                                             juce::Slider::SliderStyle style, juce::Slider& s)
{
    if (style == juce::Slider::LinearHorizontal && (bool) s.getProperties()["hfader"])
    {
        // fader horizontal (volume d'un groupe) : fente noire, graduations, capuchon orange
        const float cy = (float) y + (float) h * 0.5f;
        g.setColour (juce::Colours::black);
        g.fillRect ((float) x, cy - 2.0f, (float) w, 4.0f);
        g.setColour (Colours::border);
        g.drawRect (juce::Rectangle<float> ((float) x - 1.0f, cy - 3.0f, (float) w + 2.0f, 6.0f), 1.0f);
        g.setColour (Colours::textDim.withAlpha (0.35f));
        for (int i = 0; i <= 10; ++i)
            g.drawVerticalLine ((int) ((float) x + (float) (w - 1) * (float) i / 10.0f), cy + 5.0f, cy + 9.0f);
        auto cap = juce::Rectangle<float> (pos - 7.0f, cy - 10.0f, 14.0f, 20.0f);
        juce::ColourGradient grad (Colours::bus.brighter (0.2f), cap.getX(), cap.getY(), Colours::bus.darker (0.5f), cap.getRight(), cap.getY(), false);
        g.setGradientFill (grad);
        g.fillRect (cap);
        g.setColour (juce::Colours::black);
        g.drawRect (cap, 1.0f);
        g.fillRect (pos - 0.75f, cap.getY() + 2.0f, 1.5f, cap.getHeight() - 4.0f);
        return;
    }
    if (style == juce::Slider::LinearHorizontal)
    {
        // pan façon console : filet fin, graduations L / C / R, point bleu
        const float cy = (float) y + (float) h * 0.5f;
        g.setColour (juce::Colours::black);
        g.fillRect ((float) x, cy - 1.5f, (float) w, 3.0f);
        g.setColour (Colours::textDim.withAlpha (0.6f));
        for (float f : { 0.0f, 0.5f, 1.0f })
            g.drawVerticalLine ((int) ((float) x + f * (float) (w - 1)), cy - 5.0f, cy - 2.0f);
        g.setColour (Colours::accent);
        g.fillEllipse (pos - 4.5f, cy - 4.5f, 9.0f, 9.0f);
        g.setColour (juce::Colours::white.withAlpha (0.6f));
        g.fillEllipse (pos - 1.5f, cy - 2.5f, 3.0f, 3.0f);
        return;
    }
    if (style != juce::Slider::LinearVertical)
    {
        LookAndFeel_V4::drawLinearSlider (g, x, y, w, h, pos, minPos, maxPos, style, s);
        return;
    }

    const float cx = (float) x + (float) w * 0.5f;

    // fente du fader
    auto slot = juce::Rectangle<float> (cx - 2.0f, (float) y, 4.0f, (float) h);
    g.setColour (juce::Colours::black);
    g.fillRect (slot);
    g.setColour (Colours::border);
    g.drawRect (slot.expanded (1.0f), 1.0f);

    // graduations de part et d'autre
    g.setColour (Colours::textDim.withAlpha (0.35f));
    for (int i = 0; i <= 10; ++i)
    {
        const float yy = (float) y + (float) h * (float) i / 10.0f;
        g.drawHorizontalLine ((int) yy, cx - 10.0f, cx - 5.0f);
    }

    // capuchon (blanc, ou couleur demandée : rouge pour le Master)
    const auto capProp = s.getProperties()["cap"];
    const auto capColour = capProp.isVoid() ? juce::Colour (0xffe9e9e9) : juce::Colour ((juce::uint32) (juce::int64) capProp);
    const float capW = juce::jmin (18.0f, (float) w - 2.0f), capH = 26.0f;
    auto cap = juce::Rectangle<float> (cx - capW * 0.5f, pos - capH * 0.5f, capW, capH);
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.fillRect (cap.translated (1.5f, 2.0f));
    juce::ColourGradient grad (capColour.brighter (0.15f), cap.getX(), cap.getY(), capColour.darker (0.55f), cap.getX(), cap.getBottom(), false);
    grad.addColour (0.48, capColour.darker (0.25f));
    grad.addColour (0.52, capColour.darker (0.7f));
    g.setGradientFill (grad);
    g.fillRect (cap);
    g.setColour (juce::Colours::black.withAlpha (0.8f));
    g.drawRect (cap, 1.0f);
    g.setColour (juce::Colours::black);
    g.fillRect (cap.getX() + 2.0f, pos - 0.75f, capW - 4.0f, 1.5f);
}

void DiligenceLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                             float startAngle, float endAngle, juce::Slider& s)
{
    const auto bounds = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (2.0f);
    const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto centre = bounds.getCentre();
    const auto colour = s.isEnabled() ? s.findColour (juce::Slider::rotarySliderFillColourId) : Colours::textDim;
    const bool bipolar = (bool) s.getProperties().getWithDefault ("bipolar", false);
    const float angle = startAngle + pos * (endAngle - startAngle);

    // arc de valeur discret autour du bouton
    const float arcR = radius - 1.5f;
    juce::Path track;
    track.addCentredArc (centre.x, centre.y, arcR, arcR, 0.0f, startAngle, endAngle, true);
    g.setColour (juce::Colours::black);
    g.strokePath (track, juce::PathStrokeType (2.5f));
    const float from = bipolar ? (startAngle + endAngle) * 0.5f : startAngle;
    if (std::abs (angle - from) > 0.01f)
    {
        juce::Path value;
        value.addCentredArc (centre.x, centre.y, arcR, arcR, 0.0f, juce::jmin (from, angle), juce::jmax (from, angle), true);
        g.setColour (colour.withAlpha (0.8f));
        g.strokePath (value, juce::PathStrokeType (2.5f));
    }

    // corps du bouton (noir mat) + index orange
    const float knobR = radius - 4.5f;
    juce::ColourGradient grad (juce::Colour (0xff4a4a4a), centre.x, centre.y - knobR, juce::Colour (0xff0d0d0d), centre.x, centre.y + knobR, false);
    g.setGradientFill (grad);
    g.fillEllipse (centre.x - knobR, centre.y - knobR, knobR * 2.0f, knobR * 2.0f);
    g.setColour (juce::Colours::black);
    g.drawEllipse (centre.x - knobR, centre.y - knobR, knobR * 2.0f, knobR * 2.0f, 1.0f);

    const auto tip = centre.getPointOnCircumference (knobR * 0.9f, angle);
    const auto base = centre.getPointOnCircumference (knobR * 0.2f, angle);
    g.setColour (colour);
    g.drawLine ({ base, tip }, 2.5f);
}

void DiligenceLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat();
    const bool on = b.getToggleState();

    if (b.getProperties().getWithDefault ("sidenav", false))
    {
        // menu latéral : ligne pleine largeur, barre d'accent à gauche quand actif
        g.setColour (on ? Colours::panelLight : (over ? Colours::panelLight.withAlpha (0.5f) : juce::Colours::transparentBlack));
        g.fillRect (r);
        if (on)
        {
            g.setColour (Colours::accent);
            g.fillRect (r.removeFromLeft (3.0f));
        }
        return;
    }

    if (b.getProperties().contains ("winbtn"))
    {
        const bool closeBtn = (int) b.getProperties()["winbtn"] == 2;
        if (over || down)
        {
            g.setColour (closeBtn ? juce::Colour (0xffc42b1c) : juce::Colours::white.withAlpha (down ? 0.2f : 0.12f));
            g.fillRect (r);
        }
        return;
    }
    if (b.getProperties().getWithDefault ("nav", false))
    {
        // onglet trapézoïdal façon console : actif = noir, inactifs = gris
        juce::Path tab;
        const float slant = r.getHeight() * 0.45f;
        tab.startNewSubPath (r.getX(), r.getBottom());
        tab.lineTo (r.getX() + slant, r.getY() + 2.0f);
        tab.lineTo (r.getRight() - slant, r.getY() + 2.0f);
        tab.lineTo (r.getRight(), r.getBottom());
        tab.closeSubPath();
        juce::ColourGradient grad (on ? juce::Colour (0xff1a1a1a) : juce::Colour (0xff5a5a5a).brighter (over ? 0.15f : 0.0f), 0.0f, r.getY(),
                                   on ? juce::Colour (0xff0e0e0e) : juce::Colour (0xff2e2e2e), 0.0f, r.getBottom(), false);
        g.setGradientFill (grad);
        g.fillPath (tab);
        g.setColour (on ? Colours::textDim.withAlpha (0.6f) : juce::Colours::black);
        g.strokePath (tab, juce::PathStrokeType (1.0f));
        return;
    }

    // bouton rectangulaire gris clair façon console ; allumé = couleur de l'état
    auto base = on ? b.findColour (juce::TextButton::buttonOnColourId) : juce::Colour (0xff9b9b9b);
    if (! b.isEnabled()) base = base.withMultipliedBrightness (0.5f);
    if (down)            base = base.darker (0.25f);
    else if (over)       base = base.brighter (0.12f);

    juce::ColourGradient grad (base.brighter (0.25f), 0.0f, r.getY(), base.darker (0.35f), 0.0f, r.getBottom(), false);
    g.setGradientFill (grad);
    g.fillRect (r);
    g.setColour (juce::Colours::black.withAlpha (0.85f));
    g.drawRect (r, 1.0f);
    g.setColour (juce::Colours::white.withAlpha (on ? 0.5f : 0.3f));
    g.drawHorizontalLine (1, r.getX() + 1.0f, r.getRight() - 1.0f);
    if (on)
    {
        g.setColour (base.withAlpha (0.35f));
        g.drawRect (r.expanded (1.0f), 1.0f);   // halo
    }
}

void DiligenceLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool)
{
    if (b.getProperties().getWithDefault ("sidenav", false))
    {
        g.setColour (b.getToggleState() ? Colours::text : Colours::textDim);
        g.setFont (juce::FontOptions (13.5f, b.getToggleState() ? juce::Font::bold : juce::Font::plain));
        g.drawText (b.getButtonText(), b.getLocalBounds().withTrimmedLeft (18), juce::Justification::centredLeft);
        return;
    }
    if (b.getProperties().contains ("winbtn"))
    {
        g.setColour (Colours::text);
        g.setFont (juce::FontOptions (14.0f));
        g.drawText (b.getButtonText(), b.getLocalBounds(), juce::Justification::centred);
        return;
    }
    if (b.getProperties().getWithDefault ("nav", false))
    {
        g.setColour (b.getToggleState() ? juce::Colours::white : juce::Colour (0xffbdbdbd));
        g.setFont (juce::FontOptions (14.0f, juce::Font::bold));
        g.drawText (b.getButtonText(), b.getLocalBounds().withTrimmedTop (3), juce::Justification::centred);
        return;
    }
    g.setFont (getTextButtonFont (b, b.getHeight()));
    g.setColour (b.isEnabled() ? juce::Colour (0xff0b0b0b) : juce::Colour (0xff3a3a3a));
    g.drawFittedText (b.getButtonText(), b.getLocalBounds().reduced (2, 0), juce::Justification::centred, 1, 0.7f);
}

juce::Font DiligenceLookAndFeel::getTextButtonFont (juce::TextButton&, int h)
{
    return juce::FontOptions (juce::jlimit (9.5f, 13.0f, (float) h * 0.6f), juce::Font::bold);
}

void DiligenceLookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box)
{
    auto r = juce::Rectangle<int> (0, 0, w, h).toFloat();
    g.setColour (box.findColour (juce::ComboBox::backgroundColourId));
    g.fillRect (r);
    g.setColour (box.hasKeyboardFocus (false) ? Colours::accent : Colours::border);
    g.drawRect (r, 1.0f);

    juce::Path arrow;
    const float ax = (float) w - 12.0f, ay = (float) h * 0.5f;
    arrow.addTriangle (ax - 4.0f, ay - 2.0f, ax + 4.0f, ay - 2.0f, ax, ay + 3.0f);
    g.setColour (Colours::lcd);
    g.fillPath (arrow);
}

juce::Font DiligenceLookAndFeel::getComboBoxFont (juce::ComboBox&) { return juce::FontOptions (13.0f); }

juce::Label* DiligenceLookAndFeel::createSliderTextBox (juce::Slider& s)
{
    // valeur dans un afficheur noir, chiffres orange
    auto* l = LookAndFeel_V4::createSliderTextBox (s);
    l->setFont (juce::FontOptions (11.5f, juce::Font::bold));
    l->setJustificationType (juce::Justification::centredRight);
    l->setColour (juce::Label::textColourId, Colours::lcd);
    l->setColour (juce::Label::backgroundColourId, Colours::lcdBack);
    l->setColour (juce::Label::outlineColourId, Colours::border);
    l->setColour (juce::TextEditor::textColourId, Colours::lcd);
    l->setColour (juce::TextEditor::backgroundColourId, Colours::lcdBack);
    l->setBorderSize ({ 1, 3, 1, 4 });
    return l;
}

juce::Slider::SliderLayout DiligenceLookAndFeel::getSliderLayout (juce::Slider& s)
{
    auto layout = LookAndFeel_V4::getSliderLayout (s);
    if (s.getTextBoxPosition() == juce::Slider::TextBoxRight && s.isRotary())
    {
        // potard à gauche, afficheur en bas à droite (la légende se place au-dessus)
        const int tbw = s.getTextBoxWidth(), tbh = juce::jmin (18, s.getHeight());
        layout.textBoxBounds = { s.getWidth() - tbw, s.getHeight() - tbh, tbw, tbh };
        layout.sliderBounds = { 0, juce::jmax (0, s.getHeight() - 30), juce::jmin (30, s.getWidth() - tbw - 2), juce::jmin (30, s.getHeight()) };
    }
    return layout;
}

void DiligenceLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool over, bool)
{
    auto r = b.getLocalBounds();
    auto box = r.removeFromLeft (r.getHeight()).reduced (5).toFloat();
    g.setColour (Colours::lcdBack);
    g.fillRect (box);
    g.setColour (over ? Colours::accent : Colours::border);
    g.drawRect (box, 1.0f);
    if (b.getToggleState())
    {
        g.setColour (b.findColour (juce::ToggleButton::tickColourId));
        g.fillRect (box.reduced (3.0f));
    }
    g.setColour (b.findColour (juce::ToggleButton::textColourId));
    g.setFont (juce::FontOptions (13.0f));
    g.drawText (b.getButtonText(), r.withTrimmedLeft (4), juce::Justification::centredLeft);
}

void DiligenceLookAndFeel::drawPopupMenuBackground (juce::Graphics& g, int w, int h)
{
    g.fillAll (Colours::panelLight);
    g.setColour (Colours::border);
    g.drawRect (0, 0, w, h);
}

void DiligenceLookAndFeel::drawScrollbar (juce::Graphics& g, juce::ScrollBar&, int x, int y, int w, int h, bool vertical,
                                          int thumbStart, int thumbSize, bool over, bool down)
{
    g.setColour (juce::Colours::black.withAlpha (0.4f));
    g.fillRect (x, y, w, h);
    auto thumb = vertical ? juce::Rectangle<int> (x + 2, thumbStart, w - 4, thumbSize)
                          : juce::Rectangle<int> (thumbStart, y + 2, thumbSize, h - 4);
    g.setColour (juce::Colour (0xff6a6a6a).brighter (over || down ? 0.3f : 0.0f));
    g.fillRect (thumb);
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
    if (param->unit == "dB" && param->range.start <= -90.0f && std::abs (real) >= 9.95f)
        return juce::String (juce::roundToInt (real)) + " dB";   // faders : « -12 dB » tient dans l'afficheur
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
    if (param != nullptr && getSliderStyle() == juce::Slider::LinearVertical && param->unit == "dB" && getWidth() >= 80)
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
    g.setColour (juce::Colours::black);
    g.fillRect (r);

    if (gainReductionMode)
    {
        g.setColour (Colours::solo);
        g.fillRect (r.withHeight (r.getHeight() * level));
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
        g.fillRect (r.withHeight (4.0f));
    }
}

} // namespace diligence
