#pragma once

#include "Controls.h"

namespace diligence
{

/**
    Écran de démarrage : affiché dès le lancement, pendant que Diligence charge la session, démarre VB-Matrix et ouvre
    l'interface audio (environ 2 s). Chaque étape fait avancer la barre ; une fois la console prête, il s'efface en fondu
    au-dessus de la fenêtre principale. Pendant une étape bloquante l'image reste figée (l'interface audio s'ouvre sur le
    thread de l'interface), d'où des étapes courtes et un repeint entre chacune.
*/
class SplashWindow : public juce::Component
{
public:
    explicit SplashWindow (const juce::String& versionText) : version (versionText)
    {
        setLookAndFeel (&laf);
        setOpaque (true);
        setSize (540, 300);
        auto area = juce::Rectangle<int> (0, 0, 1920, 1040);
        if (auto* d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
            area = d->userArea;
        setCentrePosition (area.getCentre());
        addToDesktop (juce::ComponentPeer::windowAppearsOnTaskbar);
        setVisible (true);
        toFront (true);
        vblank = std::make_unique<juce::VBlankAttachment> (this, [this] { frame(); });
        lastMs = startMs = juce::Time::getMillisecondCounterHiRes();
    }

    ~SplashWindow() override
    {
        vblank.reset();
        setLookAndFeel (nullptr);
    }

    /** Texte de l'étape en cours et avancement (0 à 1). */
    void setStep (const juce::String& text, float progress)
    {
        step = text;
        target = juce::jlimit (0.0f, 1.0f, progress);
        repaint();
    }

    /** Barre pleine, puis fondu ; onGone est appelé ensuite (hors du rappel d'image) pour détruire l'écran. */
    void finish (std::function<void()> whenGone)
    {
        onGone = std::move (whenGone);
        target = 1.0f;
        step = fr ("Prêt");
        closing = true;
        closeMs = juce::Time::getMillisecondCounterHiRes() + 120.0;   // laisse la barre finir
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();

        // Fond plein bord à bord avec dégradé vertical subtil (plus de double cadre)
        juce::ColourGradient bgGrad (Colours::panel, 0.0f, 0.0f, Colours::background, 0.0f, r.getHeight(), false);
        g.setGradientFill (bgGrad);
        g.fillRect (r);

        // Bordure 1 px propre + filet dégradé lumineux en haut
        g.setColour (Colours::border);
        g.drawRect (r, 1.0f);
        juce::ColourGradient topGrad (Colours::accent, 0.0f, 0.0f, Colours::accentInk, r.getWidth(), 0.0f, false);
        g.setGradientFill (topGrad);
        g.fillRect (1.0f, 1.0f, r.getWidth() - 2.0f, 3.0f);

        // Bloc central : logo + titre + sous-titre parfaitement alignés
        auto content = getLocalBounds().reduced (44, 34);
        auto hero = content.removeFromTop (148).withSizeKeepingCentre (content.getWidth(), 68);
        auto mark = hero.removeFromLeft (64).toFloat();
        drawDiligenceLogo (g, mark, Colours::accentInk, Colours::accent);
        hero.removeFromLeft (20);

        g.setColour (Colours::text);
        g.setFont (juce::FontOptions (38.0f, juce::Font::bold).withKerningFactor (0.06f));
        g.drawText ("DILIGENCE", hero.removeFromTop (42), juce::Justification::bottomLeft);
        g.setColour (Colours::textDim);
        g.setFont (juce::FontOptions (13.5f));
        g.drawText (fr ("Console  ·  Matrice  ·  Effets"), hero.withTrimmedTop (3), juce::Justification::topLeft);

        // Zone basse : étape, pastille de version et barre de progression dégradée
        auto bottom = content.removeFromBottom (52);
        auto infoRow = bottom.removeFromTop (24);
        g.setFont (juce::FontOptions (12.5f));
        g.setColour (Colours::textDim);
        const int verW = 92;
        auto verArea = infoRow.removeFromRight (verW).toFloat().reduced (0.0f, 2.0f);
        g.drawText (step, infoRow, juce::Justification::centredLeft, true);

        g.setColour (Colours::raised);
        g.fillRoundedRectangle (verArea, 5.0f);
        g.setColour (Colours::border);
        g.drawRoundedRectangle (verArea, 5.0f, 1.0f);
        g.setColour (Colours::lcd);
        g.setFont (juce::FontOptions (11.5f, juce::Font::bold));
        g.drawText (version, verArea, juce::Justification::centred);

        bottom.removeFromTop (10);
        auto bar = bottom.removeFromTop (5).toFloat();
        g.setColour (Colours::raised);
        g.fillRoundedRectangle (bar, 2.5f);
        const float fillW = juce::jmax (bar.getWidth() * shown, shown > 0.01f ? 8.0f : 0.0f);
        if (fillW > 0.0f)
        {
            juce::ColourGradient barGrad (Colours::accent, bar.getX(), bar.getY(),
                                          Colours::accentInk, bar.getRight(), bar.getY(), false);
            g.setGradientFill (barGrad);
            g.fillRoundedRectangle (bar.withWidth (fillW), 2.5f);
        }
    }

private:
    void frame()
    {
        const double now = juce::Time::getMillisecondCounterHiRes();
        const float dt = (float) juce::jlimit (0.0, 0.1, (now - lastMs) / 1000.0);
        lastMs = now;
        phase += dt * 2.0f;
        shown += (target - shown) * juce::jmin (1.0f, dt * 9.0f);   // la barre rattrape l'étape en douceur

        if (closing && now >= closeMs)
        {
            const float a = 1.0f - (float) juce::jlimit (0.0, 1.0, (now - closeMs) / 260.0);
            setAlpha (a);
            if (a <= 0.0f && ! gone)
            {
                gone = true;
                setVisible (false);
                juce::MessageManager::callAsync ([cb = onGone] { if (cb) cb(); });   // pas de destruction pendant ce rappel
                return;
            }
        }
        repaint();
    }

    DiligenceLookAndFeel laf;
    juce::String version, step;
    float target = 0.0f, shown = 0.0f, phase = 0.0f;
    bool closing = false, gone = false;
    double startMs = 0.0, lastMs = 0.0, closeMs = 0.0;
    std::function<void()> onGone;
    std::unique_ptr<juce::VBlankAttachment> vblank;
};

} // namespace diligence
