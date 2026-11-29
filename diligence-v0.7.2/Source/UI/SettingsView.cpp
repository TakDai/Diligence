#include "SettingsView.h"
#include "Tray.h"

namespace diligence
{

namespace
{
    const char* sectionNames[] = { "Interface audio", "Entrées / sorties Windows", "Contrôleurs MIDI", "Plugins VST3", "Session", "TASCAM US-16x08" };
    const char* sectionTitles[] = {
        "INTERFACE AUDIO",
        "ENTRÉES / SORTIES WINDOWS",
        "CONTRÔLEURS MIDI",
        "PLUGINS VST3",
        "SESSION",
        "TASCAM US-16x08",
    };
    const char* sectionHelp[] = {
        "Le pilote et l'interface qu'utilise Diligence. Avec la TASCAM : type ASIO, périphérique « US-16x08 ». "
        "Plus le buffer est petit, plus la latence est faible (mais gare aux craquements).",
        "Ce qui remplace VB-Matrix : le son d'une appli ou d'un périphérique Windows entre dans la matrice (IN 1-8), "
        "et la matrice peut sortir vers n'importe quel périphérique Windows (OUT 1-8). VB-Cable est branché sur OUT 1 au premier lancement : "
        "dans Discord / OBS, choisissez le micro « CABLE Output ».",
        "Tous les contrôleurs MIDI branchés (Oxygen 49, contrôleur DIY…). Pour lier un contrôle : clic droit sur un fader, "
        "un potard ou un bouton de Diligence → MIDI Learn, puis bougez le contrôle physique.",
        "Les plugins VST3 installés sur le PC deviennent des effets à ajouter sur n'importe quelle piste "
        "(bouton FX des tranches de la console). Lancez une recherche après avoir installé un nouveau plugin.",
        "La session (réglages, routage, liens MIDI, interface) est enregistrée automatiquement toutes les minutes et à la fermeture. "
        "Vous pouvez aussi garder plusieurs configurations dans des fichiers.",
        "Profil de l'interface et état du DSP interne de la TASCAM.",
    };
}

juce::Label& SettingsView::makeLabel (const juce::String& text, int section, float size, bool bold, bool dim)
{
    auto* l = labels.add (new juce::Label ({}, text));
    l->setFont (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain));
    l->setColour (juce::Label::textColourId, dim ? Colours::textDim : Colours::text);
    l->setJustificationType (juce::Justification::topLeft);
    l->setMinimumHorizontalScale (1.0f);
    return add (*l, section);
}

SettingsView::SettingsView (AppCore& c) : core (c), ioPanel (c)
{
    // ---- menu de gauche ----
    for (int i = 0; i < numSections; ++i)
    {
        auto* b = navButtons.add (new juce::TextButton (fr (sectionNames[i])));
        b->getProperties().set ("sidenav", true);
        b->onClick = [this, i] { showSection (i); };
        addAndMakeVisible (b);
    }

    // titres et aides de chaque section
    for (int i = 0; i < numSections; ++i)
    {
        makeLabel (fr (sectionTitles[i]), i, 18.0f, true).setComponentID ("title");
        makeLabel (fr (sectionHelp[i]), i, 12.5f, false, true).setComponentID ("help");
    }

    // ---- 1. Interface audio ----
    typeCaption   = &makeLabel ("Pilote", audio, 13.0f, true);
    outCaption    = &makeLabel (fr ("Périphérique"), audio, 13.0f, true);
    inCaption     = &makeLabel (fr ("Entrée"), audio, 13.0f, true);
    rateCaption   = &makeLabel (fr ("Fréquence"), audio, 13.0f, true);
    bufferCaption = &makeLabel ("Buffer", audio, 13.0f, true);
    for (auto* b : { &typeBox, &inBox, &outBox, &rateBox, &bufferBox })
        add (*b, audio);
    for (auto* l : { &audioStatus, &bufferNote })
    {
        l->setFont (juce::FontOptions (12.5f));
        l->setColour (juce::Label::textColourId, Colours::textDim);
        l->setJustificationType (juce::Justification::topLeft);
        l->setMinimumHorizontalScale (1.0f);
        add (*l, audio);
    }
    add (findTascamButton, audio);
    add (asioPanelButton, audio);

    typeBox.onChange = [this]
    {
        const auto t = typeBox.getText();
        if (t.isNotEmpty() && t != core.deviceManager.getCurrentAudioDeviceType())
            core.deviceManager.setCurrentAudioDeviceType (t, true);
        refreshAudio();
    };
    outBox.onChange = [this]
    {
        auto* type = core.deviceManager.getCurrentDeviceTypeObject();
        const bool separate = type != nullptr && type->hasSeparateInputsAndOutputs();
        applyDevice (separate ? inBox.getText() : outBox.getText(), outBox.getText());
    };
    inBox.onChange = [this] { applyDevice (inBox.getText(), outBox.getText()); };
    rateBox.onChange = [this]
    {
        if (const int id = rateBox.getSelectedId(); id > 0)
            bufferNote.setText (core.setSampleRate ((double) id), juce::dontSendNotification);
        lastDeviceKey.clear();
    };
    bufferBox.onChange = [this]
    {
        if (const int id = bufferBox.getSelectedId(); id > 0)
        {
            const auto err = core.setBufferSize (id);
            lastDeviceKey.clear();
            refreshAudio();
            if (err.isNotEmpty())
                bufferNote.setText (err, juce::dontSendNotification);
        }
    };
    findTascamButton.onClick = [this]
    {
        const bool ok = core.connectProfileDevice();
        refreshAudio();
        if (! ok)
            bufferNote.setText (fr ("TASCAM non trouvée : vérifiez qu'elle est branchée et que son pilote est installé, "
                                    "puis choisissez-la à la main ci-dessus (pilote ASIO)."),
                                juce::dontSendNotification);
    };
    asioPanelButton.setTooltip (fr ("Ouvre le petit panneau du pilote (buffer quand le pilote l'impose). Diligence suit le changement tout seul."));
    asioPanelButton.onClick = [this] { core.showDriverPanel(); };

    // ---- 2. Entrées / sorties Windows ----
    ioViewport.setViewedComponent (&ioPanel, false);
    ioViewport.setScrollBarsShown (true, false);
    add (ioViewport, external);

    // ---- 3. MIDI ----
    midiInputsTitle = &makeLabel (fr ("ENTRÉES MIDI ACTIVES"), midiSection, 12.0f, true, true);
    mappingTitle = &makeLabel (fr ("LIENS MIDI  (contrôle physique → paramètre)"), midiSection, 12.0f, true, true);
    midiActivity.setFont (juce::FontOptions (12.5f));
    midiActivity.setColour (juce::Label::textColourId, Colours::learn);
    add (midiActivity, midiSection);
    mappingList.setModel (this);
    mappingList.setRowHeight (24);
    mappingList.setColour (juce::ListBox::outlineColourId, Colours::border);
    mappingList.setOutlineThickness (1);
    add (mappingList, midiSection);

    modeBox.addItem ("Absolu (potard / fader)", 1);
    modeBox.addItem (fr ("Relatif - complément à 2 (encodeur)"), 2);
    modeBox.addItem ("Relatif - centre 64 (encodeur)", 3);
    modeBox.addItem ("Bascule (bouton)", 4);
    modeBox.addItem (fr ("Momentané (bouton)"), 5);
    modeBox.setTextWhenNothingSelected (fr ("Mode du lien sélectionné"));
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
    add (modeBox, midiSection);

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
    add (deleteMapping, midiSection);
    core.midi.onLearned = [this] (const MidiMapper::Mapping&) { refreshMappings(); };

    // ---- 4. Plugins VST3 ----
    pluginCount.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    foldersCaption.setText (fr ("Dossiers parcourus (un par ligne)"), juce::dontSendNotification);
    foldersCaption.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    foldersEditor.setMultiLine (true, false);
    foldersEditor.setReturnKeyStartsNewLine (true);
    foldersEditor.setText (core.getPluginHost().getSearchFolders().joinIntoString ("\n"), false);
    foldersEditor.onFocusLost = [this]
    {
        juce::StringArray f;
        f.addLines (foldersEditor.getText());
        f.trim();
        f.removeEmptyStrings();
        core.getPluginHost().setSearchFolders (f);
    };
    pluginListText.setMultiLine (true, false);
    pluginListText.setReadOnly (true);
    pluginListText.setCaretVisible (false);
    for (auto* comp : std::initializer_list<juce::Component*> { &pluginCount, &foldersCaption, &foldersEditor, &scanButton,
                                                                &addFolderButton, &addFileButton, &pluginListText })
        add (*comp, plugins);

    scanButton.onClick = [this]
    {
        if (foldersEditor.onFocusLost) foldersEditor.onFocusLost();
        scanPluginsWithProgress (core, [safe = juce::Component::SafePointer<SettingsView> (this)] { if (safe != nullptr) safe->refreshPlugins(); });
    };
    addFolderButton.onClick = [this]
    {
        chooser = std::make_unique<juce::FileChooser> (fr ("Dossier de plugins VST3"), juce::File(), juce::String());
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                              [this] (const juce::FileChooser& fc)
                              {
                                  if (! fc.getResult().isDirectory())
                                      return;
                                  auto f = core.getPluginHost().getSearchFolders();
                                  f.addIfNotAlreadyThere (fc.getResult().getFullPathName());
                                  core.getPluginHost().setSearchFolders (f);
                                  refreshPlugins();
                              });
    };
    addFileButton.onClick = [this]
    {
        chooser = std::make_unique<juce::FileChooser> (fr ("Choisir un plugin VST3"), juce::File(), "*.vst3");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles
                                  | juce::FileBrowserComponent::canSelectDirectories,
                              [this] (const juce::FileChooser& fc)
                              {
                                  if (fc.getResult() == juce::File())
                                      return;
                                  const auto err = core.getPluginHost().addFile (fc.getResult());
                                  if (err.isNotEmpty())
                                      juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Plugins VST3", err);
                                  refreshPlugins();
                              });
    };
    refreshPlugins();

    // ---- 5. Session ----
    sessionInfo.setFont (juce::FontOptions (13.0f));
    sessionInfo.setJustificationType (juce::Justification::topLeft);
    sessionInfo.setText (fr ("Fichier de la session automatique :\n") + AppCore::getDefaultSessionFile().getFullPathName(),
                         juce::dontSendNotification);
    add (sessionInfo, session);
    add (saveButton, session);
    add (loadButton, session);
    add (revealButton, session);
    add (infoViewToggle, session);
    infoViewToggle.setToggleState (core.isInfoViewEnabled(), juce::dontSendNotification);
    infoViewToggle.onClick = [this]
    {
        core.setInfoViewEnabled (infoViewToggle.getToggleState());
        showSection (current);
    };
    add (trayMinToggle, session);
    add (trayCloseToggle, session);
    add (autoStartToggle, session);
    trayMinToggle.setToggleState (core.isTrayOnMinimise(), juce::dontSendNotification);
    trayCloseToggle.setToggleState (core.isTrayOnClose(), juce::dontSendNotification);
    autoStartToggle.setToggleState (Tray::isStartWithWindows(), juce::dontSendNotification);
    trayMinToggle.onClick   = [this] { core.setTrayOnMinimise (trayMinToggle.getToggleState()); };
    trayCloseToggle.onClick = [this] { core.setTrayOnClose (trayCloseToggle.getToggleState()); };
    autoStartToggle.onClick = [this] { Tray::setStartWithWindows (autoStartToggle.getToggleState()); };
   #if ! JUCE_WINDOWS
    autoStartToggle.setEnabled (false);
   #endif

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
                                      ioPanel.refreshLists();
                                  }
                              });
    };
    revealButton.onClick = [] { AppCore::getDefaultSessionFile().getParentDirectory().startAsProcess(); };

    // ---- 5. TASCAM ----
    juce::String info;
    info << core.profile.displayName << "  :  " << core.profile.numInputs() << fr (" entrées, ")
         << core.profile.numOutputs() << " sorties\n\n";
    for (auto& n : core.profile.notes)
        info << "-  " << n << "\n";
    profileInfo.setText (info, juce::dontSendNotification);
    dspNote.setText (fr ("DSP Mixer interne : Diligence fait tout le traitement (EQ, compresseur, mixage, routage) dans le PC. "
                         "Le DSP de la TASCAM doit donc rester neutre. Son pilotage direct depuis Diligence dépend du pilote : "
                         "le diagnostic ci-dessous vérifie si c'est possible. Collez son rapport dans la conversation."),
                     juce::dontSendNotification);
    for (auto* l : { &profileInfo, &dspNote })
    {
        l->setFont (juce::FontOptions (13.0f));
        l->setJustificationType (juce::Justification::topLeft);
        l->setMinimumHorizontalScale (1.0f);
        add (*l, tascam);
    }
    dspNote.setColour (juce::Label::textColourId, Colours::solo);
    add (diagButton, tascam);
    add (asioPanelButton2, tascam);
    asioPanelButton2.onClick = [this] { core.showDriverPanel(); };
    diagButton.onClick = [this]
    {
        const auto report = core.runDriverDiagnostic();
        juce::SystemClipboard::copyTextToClipboard (report);
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, "Diagnostic du pilote",
            fr ("Rapport copié dans le presse-papiers et enregistré dans :\n")
            + AppCore::getDefaultSessionFile().getSiblingFile ("diagnostic-pilote.txt").getFullPathName()
            + fr ("\n\nCollez-le dans la conversation pour la suite."));
    };

    refreshMidiInputs();
    refreshMappings();
    refreshAudio();
    showSection (audio);
    startTimerHz (10);
}

SettingsView::~SettingsView()
{
    core.midi.onLearned = nullptr;
}

void SettingsView::showSection (int index)
{
    current = juce::jlimit (0, numSections - 1, index);
    for (int i = 0; i < navButtons.size(); ++i)
        navButtons[i]->setToggleState (i == current, juce::dontSendNotification);
    for (int s = 0; s < numSections; ++s)
        for (auto* comp : sectionComps[(size_t) s])
            comp->setVisible (s == current && (comp->getComponentID() != "help" || core.isInfoViewEnabled()));
    for (auto* t : midiInputToggles)
        t->setVisible (current == midiSection);
    if (current == external)
        ioPanel.refreshLists();
    if (current == midiSection)
        refreshMidiInputs();
    repaint();
}

//==============================================================================
void SettingsView::applyDevice (const juce::String& inputName, const juce::String& outputName)
{
    auto setup = core.deviceManager.getAudioDeviceSetup();
    if (setup.inputDeviceName == inputName && setup.outputDeviceName == outputName)
        return;
    setup.inputDeviceName = inputName;
    setup.outputDeviceName = outputName;
    setup.useDefaultInputChannels = setup.useDefaultOutputChannels = false;
    setup.inputChannels.setRange (0, 32, true);
    setup.outputChannels.setRange (0, 32, true);
    const auto err = core.deviceManager.setAudioDeviceSetup (setup, true);
    lastDeviceKey.clear();
    refreshAudio();
    if (err.isNotEmpty())
        bufferNote.setText (err, juce::dontSendNotification);
}

void SettingsView::refreshAudio()
{
    auto& dm = core.deviceManager;
    typeBox.clear (juce::dontSendNotification);
    int id = 1;
    for (auto* t : dm.getAvailableDeviceTypes())
    {
        typeBox.addItem (t->getTypeName(), id);
        if (t->getTypeName() == dm.getCurrentAudioDeviceType())
            typeBox.setSelectedId (id, juce::dontSendNotification);
        ++id;
    }

    auto* type = dm.getCurrentDeviceTypeObject();
    const bool separate = type != nullptr && type->hasSeparateInputsAndOutputs();
    const auto setup = dm.getAudioDeviceSetup();
    outCaption->setText (separate ? "Sortie" : fr ("Périphérique"), juce::dontSendNotification);
    inBox.setVisible (separate && current == audio);
    inCaption->setVisible (separate && current == audio);

    auto fill = [] (juce::ComboBox& box, const juce::StringArray& names, const juce::String& selected)
    {
        box.clear (juce::dontSendNotification);
        for (int i = 0; i < names.size(); ++i)
            box.addItem (names[i], i + 1);
        box.setSelectedId (names.indexOf (selected) + 1, juce::dontSendNotification);
        box.setTextWhenNothingSelected (names.isEmpty() ? fr ("(aucun périphérique trouvé)") : fr ("Choisir…"));
    };
    if (type != nullptr)
    {
        type->scanForDevices();
        fill (outBox, type->getDeviceNames (false), setup.outputDeviceName);
        fill (inBox, type->getDeviceNames (true), setup.inputDeviceName);
    }

    rateBox.clear (juce::dontSendNotification);
    bufferBox.clear (juce::dontSendNotification);
    auto* dev = dm.getCurrentAudioDevice();
    rateBox.setEnabled (dev != nullptr);
    bufferBox.setEnabled (dev != nullptr);
    asioPanelButton.setEnabled (core.hasDriverPanel());
    asioPanelButton2.setEnabled (core.hasDriverPanel());

    if (dev == nullptr)
    {
        audioStatus.setText (fr ("Aucune interface ouverte. Cliquez « Rechercher la TASCAM » ou choisissez le pilote et le périphérique."),
                             juce::dontSendNotification);
        audioStatus.setColour (juce::Label::textColourId, Colours::mute);
        bufferNote.setText ({}, juce::dontSendNotification);
        return;
    }

    for (auto r : core.getAvailableSampleRates())
        rateBox.addItem (juce::String (r / 1000.0, 1) + " kHz", juce::roundToInt (r));
    rateBox.setSelectedId (juce::roundToInt (dev->getCurrentSampleRate()), juce::dontSendNotification);

    const double sr = dev->getCurrentSampleRate() > 0 ? dev->getCurrentSampleRate() : 48000.0;
    for (auto b : core.getAvailableBufferSizes())
        bufferBox.addItem (juce::String (b) + fr (" échantillons  (") + juce::String (1000.0 * b / sr, 1) + " ms)", b);
    bufferBox.setSelectedId (dev->getCurrentBufferSizeSamples(), juce::dontSendNotification);

    const int bs = dev->getCurrentBufferSizeSamples();
    const double ms = 1000.0 * (dev->getInputLatencyInSamples() + dev->getOutputLatencyInSamples() + bs) / sr;
    audioStatus.setText ((core.isProfileDeviceActive() ? fr ("TASCAM active.  ") : fr ("Interface active.  "))
                         + juce::String (dev->getActiveInputChannels().countNumberOfSetBits()) + fr (" entrées, ")
                         + juce::String (dev->getActiveOutputChannels().countNumberOfSetBits()) + fr (" sorties.  Latence aller-retour ≈ ")
                         + juce::String (ms, 1) + " ms.",
                         juce::dontSendNotification);
    audioStatus.setColour (juce::Label::textColourId, core.isProfileDeviceActive() ? Colours::on : Colours::solo);

    if (core.isBufferSizeLockedByDriver())
        bufferNote.setText (fr ("Le pilote n'accepte que cette taille depuis une application. Pour la changer : « Panneau du pilote » ; "
                                "Diligence suit le changement tout seul."),
                            juce::dontSendNotification);
    else
        bufferNote.setText (fr ("Mémorisé avec la session. 64 ou 128 échantillons conviennent en général."), juce::dontSendNotification);
}

void SettingsView::refreshMidiInputs()
{
    const auto devices = juce::MidiInput::getAvailableDevices();
    juce::StringArray ids;
    for (auto& d : devices) ids.add (d.identifier);
    if (ids == midiInputIds && midiInputToggles.size() == ids.size())
    {
        for (int i = 0; i < ids.size(); ++i)
            midiInputToggles[i]->setToggleState (core.deviceManager.isMidiInputDeviceEnabled (ids[i]), juce::dontSendNotification);
        return;
    }

    midiInputToggles.clear();
    midiInputIds = ids;
    for (auto& d : devices)
    {
        auto* t = midiInputToggles.add (new juce::ToggleButton (d.name));
        t->setColour (juce::ToggleButton::textColourId, Colours::text);
        t->setColour (juce::ToggleButton::tickColourId, Colours::on);
        t->setToggleState (core.deviceManager.isMidiInputDeviceEnabled (d.identifier), juce::dontSendNotification);
        const auto id = d.identifier;
        t->onClick = [this, t, id] { core.deviceManager.setMidiInputDeviceEnabled (id, t->getToggleState()); };
        addChildComponent (t);
        t->setVisible (current == midiSection);
    }
    resized();
}

//==============================================================================
void SettingsView::paint (juce::Graphics& g)
{
    paintTexture (g, getLocalBounds(), Colours::background);

    // menu de gauche
    auto nav = getLocalBounds().removeFromLeft (230);
    g.setColour (Colours::panel);
    g.fillRect (nav);
    g.setColour (Colours::border);
    g.drawVerticalLine (nav.getRight() - 1, 0.0f, (float) getHeight());
    g.setColour (Colours::textDim);
    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    g.drawText (fr ("PARAMÈTRES"), nav.reduced (16, 0).withHeight (40), juce::Justification::centredLeft);

    // cadres des formulaires
    g.setColour (Colours::border);
    g.drawHorizontalLine (content.getY() + 62, (float) content.getX(), (float) content.getRight());

    if (current == midiSection && midiInputToggles.isEmpty())
    {
        g.setColour (Colours::textDim);
        g.setFont (juce::FontOptions (12.5f));
        g.drawText (fr ("Aucune entrée MIDI détectée : branchez le contrôleur puis revenez sur cette page."),
                    content.getX(), midiInputsTitle->getBottom() + 4, content.getWidth(), 22, juce::Justification::centredLeft);
    }
}

void SettingsView::resized()
{
    auto r = getLocalBounds();
    auto nav = r.removeFromLeft (230);
    nav.removeFromTop (40);
    for (auto* b : navButtons)
        b->setBounds (nav.removeFromTop (38));

    content = r.reduced (28, 18).withWidth (juce::jmin (960, r.getWidth() - 56));

    // titre + aide de chaque section (tous au même endroit)
    for (int s = 0; s < numSections; ++s)
        for (auto* comp : sectionComps[(size_t) s])
        {
            if (comp->getComponentID() == "title") comp->setBounds (content.withHeight (28));
            if (comp->getComponentID() == "help")  comp->setBounds (content.withTrimmedTop (28).withHeight (32));
        }

    auto body = content.withTrimmedTop (76);

    // 1. Interface audio : formulaire libellé / contrôle
    {
        auto a = body;
        auto row = [&a] (juce::Label* cap, juce::Component& ctl, int ctlW = 420)
        {
            auto line = a.removeFromTop (30);
            cap->setBounds (line.removeFromLeft (150).withTrimmedTop (6));
            ctl.setBounds (line.removeFromLeft (ctlW));
            a.removeFromTop (8);
            return line;
        };
        auto line = row (typeCaption, typeBox, 220);
        line.removeFromLeft (12);
        findTascamButton.setBounds (line.removeFromLeft (190));
        row (outCaption, outBox);
        if (inBox.isVisible() || ! inCaption->isVisible())
            row (inCaption, inBox);
        a.removeFromTop (6);
        row (rateCaption, rateBox, 220);
        line = row (bufferCaption, bufferBox, 220);
        line.removeFromLeft (12);
        asioPanelButton.setBounds (line.removeFromLeft (170));
        bufferNote.setBounds (a.removeFromTop (40).withTrimmedLeft (150));
        a.removeFromTop (8);
        audioStatus.setBounds (a.removeFromTop (40).withTrimmedLeft (150));
    }

    // 2. Entrées / sorties Windows
    ioViewport.setBounds (body.withWidth (juce::jmin (body.getWidth(), 620)));
    ioPanel.setSize (ioViewport.getWidth() - ioViewport.getScrollBarThickness(), ioPanel.getIdealHeight());

    // 3. MIDI
    {
        auto m = body;
        midiInputsTitle->setBounds (m.removeFromTop (20));
        for (auto* t : midiInputToggles)
            t->setBounds (m.removeFromTop (26).withWidth (420));
        if (midiInputToggles.isEmpty())
            m.removeFromTop (26);
        m.removeFromTop (16);
        mappingTitle->setBounds (m.removeFromTop (20));
        midiActivity.setBounds (m.removeFromTop (22));
        auto bottom = m.removeFromBottom (30);
        deleteMapping.setBounds (bottom.removeFromRight (160));
        bottom.removeFromRight (8);
        modeBox.setBounds (bottom.removeFromRight (300));
        m.removeFromBottom (8);
        mappingList.setBounds (m);
    }

    // 4. Plugins VST3
    {
        auto p = body;
        pluginCount.setBounds (p.removeFromTop (24));
        p.removeFromTop (6);
        foldersCaption.setBounds (p.removeFromTop (22));
        foldersEditor.setBounds (p.removeFromTop (70).withWidth (juce::jmin (p.getWidth(), 760)));
        p.removeFromTop (8);
        auto line = p.removeFromTop (30);
        scanButton.setBounds (line.removeFromLeft (200));
        line.removeFromLeft (8);
        addFolderButton.setBounds (line.removeFromLeft (190));
        line.removeFromLeft (8);
        addFileButton.setBounds (line.removeFromLeft (210));
        p.removeFromTop (14);
        pluginListText.setBounds (p.withWidth (juce::jmin (p.getWidth(), 760)));
    }

    // 5. Session
    {
        auto s = body;
        sessionInfo.setBounds (s.removeFromTop (44));
        s.removeFromTop (8);
        auto line = s.removeFromTop (30);
        saveButton.setBounds (line.removeFromLeft (190));
        line.removeFromLeft (8);
        loadButton.setBounds (line.removeFromLeft (190));
        line.removeFromLeft (8);
        revealButton.setBounds (line.removeFromLeft (170));
        s.removeFromTop (24);
        infoViewToggle.setBounds (s.removeFromTop (28).withWidth (760));
        s.removeFromTop (16);
        trayMinToggle.setBounds (s.removeFromTop (28).withWidth (760));
        trayCloseToggle.setBounds (s.removeFromTop (28).withWidth (760));
        autoStartToggle.setBounds (s.removeFromTop (28).withWidth (760));
    }

    // 6. TASCAM
    {
        auto t = body;
        profileInfo.setBounds (t.removeFromTop (160));
        t.removeFromTop (8);
        dspNote.setBounds (t.removeFromTop (56));
        t.removeFromTop (8);
        auto line = t.removeFromTop (30);
        diagButton.setBounds (line.removeFromLeft (200));
        line.removeFromLeft (8);
        asioPanelButton2.setBounds (line.removeFromLeft (170));
    }
}

void SettingsView::refreshPlugins()
{
    auto types = core.getPluginHost().list.getTypes();
    std::sort (types.begin(), types.end(), [] (const auto& a, const auto& b)
               { return a.manufacturerName.compareIgnoreCase (b.manufacturerName) < 0
                        || (a.manufacturerName == b.manufacturerName && a.name.compareIgnoreCase (b.name) < 0); });
    pluginCount.setText (types.isEmpty() ? fr ("Aucun plugin VST3 connu pour l'instant : lancez une recherche.")
                                         : juce::String (types.size()) + fr (" plugin(s) VST3 connu(s)"), juce::dontSendNotification);
    juce::StringArray lines;
    for (auto& t : types)
        lines.add (t.manufacturerName + juce::String (juce::CharPointer_UTF8 ("  \xc2\xb7  ")) + t.name);
    pluginListText.setText (lines.joinIntoString ("\n"), false);
    foldersEditor.setText (core.getPluginHost().getSearchFolders().joinIntoString ("\n"), false);
}

//==============================================================================
int SettingsView::getNumRows() { return mappings.size(); }

void SettingsView::paintListBoxItem (int row, juce::Graphics& g, int width, int height, bool selected)
{
    if (! juce::isPositiveAndBelow (row, mappings.size()))
        return;

    const auto& m = mappings.getReference (row);
    g.fillAll (selected ? Colours::accent.withAlpha (0.3f) : (row % 2 ? Colours::panel : Colours::panel.darker (0.15f)));

    auto* p = core.params.find (m.paramId);
    g.setColour (Colours::text);
    g.setFont (juce::FontOptions (13.0f));
    g.drawText (MidiMapper::describe (m), 10, 0, width / 2 - 14, height, juce::Justification::centredLeft);
    g.setColour (Colours::textDim);
    g.drawText (fr ("→"), width / 2 - 14, 0, 20, height, juce::Justification::centred);
    g.setColour (Colours::text);
    g.drawText (p != nullptr ? p->name + "  (" + p->getDisplayText() + ")" : m.paramId,
                width / 2 + 10, 0, width / 2 - 16, height, juce::Justification::centredLeft);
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

    // l'interface a changé (buffer changé dans le panneau du pilote, débranchement…)
    juce::String key = core.deviceManager.getCurrentAudioDeviceType();
    if (auto* dev = core.deviceManager.getCurrentAudioDevice())
        key << dev->getName() << dev->getCurrentSampleRate() << "/" << dev->getCurrentBufferSizeSamples();
    if (key != lastDeviceKey)
    {
        lastDeviceKey = key;
        refreshAudio();
        resized();
    }

    if (current == external)
        ioPanel.updateStatus();
    mappingList.repaint();
}

} // namespace diligence
