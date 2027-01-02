#include "Controls.h"
#include "Modules.h"
#include "../Core/AppInfo.h"
#include "DiligenceFonts.h"

namespace diligence
{

namespace Colours
{
    void applyTheme (bool light)
    {
        if (light)
        {
            background   = juce::Colour (0xfffaf5ff);   // lavande très pâle
            panel        = juce::Colour (0xffffffff);   // cartes blanches
            panelLight   = juce::Colour (0xfff5eeff);   // surfaces lavande clair
            raised       = juce::Colour (0xffede3fa);   // contrôles surélevés
            bloc         = juce::Colour (0xffffe6d4);   // survol pêche pastel
            border       = juce::Colour (0xffddd0ef);   // filets lavande doux
            dashedBorder = juce::Colour (0xff9d86c2);   // pointillés violet doux
            text         = juce::Colour (0xff221830);   // encre prune foncé
            textDim      = juce::Colour (0xff65567c);   // violet grisé lisible
            lcd          = juce::Colour (0xffc45d28);   // orange soutenu (contraste jour)
            lcdBack      = juce::Colour (0xfff4ecfa);
            accent       = juce::Colour (0xffffb98a);   // orange pastel
            accentInk    = juce::Colour (0xff8a56d6);   // violet soutenu (focus jour)
            mute         = juce::Colour (0xffd6455d);
            solo         = juce::Colour (0xffc77d14);
            on           = juce::Colour (0xff1f9460);
            learn        = juce::Colour (0xff8a56d6);
            mic          = juce::Colour (0xffd97642);
            line         = juce::Colour (0xff7e4cc9);
            bus          = juce::Colour (0xffc77d14);
            ext          = juce::Colour (0xff6f4ec2);
            master       = juce::Colour (0xffd6455d);
            output       = juce::Colour (0xff1f9460);
        }
        else
        {
            background   = juce::Colour (0xff181322);   // nuit prune / violet profond
            panel        = juce::Colour (0xff120e1a);   // cartes / panneaux
            panelLight   = juce::Colour (0xff1c1628);   // sous-surfaces
            raised       = juce::Colour (0xff261f36);   // contrôles surélevés
            bloc         = juce::Colour (0xff342647);   // survol lavande sombre
            border       = juce::Colour (0xff3a2f50);   // filets violets subtils
            dashedBorder = juce::Colour (0xff8b7ca8);   // pointillés pastel lavande
            text         = juce::Colour (0xfff7f4fb);   // texte principal
            textDim      = juce::Colour (0xffb4a9c9);   // texte discret
            lcd          = juce::Colour (0xffffc499);   // pêche / orange pastel
            lcdBack      = juce::Colour (0xff0c0913);
            accent       = juce::Colour (0xffffb98a);   // orange pastel lumineux
            accentInk    = juce::Colour (0xffc9a6ff);   // violet pastel lavande
            mute         = juce::Colour (0xffff8fa3);   // rose-corail pastel
            solo         = juce::Colour (0xffffd27d);   // abricot pastel
            on           = juce::Colour (0xff7be0b0);   // menthe pastel
            learn        = juce::Colour (0xffd4a5ff);   // violet pastel vif
            mic          = juce::Colour (0xffffb98a);   // orange pastel
            line         = juce::Colour (0xffc9a6ff);   // violet pastel
            bus          = juce::Colour (0xffffd27d);   // abricot pastel
            ext          = juce::Colour (0xffb89eff);   // lavande pastel
            master       = juce::Colour (0xffff9aa2);   // pêche-rosé pastel
            output       = juce::Colour (0xff7be0b0);   // menthe pastel
        }
    }
}

void paintTexture (juce::Graphics& g, juce::Rectangle<int> area, juce::Colour base)
{
    g.setColour (base);
    g.fillRect (area);
}

void paintSectionFrame (juce::Graphics& g, juce::Rectangle<int> area, const juce::String& title)
{
    const auto r = area.toFloat().reduced (1.0f);
    g.setColour (Colours::panel);
    g.fillRoundedRectangle (r, 12.0f);

    // Bordure pointillée pastel lavande
    juce::Path borderPath;
    borderPath.addRoundedRectangle (r, 12.0f);
    const float dashes[2] = { 5.0f, 3.5f };
    juce::Path dashed;
    juce::PathStrokeType (1.5f).createDashedStroke (dashed, borderPath, dashes, 2);
    g.setColour (Colours::dashedBorder.withAlpha (0.5f));
    g.fillPath (dashed);

    if (title.isNotEmpty())
    {
        auto titleArea = area.reduced (14, 8).withHeight (20);
        g.setColour (Colours::text);
        g.setFont (juce::FontOptions (14.5f, juce::Font::bold));
        g.drawText (title, titleArea, juce::Justification::topLeft);

        // Filet signature dégradé orange pastel → violet pastel sous le titre
        const float barX = (float) titleArea.getX(), barY = (float) titleArea.getBottom() + 1.0f, barW = 44.0f;
        juce::ColourGradient grad (Colours::accent, barX, barY, Colours::accentInk, barX + barW, barY, false);
        g.setGradientFill (grad);
        g.fillRoundedRectangle (barX, barY, barW, 3.5f, 1.75f);
    }
}

void drawDiligenceLogo (juce::Graphics& g, juce::Rectangle<float> bounds, juce::Colour strokeColour, juce::Colour accentColour)
{
    const float side = juce::jmin (bounds.getWidth(), bounds.getHeight());
    const auto sq = bounds.withSizeKeepingCentre (side, side);
    const float s = side / 58.0f;
    auto pt = [&] (float x, float y) -> juce::Point<float> { return { sq.getX() + (x - 3.0f) * s, sq.getY() + (y - 3.0f) * s }; };

    // Carré arrondi extérieur
    g.setColour (strokeColour);
    g.drawRoundedRectangle (sq.reduced (3.0f * s), 7.5f * s, juce::jmax (1.4f, 3.6f * s));

    // 3 rails verticaux de faders (x = 19, 32, 45 ; y = 16..48)
    const float xs[3] = { 19.0f, 32.0f, 45.0f };
    const float capY[3] = { 27.0f, 18.0f, 34.0f };
    const float trackW = juce::jmax (1.2f, 2.8f * s);
    for (int i = 0; i < 3; ++i)
    {
        g.setColour (strokeColour.withAlpha (0.85f));
        g.drawLine ({ pt (xs[i], 16.0f), pt (xs[i], 48.0f) }, trackW);
    }

    // 3 capuchons horizontaux corail (w = 11, h = 6.5)
    g.setColour (accentColour);
    for (int i = 0; i < 3; ++i)
    {
        const auto tl = pt (xs[i] - 5.5f, capY[i]);
        g.fillRoundedRectangle (tl.x, tl.y, 11.0f * s, 6.5f * s, 1.8f * s);
    }
}

DiligenceLookAndFeel::DiligenceLookAndFeel()
{
    Colours::applyTheme (UiPrefs::isLightTheme());
    regularTypeface = juce::Typeface::createSystemTypefaceFor (DiligenceFonts::glacialindifference400_ttf,
                                                               DiligenceFonts::glacialindifference400_ttfSize);
    boldTypeface    = juce::Typeface::createSystemTypefaceFor (DiligenceFonts::glacialindifference700_ttf,
                                                               DiligenceFonts::glacialindifference700_ttfSize);
    if (regularTypeface != nullptr)
        setDefaultSansSerifTypeface (regularTypeface);
    refreshColours();
}

juce::Typeface::Ptr DiligenceLookAndFeel::getTypefaceForFont (const juce::Font& f)
{
    if (f.isBold() && boldTypeface != nullptr)
        return boldTypeface;
    if (regularTypeface != nullptr)
        return regularTypeface;
    return LookAndFeel_V4::getTypefaceForFont (f);
}

void DiligenceLookAndFeel::refreshColours()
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
    setColour (juce::TextButton::textColourOffId, Colours::text);
    setColour (juce::TextButton::textColourOnId, juce::Colour (0xff0e0e10));
    setColour (juce::ToggleButton::textColourId, Colours::text);
    setColour (juce::ToggleButton::tickColourId, Colours::accent);
    setColour (juce::TabbedButtonBar::tabOutlineColourId, Colours::panel);
    setColour (juce::TabbedComponent::backgroundColourId, Colours::background);
    setColour (juce::TabbedComponent::outlineColourId, juce::Colours::transparentBlack);
    setColour (juce::ListBox::backgroundColourId, Colours::panel);
    setColour (juce::ComboBox::backgroundColourId, Colours::lcdBack);
    setColour (juce::ComboBox::outlineColourId, Colours::border);
    setColour (juce::ComboBox::textColourId, Colours::text);
    setColour (juce::ComboBox::arrowColourId, Colours::accent);
    setColour (juce::PopupMenu::backgroundColourId, Colours::panelLight);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, Colours::bloc);
    setColour (juce::PopupMenu::textColourId, Colours::text);
    setColour (juce::PopupMenu::highlightedTextColourId, Colours::text);
    setColour (juce::PopupMenu::headerTextColourId, Colours::lcd);
    setColour (juce::TooltipWindow::backgroundColourId, Colours::panel);
    setColour (juce::TooltipWindow::textColourId, Colours::text);
    setColour (juce::TooltipWindow::outlineColourId, Colours::dashedBorder);
    setColour (juce::TextEditor::backgroundColourId, Colours::lcdBack);
    setColour (juce::TextEditor::textColourId, Colours::text);
    setColour (juce::TextEditor::highlightColourId, Colours::accent.withAlpha (0.35f));
    setColour (juce::TextEditor::outlineColourId, Colours::border);
    setColour (juce::TextEditor::focusedOutlineColourId, Colours::accentInk);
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
        juce::ColourGradient grad (Colours::bus.brighter (0.15f), cap.getX(), cap.getY(), Colours::bus.darker (0.4f), cap.getRight(), cap.getY(), false);
        g.setGradientFill (grad);
        g.fillRoundedRectangle (cap, 3.0f);
        g.setColour (juce::Colours::black.withAlpha (0.8f));
        g.drawRoundedRectangle (cap, 3.0f, 1.0f);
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
    g.fillRoundedRectangle (slot, 2.0f);
    g.setColour (Colours::border);
    g.drawRoundedRectangle (slot.expanded (1.0f), 3.0f, 1.0f);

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
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.fillRoundedRectangle (cap.translated (0.0f, 2.0f), 3.0f);
    juce::ColourGradient grad (capColour.brighter (0.1f), cap.getX(), cap.getY(), capColour.darker (0.45f), cap.getX(), cap.getBottom(), false);
    grad.addColour (0.48, capColour.darker (0.15f));
    grad.addColour (0.52, capColour.darker (0.55f));
    g.setGradientFill (grad);
    g.fillRoundedRectangle (cap, 3.0f);
    g.setColour (juce::Colours::black.withAlpha (0.7f));
    g.drawRoundedRectangle (cap, 3.0f, 1.0f);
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
        if (on && ! b.getProperties().getWithDefault ("slideIndicator", false))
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
        // onglet plat : actif = surface du panneau + filet orange en bas ; survol = léger éclaircissement
        auto t = r.reduced (2.0f, 0.0f).withTrimmedTop (3.0f);
        if (on || over)
        {
            g.setColour (on ? Colours::panelLight : Colours::panelLight.withAlpha (0.5f));
            g.fillRoundedRectangle (t.withTrimmedBottom (-4.0f), 5.0f);   // coins arrondis en haut seulement (le bas déborde)
        }
        if (on && ! b.getProperties().getWithDefault ("slideIndicator", false))
        {
            g.setColour (Colours::lcd);
            g.fillRoundedRectangle (t.removeFromBottom (2.5f).reduced (10.0f, 0.0f), 1.25f);
        }
        return;
    }

    // bouton Seeworld : pilule / coins arrondis, bordure pointillée au repos → pleine + bloc corail au survol
    const auto onColour = b.findColour (juce::TextButton::buttonOnColourId);
    const auto offColour = b.isColourSpecified (juce::TextButton::buttonColourId)
                         ? b.findColour (juce::TextButton::buttonColourId) : Colours::raised;
    auto base = on ? onColour : (over ? Colours::bloc : offColour);
    if (! b.isEnabled()) base = base.withMultipliedBrightness (0.65f).withMultipliedSaturation (0.5f);
    if (down)            base = base.darker (0.16f);
    else if (over && on) base = base.brighter (0.08f);

    const auto rr = r.reduced (0.75f);
    const float radius = rr.getHeight() >= 24.0f ? juce::jmin (11.0f, rr.getHeight() * 0.45f)
                                                 : juce::jmin (5.0f, rr.getHeight() * 0.32f);
    g.setColour (base);
    g.fillRoundedRectangle (rr, radius);

    if (on || over || down || rr.getHeight() < 22.0f)
    {
        g.setColour (on ? base.darker (0.3f) : (over ? Colours::accentInk : Colours::border));
        g.drawRoundedRectangle (rr, radius, on || over ? 1.25f : 1.0f);
    }
    else
    {
        // Bordure pointillée Seeworld au repos sur les boutons standards
        juce::Path p;
        p.addRoundedRectangle (rr, radius);
        const float dashes[2] = { 4.0f, 3.0f };
        juce::Path dashed;
        juce::PathStrokeType (1.15f).createDashedStroke (dashed, p, dashes, 2);
        g.setColour (Colours::dashedBorder.withAlpha (0.7f));
        g.fillPath (dashed);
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
        g.setColour (b.getToggleState() ? Colours::text : Colours::textDim.brighter (b.isOver() ? 0.35f : 0.0f));
        g.setFont (juce::FontOptions (13.5f, juce::Font::bold));
        g.drawText (b.getButtonText(), b.getLocalBounds().withTrimmedTop (2), juce::Justification::centred);
        return;
    }
    g.setFont (getTextButtonFont (b, b.getHeight()));
    const bool on = b.getToggleState();
    const auto bg = on ? b.findColour (juce::TextButton::buttonOnColourId)
                       : (b.isColourSpecified (juce::TextButton::buttonColourId) ? b.findColour (juce::TextButton::buttonColourId) : Colours::raised);
    auto tc = (! on && b.isColourSpecified (juce::TextButton::textColourOffId))
            ? b.findColour (juce::TextButton::textColourOffId)
            : (bg.getPerceivedBrightness() > 0.55f ? juce::Colour (0xff0e0e10) : Colours::text);
    if (! b.isEnabled()) tc = tc.withAlpha (0.4f);
    g.setColour (tc);
    const int padX = b.getWidth() >= 40 ? 8 : 2;
    g.drawFittedText (b.getButtonText(), b.getLocalBounds().reduced (padX, 0), juce::Justification::centred, 1, 0.78f);
}

juce::Font DiligenceLookAndFeel::getTextButtonFont (juce::TextButton&, int h)
{
    return juce::FontOptions (juce::jlimit (9.5f, 13.0f, (float) h * 0.58f), juce::Font::bold);
}

void DiligenceLookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box)
{
    auto r = juce::Rectangle<int> (0, 0, w, h).toFloat().reduced (0.75f);
    g.setColour (box.findColour (juce::ComboBox::backgroundColourId));
    g.fillRoundedRectangle (r, 7.0f);
    g.setColour (box.hasKeyboardFocus (false) ? Colours::accentInk : (box.isMouseOver (true) ? Colours::dashedBorder : Colours::border));
    g.drawRoundedRectangle (r, 7.0f, box.hasKeyboardFocus (false) ? 1.5f : 1.0f);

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
    const auto tick = b.findColour (juce::ToggleButton::tickColourId);
    g.setColour (b.getToggleState() ? tick : Colours::lcdBack);
    g.fillRoundedRectangle (box, 3.0f);
    g.setColour (b.getToggleState() ? tick.darker (0.3f) : (over ? Colours::accent : Colours::border.brighter (0.2f)));
    g.drawRoundedRectangle (box, 3.0f, 1.0f);
    if (b.getToggleState())
    {
        juce::Path check;   // coche
        check.startNewSubPath (box.getX() + box.getWidth() * 0.24f, box.getCentreY());
        check.lineTo (box.getX() + box.getWidth() * 0.43f, box.getBottom() - box.getHeight() * 0.27f);
        check.lineTo (box.getRight() - box.getWidth() * 0.22f, box.getY() + box.getHeight() * 0.27f);
        g.setColour (juce::Colour (0xff101214));
        g.strokePath (check, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    g.setColour (b.findColour (juce::ToggleButton::textColourId));
    g.setFont (juce::FontOptions (13.0f));
    g.drawText (b.getButtonText(), r.withTrimmedLeft (4), juce::Justification::centredLeft);
}

void DiligenceLookAndFeel::drawPopupMenuBackground (juce::Graphics& g, int w, int h)
{
    g.fillAll (Colours::panelLight);
    g.setColour (Colours::border.brighter (0.15f));
    g.drawRect (0, 0, w, h);
}

juce::Font DiligenceLookAndFeel::getPopupMenuFont()
{
    return juce::FontOptions (13.0f);
}

void DiligenceLookAndFeel::getIdealPopupMenuItemSize (const juce::String& text, bool isSeparator, int standardMenuItemHeight,
                                                      int& idealWidth, int& idealHeight)
{
    LookAndFeel_V4::getIdealPopupMenuItemSize (text, isSeparator, standardMenuItemHeight, idealWidth, idealHeight);
    if (! isSeparator && text.isNotEmpty())
    {
        const auto font = getPopupMenuFont();
        const int needed = juce::roundToInt (juce::GlyphArrangement::getStringWidth (font, text)) + 68;
        idealWidth = juce::jmax (idealWidth, needed);
        idealHeight = juce::jmax (idealHeight, 26);
    }
}

void DiligenceLookAndFeel::drawScrollbar (juce::Graphics& g, juce::ScrollBar&, int x, int y, int w, int h, bool vertical,
                                          int thumbStart, int thumbSize, bool over, bool down)
{
    g.setColour (juce::Colours::black.withAlpha (0.25f));
    g.fillRect (x, y, w, h);
    auto thumb = (vertical ? juce::Rectangle<int> (x + 2, thumbStart + 1, w - 4, thumbSize - 2)
                           : juce::Rectangle<int> (thumbStart + 1, y + 2, thumbSize - 2, h - 4)).toFloat();
    g.setColour (Colours::textDim.withAlpha (over || down ? 0.7f : 0.35f));
    g.fillRoundedRectangle (thumb, juce::jmin (thumb.getWidth(), thumb.getHeight()) * 0.5f);
}

//==============================================================================
void showParameterMenu (juce::Component& target, Parameter& p, MidiMapper& midi)
{
    juce::PopupMenu menu;
    menu.addSectionHeader (p.name);

    if (Modules::isEnabled (Modules::midi))
    {
        const auto existing = midi.describeMappingFor (p.id);
        menu.addItem (1, fr ("Assigner à un contrôle MIDI… (puis bouge un bouton de ton contrôleur)"));
        menu.addItem (2, fr ("Retirer l'assignation") + (existing.isNotEmpty() ? "   [" + existing + "]" : juce::String()),
                      existing.isNotEmpty());
        if (midi.isLearning())
            menu.addItem (4, fr ("Annuler l'attente du contrôleur"));
        menu.addSeparator();
    }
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
                            else if (result == 4) mapper->cancelLearning();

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

void ParamSlider::tick()
{
    if (param == nullptr || isMouseButtonDown() || ! isShowing())
        return;

    const double n = param->getNormalised();
    if (std::abs (n - getValue()) > 1.0e-5)
        setValue (n, juce::dontSendNotification);

    if (midi.isLearning())
        repaint();
}

//==============================================================================
namespace { std::unique_ptr<UiTicker> uiTicker; }   // créé avec le premier contrôle, détruit avec le dernier (jamais après JUCE)

UiTicker::Client::Client()
{
    if (uiTicker == nullptr)
    {
        uiTicker.reset (new UiTicker());
        uiTicker->startTimerHz (30);
    }
    uiTicker->clients.add (this);
}

UiTicker::Client::~Client()
{
    if (uiTicker == nullptr)
        return;
    uiTicker->clients.removeFirstMatchingValue (this);
    if (uiTicker->clients.isEmpty() && ! uiTicker->ticking)
        uiTicker.reset();
}

void UiTicker::timerCallback()
{
    ticking = true;
    for (int i = 0; i < clients.size(); ++i)   // un client peut disparaître pendant la boucle
        clients.getUnchecked (i)->tick();
    ticking = false;
    if (clients.isEmpty())
        uiTicker.reset();   // dernier appel : plus rien ne touche à l'objet après
}

//==============================================================================
ParamButton::ParamButton (MidiMapper& m, const juce::String& label, juce::Colour onColour) : juce::TextButton (label), midi (m)
{
    setClickingTogglesState (false);
    setColour (juce::TextButton::buttonOnColourId, onColour);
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

void ParamButton::tick()
{
    if (! isShowing())
        return;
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

    // ne repeindre que si une LED change : un mètre au repos ne coûte plus rien
    const int n = segments();
    const int lit = juce::roundToInt (level * (float) n), holdSeg = juce::roundToInt (hold * (float) n);
    if (lit != shownLit || holdSeg != shownHold || clip != shownClip)
    {
        shownLit = lit; shownHold = holdSeg; shownClip = clip;
        repaint();
    }
}

int LevelMeter::segments() const
{
    const bool horiz = getWidth() > getHeight() * 2;
    const float span = (float) (horiz ? getWidth() : getHeight());
    return juce::jmax (1, (int) ((span - 4.0f) / 4.0f));
}

void LevelMeter::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (juce::Colours::black);
    g.fillRect (r);

    const bool horiz = getWidth() > getHeight() * 2;

    if (gainReductionMode)
    {
        g.setColour (Colours::solo);
        g.fillRect (horiz ? r.withWidth (r.getWidth() * level) : r.withHeight (r.getHeight() * level));
        return;
    }

    // LED segmentées : vert jusqu'à -12 dB, jaune jusqu'à -3 dB, rouge au-delà
    const float seg = 3.0f, gap = 1.0f;
    const int numSegs = segments();
    const int lit = juce::roundToInt (level * (float) numSegs);
    const int holdSeg = juce::roundToInt (hold * (float) numSegs);

    for (int i = 0; i < numSegs; ++i)
    {
        const float frac = (float) i / (float) numSegs;
        const float db = juce::jmap (frac, 0.0f, 1.0f, -60.0f, 6.0f);
        const auto base = db > -3.0f ? Colours::mute : (db > -12.0f ? Colours::solo : Colours::on);
        const auto c = muted ? Colours::textDim : base;
        const bool isOn = i < lit || i == holdSeg - 1;
        g.setColour (isOn ? c : base.withAlpha (0.08f));
        if (horiz)
        {
            const float xx = r.getX() + 2.0f + (float) i * (seg + gap);
            g.fillRect (xx, r.getY() + 1.0f, seg, juce::jmax (1.0f, r.getHeight() - 2.0f));
        }
        else
        {
            const float yy = r.getBottom() - 2.0f - (float) (i + 1) * (seg + gap) + gap;
            g.fillRect (r.getX() + 1.0f, yy, juce::jmax (1.0f, r.getWidth() - 2.0f), seg);
        }
    }

    if (clip && ! muted)
    {
        g.setColour (Colours::mute);
        g.fillRect (horiz ? r.removeFromRight (4.0f) : r.withHeight (4.0f));
    }
}

//==============================================================================
namespace UiPrefs
{
    juce::PropertiesFile& props()
    {
        static juce::PropertiesFile file (AppInfo::dataFolder().getChildFile ("interface.settings"), []
        {
            // même fichier qu'avant (%APPDATA%\Diligence\interface.settings), ou data\ en mode portable
            juce::PropertiesFile::Options o;
            o.applicationName = "interface";
            o.filenameSuffix = ".settings";
            o.folderName = "Diligence";
            o.millisecondsBeforeSaving = 1500;
            return o;
        }());
        return file;
    }

    juce::ChangeBroadcaster& changes()
    {
        static juce::ChangeBroadcaster b;
        return b;
    }

    const juce::Array<double>& scaleSteps()
    {
        static const juce::Array<double> steps { 0.75, 0.85, 0.9, 1.0, 1.1, 1.25, 1.4, 1.5 };
        return steps;
    }

    double getScaleChoice()
    {
        const double c = props().getDoubleValue ("echelle", 0.0);
        return c <= 0.0 ? 0.0 : juce::jlimit (0.75, 1.5, c);
    }

    void setScaleChoice (double c)
    {
        props().setValue ("echelle", c <= 0.0 ? 0.0 : juce::jlimit (0.75, 1.5, c));
        changes().sendChangeMessage();
    }

    double getScale()
    {
        if (const double c = getScaleChoice(); c > 0.0)
            return c;
        return getAutoScale();
    }

    double getAutoScale()
    {
        // automatique : Windows applique déjà sa mise à l'échelle (125 %, 150 %…) ; on réduit seulement si
        // l'écran reste trop petit pour la console (portable 1366 x 768, 1920 x 1080 à 150 %…)
        if (auto* d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
        {
            const auto a = d->userArea;
            const double fit = juce::jmin ((double) a.getWidth() / 1500.0, (double) a.getHeight() / 860.0);
            return juce::jlimit (0.75, 1.0, std::floor (fit * 20.0) / 20.0);
        }
        return 1.0;
    }

    bool animationsEnabled()          { return props().getBoolValue ("animations", true); }
    void setAnimationsEnabled (bool b) { props().setValue ("animations", b); changes().sendChangeMessage(); }
    bool isLightTheme()                { return props().getValue ("theme", "nuit") == "jour"; }
    void setLightTheme (bool light)
    {
        props().setValue ("theme", light ? "jour" : "nuit");
        props().saveIfNeeded();
        Colours::applyTheme (light);
        changes().sendChangeMessage();
    }
    juce::String languageChoice()      { return props().getValue ("langue", "auto"); }
    void setLanguageChoice (const juce::String& code) { props().setValue ("langue", code); props().saveIfNeeded(); }
}

//==============================================================================
Tween::Tween (juce::Component& c, std::function<void()> f, double ms)
    : owner (c), onFrame (std::move (f)), duration (ms) {}

void Tween::jumpTo (float v)
{
    from = to = current = v;
    moving = false;
}

void Tween::animateTo (float target)
{
    if (juce::approximatelyEqual (target, to) && (moving || juce::approximatelyEqual (current, target)))
        return;
    if (! UiPrefs::animationsEnabled() || ! owner.isShowing())
    {
        jumpTo (target);
        if (onFrame) onFrame();
        return;
    }
    from = current;
    to = target;
    startMs = juce::Time::getMillisecondCounterHiRes();
    moving = true;
    if (vblank == nullptr)   // gardé ensuite : au repos, le rappel ne fait rien
        vblank = std::make_unique<juce::VBlankAttachment> (&owner, [this] { frame(); });
}

void Tween::frame()
{
    if (! moving)
        return;
    const double t = juce::jlimit (0.0, 1.0, (juce::Time::getMillisecondCounterHiRes() - startMs) / duration);
    const double e = 1.0 - std::pow (1.0 - t, 3.0);   // sortie douce
    current = from + (to - from) * (float) e;
    if (t >= 1.0)
    {
        current = to;
        moving = false;
    }
    if (onFrame) onFrame();
}

//==============================================================================
NavIndicator::NavIndicator (juce::Component& o, bool sideMenu)
    : owner (o), side (sideMenu),
      tween (o, [this]
      {
          const auto old = shown;
          const float k = tween.value();
          shown = { fromRect.getX() + (toRect.getX() - fromRect.getX()) * k,
                    fromRect.getY() + (toRect.getY() - fromRect.getY()) * k,
                    fromRect.getWidth() + (toRect.getWidth() - fromRect.getWidth()) * k,
                    fromRect.getHeight() + (toRect.getHeight() - fromRect.getHeight()) * k };
          owner.repaint (old.getUnion (shown).getSmallestIntegerContainer().expanded (2));
      }, 200.0)
{
}

void NavIndicator::setButtons (juce::Array<juce::Button*> list)
{
    buttons.clear();
    for (auto* b : list)
    {
        b->getProperties().set ("slideIndicator", true);   // le LookAndFeel ne dessine plus le filet lui-même
        buttons.add (b);
    }
    update (false);
}

juce::Rectangle<float> NavIndicator::targetFor (juce::Button& b) const
{
    const auto r = b.getBounds().toFloat();
    if (side)
        return r.withWidth (3.0f);
    return r.reduced (12.0f, 0.0f).removeFromBottom (2.5f);
}

void NavIndicator::update (bool animate)
{
    juce::Button* on = nullptr;
    for (auto& b : buttons)
        if (b != nullptr && b->isVisible() && b->getToggleState())
            on = b;
    if (on == nullptr)
    {
        owner.repaint (shown.getSmallestIntegerContainer().expanded (2));
        shown = toRect = fromRect = {};
        return;
    }
    const auto t = targetFor (*on);
    if (t == toRect && ! shown.isEmpty())
        return;
    if (! animate || shown.isEmpty())
    {
        owner.repaint (shown.getSmallestIntegerContainer().expanded (2));
        fromRect = toRect = shown = t;
        tween.jumpTo (1.0f);
        owner.repaint (shown.getSmallestIntegerContainer().expanded (2));
        return;
    }
    fromRect = shown;
    toRect = t;
    tween.jumpTo (0.0f);
    tween.animateTo (1.0f);
}

void NavIndicator::paint (juce::Graphics& g)
{
    if (shown.isEmpty())
        return;
    juce::ColourGradient grad (Colours::accent, shown.getX(), shown.getY(),
                               Colours::accentInk, side ? shown.getX() : shown.getRight(),
                               side ? shown.getBottom() : shown.getY(), false);
    g.setGradientFill (grad);
    if (side) g.fillRoundedRectangle (shown, 1.5f);
    else      g.fillRoundedRectangle (shown, 1.5f);
}

} // namespace diligence
