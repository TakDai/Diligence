#include "Controls.h"
#include "Modules.h"
#include "../Core/AppInfo.h"
#include "DiligenceFonts.h"

namespace diligence
{

namespace Colours
{
    const std::vector<ThemePreset>& themes()
    {
        static const std::vector<ThemePreset> list =
        {
            // 1. Studio Anthracite (sobre & pro, défaut)
            { "anthracite", "Studio Anthracite (défaut)", false,
              0xff121417, 0xff1a1d22, 0xff22262d, 0xff2c313a, 0xff323946, 0xff363c47, 0xff5a6375,
              0xffedf0f5, 0xff939cad, 0xffffa94d, 0xff0d0f12,
              0xff5aa9e6, 0xff7cc6fe, 0xffff5c6c, 0xffffc857, 0xff4cd98b, 0xffc77dff,
              0xff5aa9e6, 0xff38d9a9, 0xffffa94d, 0xffb197fc, 0xffff6b6b, 0xff69db7c },

            // 2. Pastel Orange & Violet (doux & chaleureux)
            { "sunset-pastel", "Pastel Orange & Violet", false,
              0xff17141f, 0xff1f1b2a, 0xff272235, 0xff312b42, 0xff3c3252, 0xff43395c, 0xff7d6ea3,
              0xfff6f2fc, 0xffb3a7c7, 0xffffbe8f, 0xff110e17,
              0xffffb380, 0xffc4a1ff, 0xffff8da1, 0xffffd580, 0xff7de0b5, 0xffd5a6ff,
              0xffffb380, 0xffc4a1ff, 0xffffd580, 0xffa99eff, 0xffff96a6, 0xff7de0b5 },

            // 3. Seeworld Nuit (charte diligence.seeworld.fr)
            { "seeworld-nuit", "Seeworld Nuit", false,
              0xff1c1214, 0xff111114, 0xff1a1a1e, 0xff242429, 0xff382224, 0xff35353c, 0xff75757e,
              0xfff4f4f6, 0xffa4a4ad, 0xffffb7b5, 0xff0a0a0c,
              0xffffb7b5, 0xffdc8b8b, 0xffff7b75, 0xfff2bc57, 0xff5fd08d, 0xffd68cff,
              0xffffb7b5, 0xff5fd08d, 0xfff2bc57, 0xffc69cff, 0xffff7b75, 0xff5fd08d },

            // 4. Océan Minuit
            { "midnight-ocean", "Océan Minuit", false,
              0xff0d1520, 0xff131e2d, 0xff1a283b, 0xff22334a, 0xff283e59, 0xff2c425e, 0xff557499,
              0xffeaf2fb, 0xff8da5c2, 0xff5ce1e6, 0xff091018,
              0xff4fd1e8, 0xff7aa2f7, 0xffff6b7a, 0xffffcf66, 0xff4ee0a4, 0xffa78bfa,
              0xff4fd1e8, 0xff7aa2f7, 0xffffcf66, 0xffa78bfa, 0xffff6b7a, 0xff4ee0a4 },

            // 5. Nord Polaire
            { "nord", "Nord Polaire", false,
              0xff242933, 0xff2e3440, 0xff353c4a, 0xff3f4758, 0xff485266, 0xff4c566a, 0xff6e7b94,
              0xffeceff4, 0xffa5b1c4, 0xffebcb8b, 0xff1e222a,
              0xff88c0d0, 0xff81a1c1, 0xffbf616a, 0xffebcb8b, 0xffa3be8c, 0xffb48ead,
              0xff88c0d0, 0xff8fbcbb, 0xffd08770, 0xffb48ead, 0xffbf616a, 0xffa3be8c },

            // 6. Console Émeraude
            { "emerald-console", "Console Émeraude", false,
              0xff0f1916, 0xff15231e, 0xff1c2e28, 0xff243a33, 0xff2b473e, 0xff304f45, 0xff588274,
              0xffedf7f3, 0xff93b5a9, 0xff6ee7b7, 0xff0a120f,
              0xff5eead4, 0xfff5c451, 0xfff87171, 0xfff5c451, 0xff4ade80, 0xffc084fc,
              0xff5eead4, 0xff38bdf8, 0xfff5c451, 0xffc084fc, 0xfff87171, 0xff4ade80 },

            // 7. Néon Synthwave
            { "cyber-violet", "Néon Synthwave", false,
              0xff120e21, 0xff19132e, 0xff221a3d, 0xff2c224f, 0xff382a63, 0xff423370, 0xff7a64b8,
              0xfff5f0ff, 0xffa89ac9, 0xff64f4ff, 0xff0c0917,
              0xffff7edb, 0xff64f4ff, 0xffff5e7e, 0xffffd166, 0xff5cf2a9, 0xffc084fc,
              0xffff7edb, 0xff64f4ff, 0xffffd166, 0xffa78bfa, 0xffff5e7e, 0xff5cf2a9 },

            // 8. Studio Bois & Ambre
            { "warm-espresso", "Studio Bois & Ambre", false,
              0xff191411, 0xff221b17, 0xff2c231e, 0xff372c26, 0xff45362e, 0xff4a3b32, 0xff7d6759,
              0xfff7efe6, 0xffb8a799, 0xfff4a261, 0xff120e0c,
              0xfff4a261, 0xffe9c46a, 0xffe76f51, 0xffe9c46a, 0xff74c69d, 0xffd4a5ff,
              0xfff4a261, 0xff8ecae6, 0xffe9c46a, 0xffc8a2ff, 0xffe76f51, 0xff74c69d },

            // 9. Sakura Pastel (sombre)
            { "rose-sakura", "Sakura Pastel", false,
              0xff1b141c, 0xff241b25, 0xff2e2330, 0xff382b3b, 0xff47354a, 0xff4d3b52, 0xff8a6e91,
              0xfffaf2fa, 0xffbfa8c2, 0xfffdba74, 0xff140e15,
              0xfff9a8d4, 0xfffdba74, 0xfffb7185, 0xfffde047, 0xff86efac, 0xffd8b4fe,
              0xfff9a8d4, 0xffd8b4fe, 0xfffdba74, 0xffc4b5fd, 0xfffb7185, 0xff86efac },

            // 10. Seeworld Jour (clair)
            { "seeworld-jour", "Seeworld Jour (clair)", true,
              0xfff8f1f1, 0xffffffff, 0xfffcf8f8, 0xfff2e8e8, 0xfffde2e1, 0xffdfd2d2, 0xff9e8f8f,
              0xff191516, 0xff635759, 0xffb53f3e, 0xfff5ecec,
              0xffd96c6a, 0xffb53f3e, 0xffc93b34, 0xffc27e0a, 0xff1f8f54, 0xff8b4fd6,
              0xffd96c6a, 0xff1f8f54, 0xffc27e0a, 0xff7a52c7, 0xffc93b34, 0xff1f8f54 },

            // 11. Pastel Lavande & Pêche (clair)
            { "pastel-jour", "Pastel Lavande & Pêche (clair)", true,
              0xfff6f2fc, 0xffffffff, 0xfffaf7ff, 0xffefe8fa, 0xffffe5d4, 0xffdcd2ed, 0xff9c89bd,
              0xff21192e, 0xff64567a, 0xffc45d28, 0xfff3ecfa,
              0xffe68a53, 0xff8354d6, 0xffd6455d, 0xffc77d14, 0xff1f9460, 0xff8354d6,
              0xffe68a53, 0xff8354d6, 0xffc77d14, 0xff6f4ec2, 0xffd6455d, 0xff1f9460 },

            // 12. Studio Daylight (clair neutre pro)
            { "studio-clair", "Studio Daylight (clair)", true,
              0xffeef1f6, 0xffffffff, 0xfff7f9fc, 0xffe6ebf2, 0xffdbe8fb, 0xffd0d7e2, 0xff8c97a8,
              0xff14181f, 0xff5a6475, 0xffc26a0a, 0xfff0f3f8,
              0xff2b6cb0, 0xff3b82f6, 0xffdc2626, 0xffd97706, 0xff16a34a, 0xff7c3aed,
              0xff2b6cb0, 0xff0d9488, 0xffd97706, 0xff7c3aed, 0xffdc2626, 0xff16a34a },
        };
        return list;
    }

    const ThemePreset& findTheme (const juce::String& id)
    {
        for (const auto& t : themes())
            if (id == t.id)
                return t;
        return themes().front();
    }

    void applyTheme (const juce::String& themeId)
    {
        const auto& t = findTheme (themeId);
        background   = juce::Colour (t.background);
        panel        = juce::Colour (t.panel);
        panelLight   = juce::Colour (t.panelLight);
        raised       = juce::Colour (t.raised);
        bloc         = juce::Colour (t.bloc);
        border       = juce::Colour (t.border);
        dashedBorder = juce::Colour (t.dashedBorder);
        text         = juce::Colour (t.text);
        textDim      = juce::Colour (t.textDim);
        lcd          = juce::Colour (t.lcd);
        lcdBack      = juce::Colour (t.lcdBack);
        accent       = juce::Colour (t.accent);
        accentInk    = juce::Colour (t.accentInk);
        mute         = juce::Colour (t.mute);
        solo         = juce::Colour (t.solo);
        on           = juce::Colour (t.on);
        learn        = juce::Colour (t.learn);
        mic          = juce::Colour (t.mic);
        line         = juce::Colour (t.line);
        bus          = juce::Colour (t.bus);
        ext          = juce::Colour (t.ext);
        master       = juce::Colour (t.master);
        output       = juce::Colour (t.output);
    }
}

void paintTexture (juce::Graphics& g, juce::Rectangle<int> area, juce::Colour base)
{
    g.setColour (base);
    g.fillRect (area);
}

void paintSectionFrame (juce::Graphics& g, juce::Rectangle<int> area, const juce::String& title)
{
    const auto r = area.toFloat().reduced (0.5f);
    g.setColour (Colours::panel);
    g.fillRoundedRectangle (r, 10.0f);
    g.setColour (Colours::border);
    g.drawRoundedRectangle (r, 10.0f, 1.0f);

    if (title.isNotEmpty())
    {
        auto titleArea = area.reduced (14, 8).withHeight (20);
        g.setColour (Colours::text);
        g.setFont (juce::FontOptions (14.5f, juce::Font::bold));
        g.drawText (title, titleArea, juce::Justification::topLeft);

        const float barX = (float) titleArea.getX(), barY = (float) titleArea.getBottom() + 1.0f, barW = 36.0f;
        juce::ColourGradient grad (Colours::accent, barX, barY, Colours::accentInk, barX + barW, barY, false);
        g.setGradientFill (grad);
        g.fillRoundedRectangle (barX, barY, barW, 3.0f, 1.5f);
    }
}

void drawDiligenceLogo (juce::Graphics& g, juce::Rectangle<float> bounds, juce::Colour strokeColour, juce::Colour accentColour)
{
    const float side = juce::jmin (bounds.getWidth(), bounds.getHeight());
    const auto sq = bounds.withSizeKeepingCentre (side, side);
    const float stroke = juce::jmax (1.5f, side * 0.065f);
    const auto inner = sq.reduced (stroke * 0.75f);

    // Carré arrondi extérieur parfaitement centré
    g.setColour (strokeColour);
    g.drawRoundedRectangle (inner, side * 0.18f, stroke);

    // 3 rails verticaux de faders (espacés symétriquement à 26 %, 50 %, 74 %)
    const float relX[3] = { 0.27f, 0.50f, 0.73f };
    const float relCapY[3] = { 0.52f, 0.34f, 0.64f };
    const float yTop = inner.getY() + inner.getHeight() * 0.22f;
    const float yBot = inner.getBottom() - inner.getHeight() * 0.22f;
    const float railW = juce::jmax (1.25f, side * 0.052f);
    const float capW = inner.getWidth() * 0.19f;
    const float capH = juce::jmax (3.0f, inner.getHeight() * 0.115f);

    for (int i = 0; i < 3; ++i)
    {
        const float cx = inner.getX() + inner.getWidth() * relX[i];
        g.setColour (strokeColour.withAlpha (0.8f));
        g.fillRoundedRectangle (cx - railW * 0.5f, yTop, railW, yBot - yTop, railW * 0.5f);
    }
    g.setColour (accentColour);
    for (int i = 0; i < 3; ++i)
    {
        const float cx = inner.getX() + inner.getWidth() * relX[i];
        const float cy = inner.getY() + inner.getHeight() * relCapY[i];
        g.fillRoundedRectangle (cx - capW * 0.5f, cy - capH * 0.5f, capW, capH, capH * 0.35f);
    }
}

DiligenceLookAndFeel::DiligenceLookAndFeel()
{
    Colours::applyTheme (UiPrefs::themeId());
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

    // bouton moderne aux coins arrondis et bordure fine nette
    const auto onColour = b.findColour (juce::TextButton::buttonOnColourId);
    const auto offColour = b.isColourSpecified (juce::TextButton::buttonColourId)
                         ? b.findColour (juce::TextButton::buttonColourId) : Colours::raised;
    auto base = on ? onColour : (over ? (b.isColourSpecified (juce::TextButton::buttonColourId) ? offColour.brighter (0.12f) : Colours::bloc) : offColour);
    if (! b.isEnabled()) base = base.withMultipliedBrightness (0.65f).withMultipliedSaturation (0.5f);
    if (down)            base = base.darker (0.14f);
    else if (over && on) base = base.brighter (0.08f);

    const auto rr = r.reduced (0.5f);
    const float radius = rr.getHeight() >= 24.0f ? 6.0f : juce::jmin (4.5f, rr.getHeight() * 0.3f);
    g.setColour (base);
    g.fillRoundedRectangle (rr, radius);
    g.setColour (on ? base.darker (0.28f) : (over ? Colours::accent.withAlpha (0.7f) : Colours::border));
    g.drawRoundedRectangle (rr, radius, 1.0f);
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
    juce::String themeId()
    {
        auto id = props().getValue ("theme", "anthracite");
        if (id == "nuit") return "anthracite";
        if (id == "jour") return "studio-clair";
        return Colours::findTheme (id).id;
    }
    void setThemeId (const juce::String& id)
    {
        const auto resolved = juce::String (Colours::findTheme (id).id);
        props().setValue ("theme", resolved);
        props().saveIfNeeded();
        Colours::applyTheme (resolved);
        changes().sendChangeMessage();
    }
    bool isLightTheme()                { return Colours::findTheme (themeId()).isLight; }
    void setLightTheme (bool light)    { setThemeId (light ? "studio-clair" : "anthracite"); }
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
