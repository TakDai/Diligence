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
        setOpaque (true);
        setSize (560, 320);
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

    ~SplashWindow() override { vblank.reset(); }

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
        g.fillAll (Colours::background);
        auto card = r.reduced (12.0f);
        g.setColour (Colours::panel);
        g.fillRoundedRectangle (card, 12.0f);
        g.setColour (Colours::dashedBorder.withAlpha (0.55f));
        g.drawRoundedRectangle (card, 12.0f, 1.5f);
        juce::ColourGradient topGrad (Colours::accent, card.getX() + 18.0f, card.getY(),
                                      Colours::accentInk, card.getX() + 110.0f, card.getY(), false);
        g.setGradientFill (topGrad);
        g.fillRoundedRectangle (card.getX() + 18.0f, card.getY() + 1.0f, 92.0f, 3.5f, 1.75f);

        auto body = getLocalBounds().reduced (44, 0);
        body.removeFromTop (92);

        // logo géométrique officiel Diligence (violet pastel + capuchons orange pastel)
        auto top = body.removeFromTop (64);
        auto mark = top.removeFromLeft (64).toFloat();
        drawDiligenceLogo (g, mark, Colours::accentInk, Colours::accent);
        top.removeFromLeft (20);
        g.setColour (Colours::text);
        g.setFont (juce::FontOptions (40.0f, juce::Font::bold).withKerningFactor (0.08f));
        g.drawText ("DILIGENCE", top.removeFromTop (44), juce::Justification::bottomLeft);
        g.setColour (Colours::textDim);
        g.setFont (juce::FontOptions (13.5f));
        g.drawText (fr ("Console  ·  Matrice  ·  Effets"), top, juce::Justification::topLeft);

        // étape + barre d'avancement
        auto bottom = getLocalBounds().reduced (40, 0).removeFromBottom (78);
        auto bar = bottom.removeFromBottom (36).removeFromTop (3).toFloat();
        g.setColour (Colours::raised);
        g.fillRoundedRectangle (bar, 1.5f);
        g.setColour (Colours::accent);
        g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * shown), 1.5f);
        auto line = bottom.removeFromBottom (24);
        g.setFont (juce::FontOptions (12.5f));
        g.setColour (Colours::textDim);
        g.drawText (step, line, juce::Justification::centredLeft, true);
        g.drawText (version, line, juce::Justification::centredRight);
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

    juce::String version, step;
    float target = 0.0f, shown = 0.0f, phase = 0.0f;
    bool closing = false, gone = false;
    double startMs = 0.0, lastMs = 0.0, closeMs = 0.0;
    std::function<void()> onGone;
    std::unique_ptr<juce::VBlankAttachment> vblank;
};

} // namespace diligence
