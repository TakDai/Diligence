#include "SettingsView.h"

namespace diligence
{

SettingsView::SettingsView (AppCore& c)
    : core (c),
      deviceSelector (c.deviceManager, 0, c.profile.numInputs(), 0, c.profile.numOutputs(),
                      true /*entrées MIDI*/, false, false /*paires stéréo*/, false)
{
    addAndMakeVisible (deviceSelector);

    // --- Carte « Interface » : fréquence et buffer réglés ici, sans le Settings Panel ---
    ifTitle.setText ("INTERFACE AUDIO", juce::dontSendNotification);
    ifTitle.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    rateCaption.setText (fr ("Fréquence"), juce::dontSendNotification);
    bufferCaption.setText ("Buffer", juce::dontSendNotification);
    for (auto* l : { &rateCaption, &bufferCaption, &bufferNote, &dspNote })
    {
        l->setFont (juce::FontOptions (12.0f));
        l->setColour (juce::Label::textColourId, Colours::textDim);
    }
    bufferNote.setJustificationType (juce::Justification::topLeft);
    bufferNote.setMinimumHorizontalScale (1.0f);
    dspNote.setMinimumHorizontalScale (1.0f);
    dspNote.setJustificationType (juce::Justification::topLeft);
    dspNote.setText (fr ("DSP Mixer interne de la TASCAM : Diligence fait tout le traitement lui-même. "
                         "Il doit rester neutre (EQ / comp coupés). Son pilotage direct depuis Diligence est à l'étude : "
                         "le bouton « Diagnostic du pilote » vérifie si le pilote le permet."),
                     juce::dontSendNotification);

    rateBox.onChange = [this]
    {
        if (const int id = rateBox.getSelectedId(); id > 0)
        {
            const auto err = core.setSampleRate ((double) id);
            bufferNote.setText (err, juce::dontSendNotification);
            refreshInterfaceCard();
        }
    };
    bufferBox.onChange = [this]
    {
        if (const int id = bufferBox.getSelectedId(); id > 0)
        {
            const auto err = core.setBufferSize (id);
            refreshInterfaceCard();
            if (err.isNotEmpty())
                bufferNote.setText (err, juce::dontSendNotification);
        }
    };

    asioPanelButton.setTooltip (fr ("Ouvre le panneau du pilote TASCAM (taille de buffer si le pilote l'impose). "
                                    "Diligence suit automatiquement le changement."));
    asioPanelButton.onClick = [this] { core.showDriverPanel(); };

    diagButton.setTooltip (fr ("Liste les fichiers du pilote et ce qu'ils permettent. Le rapport est copié dans le presse-papiers."));
    diagButton.onClick = [this]
    {
        const auto report = core.runDriverDiagnostic();
        juce::SystemClipboard::copyTextToClipboard (report);
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, "Diagnostic du pilote",
            fr ("Rapport copié dans le presse-papiers et enregistré dans :\n")
            + core.getDefaultSessionFile().getSiblingFile ("diagnostic-pilote.txt").getFullPathName()
            + fr ("\n\nCollez-le dans la conversation pour la suite."));
    };

    for (auto* comp : std::initializer_list<juce::Component*> { &ifTitle, &rateCaption, &bufferCaption, &rateBox, &bufferBox,
                                                               &bufferNote, &dspNote, &diagButton })
        addAndMakeVisible (comp);

    saveButton.onClick = [this]
    {
        chooser = std::make_unique<juce::FileChooser> ("Enregistrer la session", juce::File(), "*.json");
        chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting,
                              [this] (const juce::FileChooser& fc)
                              {
                                  if (fc.getResult() != juce::File())
                                      core.saveSession (fc.getResult().withFileExtension ("json"));
                              });
    };

    loadButton.onClick = [this]
    {
        chooser = std::make_unique<juce::FileChooser> ("Ouvrir une session", juce::File(), "*.json");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this] (const juce::FileChooser& fc)
                              {
                                  if (fc.getResult().existsAsFile())
                                  {
                                      core.loadSession (fc.getResult());
                                      refreshMappings();
                                  }
                              });
    };

    juce::String info;
    info << "Profil : " << core.profile.displayName << "  (" << core.profile.numInputs() << fr (" entrées / ")
         << core.profile.numOutputs() << " sorties)\n";
    for (auto& n : core.profile.notes)
        info << "- " << n << "\n";
    profileInfo.setText (info, juce::dontSendNotification);
    profileInfo.setJustificationType (juce::Justification::topLeft);
    profileInfo.setColour (juce::Label::textColourId, Colours::textDim);

    midiTitle.setText (fr ("Liens MIDI  (clic droit sur n'importe quel contrôle -> MIDI Learn)"), juce::dontSendNotification);
    midiTitle.setFont (juce::FontOptions (14.0f, juce::Font::bold));
    midiActivity.setColour (juce::Label::textColourId, Colours::textDim);

    mappingList.setModel (this);
    mappingList.setRowHeight (22);

    modeBox.addItem ("Absolu (potard / fader)", 1);
    modeBox.addItem (fr ("Relatif - complément à 2 (encodeur)"), 2);
    modeBox.addItem ("Relatif - centre 64 (encodeur)", 3);
    modeBox.addItem ("Bascule (bouton)", 4);
    modeBox.addItem (fr ("Momentané (bouton)"), 5);
    modeBox.setEnabled (false);
    modeBox.onChange = [this]
    {
        const int row = mappingList.getSelectedRow();
        if (! juce::isPositiveAndBelow (row, mappings.size()) || modeBox.getSelectedId() == 0)
            return;
        auto m = mappings[row];
        m.mode = (MidiMapper::Mode) (modeBox.getSelectedId() - 1);
        core.midi.addMapping (m);   // remplace le lien du même contrôle
        refreshMappings();
    };

    deleteMapping.setEnabled (false);
    deleteMapping.onClick = [this]
    {
        const int row = mappingList.getSelectedRow();
        if (! juce::isPositiveAndBelow (row, mappings.size()))
            return;
        auto all = core.midi.getMappings();
        core.midi.clearMappings();
        for (int i = 0; i < all.size(); ++i)
            if (i != row)
                core.midi.addMapping (all[i]);
        refreshMappings();
    };

    core.midi.onLearned = [this] (const MidiMapper::Mapping&) { refreshMappings(); };

    for (auto* comp : std::initializer_list<juce::Component*> { &asioPanelButton, &saveButton, &loadButton, &profileInfo,
                                                               &midiTitle, &midiActivity, &mappingList, &modeBox, &deleteMapping })
        addAndMakeVisible (comp);

    refreshMappings();
    refreshInterfaceCard();
    startTimerHz (10);
}

SettingsView::~SettingsView()
{
    core.midi.onLearned = nullptr;
}

void SettingsView::paint (juce::Graphics& g)
{
    g.fillAll (Colours::background);
    g.setColour (Colours::panel);
    g.fillRoundedRectangle (interfaceCard.toFloat(), 6.0f);
    g.setColour (Colours::accent);
    g.fillRoundedRectangle (interfaceCard.toFloat().removeFromLeft (4.0f), 2.0f);
    g.setColour (Colours::panel);
    g.fillRoundedRectangle (getLocalBounds().reduced (8).removeFromRight (getWidth() / 2 - 4).toFloat(), 6.0f);
}

void SettingsView::resized()
{
    auto r = getLocalBounds().reduced (8);
    auto right = r.removeFromRight (getWidth() / 2 - 4).reduced (10);
    r.removeFromRight (8);

    interfaceCard = r.removeFromTop (168);
    {
        auto c = interfaceCard.reduced (16, 10);
        auto head = c.removeFromTop (24);
        diagButton.setBounds (head.removeFromRight (170).reduced (0, 1));
        head.removeFromRight (6);
        asioPanelButton.setBounds (head.removeFromRight (150).reduced (0, 1));
        ifTitle.setBounds (head);
        c.removeFromTop (8);
        auto row = c.removeFromTop (26);
        rateCaption.setBounds (row.removeFromLeft (80));
        rateBox.setBounds (row.removeFromLeft (140));
        row.removeFromLeft (24);
        bufferCaption.setBounds (row.removeFromLeft (60));
        bufferBox.setBounds (row.removeFromLeft (180));
        c.removeFromTop (4);
        bufferNote.setBounds (c.removeFromTop (40));
        dspNote.setBounds (c);
    }
    r.removeFromTop (10);

    auto buttons = r.removeFromTop (28);
    saveButton.setBounds (buttons.removeFromLeft (190));
    buttons.removeFromLeft (6);
    loadButton.setBounds (buttons.removeFromLeft (170));
    r.removeFromTop (6);
    profileInfo.setBounds (r.removeFromBottom (120));
    deviceSelector.setBounds (r);

    midiTitle.setBounds (right.removeFromTop (24));
    midiActivity.setBounds (right.removeFromTop (20));
    auto bottom = right.removeFromBottom (28);
    deleteMapping.setBounds (bottom.removeFromRight (150));
    bottom.removeFromRight (6);
    modeBox.setBounds (bottom);
    right.removeFromBottom (6);
    mappingList.setBounds (right);
}

void SettingsView::refreshInterfaceCard()
{
    rateBox.clear (juce::dontSendNotification);
    bufferBox.clear (juce::dontSendNotification);
    auto* dev = core.deviceManager.getCurrentAudioDevice();
    rateBox.setEnabled (dev != nullptr);
    bufferBox.setEnabled (dev != nullptr);
    if (dev == nullptr)
    {
        bufferNote.setText (fr ("Aucune interface ouverte : choisissez-la ci-dessous."), juce::dontSendNotification);
        return;
    }

    for (auto r : core.getAvailableSampleRates())
        rateBox.addItem (juce::String (r / 1000.0, 1) + " kHz", juce::roundToInt (r));
    rateBox.setSelectedId (juce::roundToInt (dev->getCurrentSampleRate()), juce::dontSendNotification);

    const double sr = dev->getCurrentSampleRate() > 0 ? dev->getCurrentSampleRate() : 48000.0;
    for (auto b : core.getAvailableBufferSizes())
        bufferBox.addItem (juce::String (b) + fr (" éch.  (") + juce::String (1000.0 * b / sr, 1) + " ms)", b);
    bufferBox.setSelectedId (dev->getCurrentBufferSizeSamples(), juce::dontSendNotification);

    if (core.isBufferSizeLockedByDriver())
        bufferNote.setText (fr ("Le pilote n'accepte que cette taille depuis une application. Pour la changer : "
                                "« Panneau du pilote » ; Diligence suit le changement tout seul."),
                            juce::dontSendNotification);
    else
        bufferNote.setText (fr ("Réglé directement dans Diligence (mémorisé avec la session). "
                                "Plus petit = moins de latence, mais plus de risque de craquements."),
                            juce::dontSendNotification);
}

int SettingsView::getNumRows() { return mappings.size(); }

void SettingsView::paintListBoxItem (int row, juce::Graphics& g, int width, int height, bool selected)
{
    if (! juce::isPositiveAndBelow (row, mappings.size()))
        return;

    const auto& m = mappings.getReference (row);
    if (selected)
        g.fillAll (Colours::accent.withAlpha (0.3f));

    auto* p = core.params.find (m.paramId);
    g.setColour (Colours::text);
    g.setFont (juce::FontOptions (13.0f));
    g.drawText (MidiMapper::describe (m), 6, 0, width / 2 - 8, height, juce::Justification::centredLeft);
    g.drawText (p != nullptr ? p->name + "  (" + p->getDisplayText() + ")" : m.paramId,
                width / 2, 0, width / 2 - 6, height, juce::Justification::centredLeft);
}

void SettingsView::selectedRowsChanged (int row)
{
    const bool valid = juce::isPositiveAndBelow (row, mappings.size());
    modeBox.setEnabled (valid);
    deleteMapping.setEnabled (valid);
    if (valid)
        modeBox.setSelectedId ((int) mappings[row].mode + 1, juce::dontSendNotification);
}

void SettingsView::refreshMappings()
{
    mappings = core.midi.getMappings();
    mappingList.updateContent();
    mappingList.repaint();
    selectedRowsChanged (mappingList.getSelectedRow());
}

void SettingsView::timerCallback()
{
    juce::String s = "Dernier message MIDI : " + core.midi.getLastMessageDescription();
    if (core.midi.isLearning())
        s = fr ("MIDI Learn actif : bougez un contrôle pour ") + core.params.get (core.midi.getLearningParamId()).name;
    midiActivity.setText (s, juce::dontSendNotification);
    asioPanelButton.setEnabled (core.hasDriverPanel());

    // l'interface a changé (autre buffer choisi dans le panneau du pilote, débranchement…)
    juce::String key;
    if (auto* dev = core.deviceManager.getCurrentAudioDevice())
        key << dev->getName() << dev->getCurrentSampleRate() << "/" << dev->getCurrentBufferSizeSamples();
    if (key != lastDeviceKey)
    {
        lastDeviceKey = key;
        refreshInterfaceCard();
    }
    mappingList.repaint();
}

} // namespace diligence
