#pragma once

#include "Controls.h"
#include "Modules.h"
#include "../Core/AppCore.h"
#include "../Core/AppInfo.h"

namespace diligence::Welcome
{

/**
    Assistant du premier lancement, en 4 pages : bienvenue, usage (modules affichés), interface audio, c'est prêt.
    Ne change rien au son : il choisit seulement ce que l'interface affiche. Relançable depuis Paramètres → Modules.
*/
class Content : public juce::Component
{
public:
    Content (AppCore& c, std::function<void()> openAudioSettingsFn)
        : core (c), openAudioSettings (std::move (openAudioSettingsFn))
    {
        title.setFont (juce::FontOptions (22.0f, juce::Font::bold));
        title.setColour (juce::Label::textColourId, Colours::text);
        addAndMakeVisible (title);

        body.setFont (juce::FontOptions (14.0f));
        body.setColour (juce::Label::textColourId, Colours::textDim);
        body.setJustificationType (juce::Justification::topLeft);
        addAndMakeVisible (body);

        step.setFont (juce::FontOptions (12.5f));
        step.setColour (juce::Label::textColourId, Colours::textDim);
        step.setJustificationType (juce::Justification::centredLeft);
        addAndMakeVisible (step);

        // Page 2 : un bouton par usage (choix unique)
        const auto& presets = Modules::presets();
        for (size_t i = 0; i < presets.size(); ++i)
        {
            auto* b = presetButtons.add (new juce::TextButton (fr (presets[i].name)));
            b->setClickingTogglesState (true);
            b->setRadioGroupId (4242);
            b->setTooltip (fr (presets[i].description));
            b->onClick = [this, i] { chosenPreset = (int) i; refresh(); };
            addChildComponent (b);
        }
        presetButtons[chosenPreset]->setToggleState (true, juce::dontSendNotification);

        presetDescription.setFont (juce::FontOptions (13.5f));
        presetDescription.setColour (juce::Label::textColourId, Colours::text);
        presetDescription.setJustificationType (juce::Justification::topLeft);
        addChildComponent (presetDescription);

        audioButton.onClick = [this]
        {
            finish();
            if (openAudioSettings != nullptr)
                openAudioSettings();
        };
        addChildComponent (audioButton);

        guideButton.onClick = [] { juce::URL (AppInfo::guideUrl).launchInDefaultBrowser(); };
        addChildComponent (guideButton);

        backButton.onClick = [this] { page = juce::jmax (0, page - 1); refresh(); };
        nextButton.onClick = [this]
        {
            if (page == lastPage) { finish(); return; }
            ++page;
            refresh();
        };
        skipButton.onClick = [this] { finish(); };
        nextButton.setColour (juce::TextButton::buttonColourId, Colours::accent);
        for (auto* b : { &backButton, &nextButton, &skipButton })
            addAndMakeVisible (b);

        setSize (720, 460);
        refresh();
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (Colours::background);
        // repères de progression
        auto dots = juce::Rectangle<int> (32, getHeight() - 52, 120, 12);
        for (int i = 0; i <= lastPage; ++i)
        {
            g.setColour (i == page ? Colours::accent : Colours::raised);
            g.fillEllipse (dots.removeFromLeft (12).toFloat());
            dots.removeFromLeft (8);
        }
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (32, 26);
        title.setBounds (r.removeFromTop (34));
        r.removeFromTop (8);
        auto bottom = r.removeFromBottom (36);
        r.removeFromBottom (14);
        nextButton.setBounds (bottom.removeFromRight (150));
        bottom.removeFromRight (10);
        backButton.setBounds (bottom.removeFromRight (110));
        bottom.removeFromRight (10);
        skipButton.setBounds (bottom.removeFromRight (150));
        step.setBounds (bottom.withTrimmedLeft (120));

        if (page == 1)
        {
            body.setBounds (r.removeFromTop (44));
            r.removeFromTop (6);
            auto grid = r.removeFromTop (100);
            auto row1 = grid.removeFromTop (46), row2 = grid.withTrimmedTop (8);
            for (int i = 0; i < presetButtons.size(); ++i)
            {
                auto& row = i < 2 ? row1 : row2;
                presetButtons[i]->setBounds (row.removeFromLeft ((r.getWidth() - 12) / 2));
                row.removeFromLeft (12);
            }
            r.removeFromTop (14);
            presetDescription.setBounds (r);
            return;
        }

        if (page == 2)
        {
            body.setBounds (r.withTrimmedBottom (50));
            audioButton.setBounds (r.removeFromBottom (36).withWidth (300));
            return;
        }

        if (page == lastPage)
        {
            body.setBounds (r.withTrimmedBottom (50));
            guideButton.setBounds (r.removeFromBottom (36).withWidth (260));
            return;
        }

        body.setBounds (r);
    }

    ~Content() override
    {
        if (! finished)
            Modules::setWelcomeDone (true);   // fermé par la croix : on ne le repropose pas, les modules restent tels quels
    }

    std::function<void()> onFinished;

private:
    static constexpr int lastPage = 3;

    void refresh()
    {
        const auto& presets = Modules::presets();
        for (auto* b : presetButtons)
            b->setVisible (page == 1);
        presetDescription.setVisible (page == 1);
        audioButton.setVisible (page == 2);
        guideButton.setVisible (page == lastPage);
        backButton.setEnabled (page > 0);
        skipButton.setVisible (page < lastPage);
        nextButton.setButtonText (page == lastPage ? fr ("Commencer") : fr ("Suivant"));
        step.setText (fr ("Étape ") + juce::String (page + 1) + " / " + juce::String (lastPage + 1), juce::dontSendNotification);

        switch (page)
        {
            case 0:
                title.setText (fr ("Bienvenue dans Diligence"), juce::dontSendNotification);
                body.setText (fr ("Diligence réunit en une seule application :\n\n"
                                  "•  une console de mixage avec effets et plugins VST3 ;\n"
                                  "•  le routage du son entre votre interface, vos applis, Discord et OBS ;\n"
                                  "•  le pilotage de votre interface audio et de vos contrôleurs MIDI.\n\n"
                                  "Deux questions rapides pour adapter l'affichage à votre setup. "
                                  "Rien n'est définitif : tout se change ensuite dans Paramètres."),
                              juce::dontSendNotification);
                break;
            case 1:
                title.setText (fr ("Comment allez-vous utiliser Diligence ?"), juce::dontSendNotification);
                body.setText (fr ("Diligence n'affiche que ce dont votre setup a besoin. Les fonctions masquées restent disponibles "
                                  "dans Paramètres → Modules."),
                              juce::dontSendNotification);
                presetDescription.setText (fr (presets[(size_t) chosenPreset].description), juce::dontSendNotification);
                break;
            case 2:
                title.setText (fr ("Votre interface audio"), juce::dontSendNotification);
                body.setText (describeInterface(), juce::dontSendNotification);
                break;
            default:
                title.setText (fr ("C'est prêt !"), juce::dontSendNotification);
                body.setText (fr ("•  CONSOLE : vos voies d'entrée, les groupes et le Master. Bouton FX pour ajouter des effets.\n"
                                  "•  MATRICE : qui va où. La vue Groupes se lit comme « reçoit → volume → envoie vers ».\n"
                                  "•  PARAMÈTRES : interface audio, modules, langue, mises à jour.\n\n"
                                  "Astuce : activez l'aide au survol (Paramètres → Affichage) pour savoir à quoi sert chaque bouton.")
                              + (AppInfo::hasPatreon() ? fr ("\n\nDiligence est gratuit. S'il vous rend service, le bouton Soutenir permet d'aider son développement.")
                                                      : juce::String()),
                              juce::dontSendNotification);
                break;
        }
        resized();
        repaint();
    }

    juce::String describeInterface() const
    {
        auto* dev = core.deviceManager.getCurrentAudioDevice();
        if (dev == nullptr)
            return fr ("Aucune interface audio n'est ouverte pour l'instant. Branchez-la, puis choisissez-la dans "
                       "Paramètres → Interface audio (pilote ASIO recommandé pour la latence la plus basse).");

        const auto& p = core.profile;
        const auto status = p.status == "verified"  ? fr ("profil vérifié : noms des prises et réglages conseillés")
                          : p.status == "community" ? fr ("profil proposé par la communauté")
                                                    : fr ("profil générique : les noms viennent du pilote");
        juce::String text;
        text << fr ("Diligence utilise « ") << dev->getName() << fr (" » (") << dev->getTypeName() << ")\n"
             << juce::String (dev->getActiveInputChannels().countNumberOfSetBits()) << fr (" entrées, ")
             << juce::String (dev->getActiveOutputChannels().countNumberOfSetBits()) << fr (" sorties, ")
             << juce::String (juce::roundToInt (dev->getCurrentSampleRate())) << " Hz, "
             << juce::String (dev->getCurrentBufferSizeSamples()) << fr (" échantillons.\n\n")
             << status << ".\n\n"
             << fr ("Votre carte son n'a pas encore de profil ? Exportez-le depuis Paramètres → Diagnostic matériel "
                    "et proposez-le sur GitHub : les autres utilisateurs en profiteront.");
        return text;
    }

    void finish()
    {
        finished = true;
        Modules::setMask (Modules::presets()[(size_t) chosenPreset].mask);
        Modules::setWelcomeDone (true);
        if (onFinished != nullptr)
            onFinished();
    }

    AppCore& core;
    std::function<void()> openAudioSettings;
    int page = 0, chosenPreset = 3;
    bool finished = false;
    juce::Label title, body, step, presetDescription;
    juce::OwnedArray<juce::TextButton> presetButtons;
    juce::TextButton audioButton { fr ("Choisir une autre interface…") };
    juce::TextButton guideButton { fr ("Ouvrir le guide de démarrage") };
    juce::TextButton backButton { fr ("Précédent") }, nextButton { fr ("Suivant") }, skipButton { fr ("Passer l'assistant") };
};

/** Ouvre l'assistant (fenêtre modale non bloquante). */
inline void open (AppCore& core, std::function<void()> openAudioSettings)
{
    auto* content = new Content (core, std::move (openAudioSettings));
    juce::DialogWindow::LaunchOptions opt;
    opt.content.setOwned (content);
    opt.dialogTitle = fr ("Premiers pas avec Diligence");
    opt.dialogBackgroundColour = Colours::background;
    opt.escapeKeyTriggersCloseButton = true;
    opt.useNativeTitleBar = true;
    opt.resizable = false;
    auto* window = opt.launchAsync();
    juce::Component::SafePointer<juce::DialogWindow> safe (window);
    content->onFinished = [safe]
    {
        if (safe != nullptr)
            safe->exitModalState (0);
    };
}

} // namespace diligence::Welcome
