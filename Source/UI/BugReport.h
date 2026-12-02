#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "../Core/AppCore.h"
#include "../Core/Text.h"
#include "../Bridge/MatrixEngine.h"
#include "Controls.h"

namespace diligence::BugReport
{

inline juce::String buildDiagnostics (AppCore& core)
{
    juce::String s;
    s << "### Informations système\n"
      << "- **Version** : Diligence v" << JUCE_APPLICATION_VERSION_STRING << "\n"
      << "- **OS** : " << juce::SystemStats::getOperatingSystemName() << "\n";

    if (auto* dev = core.deviceManager.getCurrentAudioDevice())
    {
        s << "- **Interface audio** : " << core.deviceManager.getCurrentAudioDeviceType()
          << " / " << dev->getName()
          << " (" << juce::String (dev->getCurrentSampleRate(), 0) << " Hz, buffer "
          << dev->getCurrentBufferSizeSamples() << ", "
          << dev->getActiveInputChannels().countNumberOfSetBits() << " in / "
          << dev->getActiveOutputChannels().countNumberOfSetBits() << " out)\n";
    }
    else
    {
        s << "- **Interface audio** : aucune\n";
    }

    s << "- **VB-Matrix** : " << MatrixEngine::describe() << "\n";

    const auto logFile = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                             .getChildFile ("Diligence").getChildFile ("diligence.log");
    if (logFile.existsAsFile())
    {
        auto lines = juce::StringArray::fromLines (logFile.loadFileAsString());
        const int keep = 25;
        if (lines.size() > keep)
            lines.removeRange (0, lines.size() - keep);
        s << "\n### Dernières lignes du journal (`diligence.log`)\n```text\n"
          << lines.joinIntoString ("\n").trim() << "\n```\n";
    }
    return s;
}

inline juce::String buildGitHubIssueUrl (const juce::String& title,
                                         const juce::String& description,
                                         const juce::String& diagnostics)
{
    juce::String body;
    body << "### Description du problème\n"
         << (description.trim().isNotEmpty() ? description.trim() : fr ("_(à préciser)_")) << "\n";
    if (diagnostics.isNotEmpty())
        body << "\n" << diagnostics;

    if (body.length() > 4500)
        body = body.substring (0, 4460) + "\n```\n_(journal tronqué — rapport complet copié dans le presse-papiers)_";

    const auto encTitle = juce::URL::addEscapeChars (title.trim().isNotEmpty() ? title.trim() : fr ("Bug Diligence"), true);
    const auto encBody  = juce::URL::addEscapeChars (body, true);
    return "https://github.com/TakDai/Diligence/issues/new?labels=bug&title=" + encTitle + "&body=" + encBody;
}

class DialogContent : public juce::Component
{
public:
    explicit DialogContent (AppCore& c) : core (c)
    {
        titleLabel.setText (fr ("Titre du bug"), juce::dontSendNotification);
        titleLabel.setFont (juce::FontOptions (12.5f, juce::Font::bold));
        addAndMakeVisible (titleLabel);

        titleEdit.setTextToShowWhenEmpty (fr ("Ex. : Le son du navigateur ne sort pas dans le casque"), Colours::textDim);
        addAndMakeVisible (titleEdit);

        descLabel.setText (fr ("Description & étapes pour reproduire"), juce::dontSendNotification);
        descLabel.setFont (juce::FontOptions (12.5f, juce::Font::bold));
        addAndMakeVisible (descLabel);

        descEdit.setMultiLine (true, true);
        descEdit.setReturnKeyStartsNewLine (true);
        descEdit.setTextToShowWhenEmpty (fr ("Décrivez ce que vous faisiez et ce qui ne fonctionne pas…"), Colours::textDim);
        addAndMakeVisible (descEdit);

        includeLogs.setToggleState (true, juce::dontSendNotification);
        addAndMakeVisible (includeLogs);

        hint.setFont (juce::FontOptions (11.5f));
        hint.setColour (juce::Label::textColourId, Colours::textDim);
        hint.setText (fr ("Ouvre GitHub avec le rapport pré-rempli (il suffit ensuite de cliquer « Create »)."),
                      juce::dontSendNotification);
        addAndMakeVisible (hint);

        sendButton.setColour (juce::TextButton::buttonColourId, Colours::accent);
        sendButton.onClick = [this]
        {
            const auto diag = includeLogs.getToggleState() ? buildDiagnostics (core) : juce::String();
            const auto fullReport = "# " + titleEdit.getText().trim() + "\n\n" + descEdit.getText().trim() + "\n\n" + diag;
            juce::SystemClipboard::copyTextToClipboard (fullReport);
            const auto url = buildGitHubIssueUrl (titleEdit.getText(), descEdit.getText(), diag);
            juce::URL (url).launchInDefaultBrowser();
            if (auto* dw = findParentComponentOfClass<juce::DialogWindow>())
                dw->exitModalState (1);
        };
        addAndMakeVisible (sendButton);

        copyButton.onClick = [this]
        {
            const auto diag = includeLogs.getToggleState() ? buildDiagnostics (core) : juce::String();
            const auto fullReport = "# " + titleEdit.getText().trim() + "\n\n" + descEdit.getText().trim() + "\n\n" + diag;
            juce::SystemClipboard::copyTextToClipboard (fullReport);
            hint.setText (fr ("Rapport complet copié dans le presse-papiers !"), juce::dontSendNotification);
        };
        addAndMakeVisible (copyButton);

        cancelButton.onClick = [this]
        {
            if (auto* dw = findParentComponentOfClass<juce::DialogWindow>())
                dw->exitModalState (0);
        };
        addAndMakeVisible (cancelButton);

        setSize (540, 390);
    }

    void paint (juce::Graphics& g) override { g.fillAll (Colours::background); }

    void resized() override
    {
        auto r = getLocalBounds().reduced (18, 14);
        titleLabel.setBounds (r.removeFromTop (20));
        titleEdit.setBounds (r.removeFromTop (28));
        r.removeFromTop (10);
        descLabel.setBounds (r.removeFromTop (20));
        descEdit.setBounds (r.removeFromTop (160));
        r.removeFromTop (10);
        includeLogs.setBounds (r.removeFromTop (26));
        hint.setBounds (r.removeFromTop (22));
        r.removeFromTop (12);
        auto btns = r.removeFromBottom (32);
        sendButton.setBounds (btns.removeFromRight (170));
        btns.removeFromRight (8);
        copyButton.setBounds (btns.removeFromRight (140));
        btns.removeFromRight (8);
        cancelButton.setBounds (btns.removeFromRight (96));
    }

private:
    AppCore& core;
    juce::Label titleLabel, descLabel, hint;
    juce::TextEditor titleEdit, descEdit;
    juce::ToggleButton includeLogs { fr ("Inclure les infos système et les dernières lignes du journal (diligence.log)") };
    juce::TextButton sendButton { fr ("Envoyer sur GitHub") };
    juce::TextButton copyButton { fr ("Copier le rapport") };
    juce::TextButton cancelButton { "Annuler" };
};

inline void openDialog (AppCore& core)
{
    juce::DialogWindow::LaunchOptions opt;
    opt.content.setOwned (new DialogContent (core));
    opt.dialogTitle = fr ("Signaler un bug — GitHub");
    opt.dialogBackgroundColour = Colours::background;
    opt.escapeKeyTriggersCloseButton = true;
    opt.useNativeTitleBar = true;
    opt.resizable = false;
    opt.launchAsync();
}

} // namespace diligence::BugReport
