#include "SettingsView.h"
#include "../Core/AppInfo.h"
#include "../Devices/ProfileRegistry.h"
#include "Tray.h"
#include "Configs.h"
#include "../Bridge/MatrixEngine.h"
#include "../Core/AutoUpdater.h"
#include "../Core/Language.h"
#include "Modules.h"
#include "Welcome.h"

namespace diligence
{

namespace
{
    const char* sectionNames[] = { "Interface audio", "Entrées / sorties Windows", "Contrôleurs MIDI", "Plugins VST3", "Session", "Affichage", "Modules", "VB-Matrix / VASIO", "VBAN réseau", "Diagnostic matériel", "Journal (logs)", "À propos" };
    const char* sectionTitles[] = {
        "INTERFACE AUDIO",
        "ENTRÉES / SORTIES WINDOWS",
        "CONTRÔLEURS MIDI",
        "PLUGINS VST3",
        "SESSION",
        "AFFICHAGE",
        "MODULES",
        "VB-MATRIX / VASIO / VBAN",
        "VBAN RÉSEAU (NATIF)",
        "DIAGNOSTIC MATÉRIEL & PILOTE",
        "JOURNAL DE LOGS (DILIGENCE.LOG)",
        "À PROPOS DE DILIGENCE",
    };
    const char* sectionHelp[] = {
        "Le pilote et l'interface audio principale qu'utilise Diligence (ASIO recommandé pour la latence minimale). "
        "Plus le buffer est petit, plus la latence est faible (mais gare aux craquements).",
        "Ce qui remplace VB-Matrix : le son d'une appli ou d'un périphérique Windows entre dans la matrice (IN 1-8), "
        "et la matrice peut sortir vers n'importe quel périphérique Windows (OUT 1-8). VB-Cable est branché sur OUT 1 au premier lancement : "
        "dans Discord / OBS, choisissez le micro « CABLE Output ».",
        "Tous les contrôleurs MIDI branchés (Oxygen 49, contrôleur DIY…). Pour lier un contrôle : clic droit sur un fader, "
        "un potard ou un bouton de Diligence → MIDI Learn, puis bougez le contrôle physique.",
        "Les plugins VST3 installés sur le PC deviennent des effets à ajouter sur n'importe quelle piste "
        "(bouton FX des tranches de la console). Lancez une recherche après avoir installé un nouveau plugin.",
        "Une configuration garde tout le réglage du moment : console, effets, grille, VB-Matrix, sortie des applis, liens MIDI. "
        "Rappel rapide : pastille CONFIG en haut. L'interface audio et les réglages de ce PC ne changent pas au chargement.",
        "La taille de l'interface, la langue, les animations et l'aide au survol. Ces réglages sont propres à ce PC "
        "(ils ne changent pas avec la session).",
        "Chaque setup n'affiche que ce dont il a besoin. Un module masqué ne coupe rien dans le son : "
        "ses pages et ses boutons disparaissent seulement de l'interface.",
        "Active ou coupe chaque entrée/sortie de VB-Matrix (VAIO, VASIO pour Ableton, VBAN…). Un slot hors ligne ne passe aucun son. "
        "Pour Ableton : choisissez « VB-Audio Matrix VASIO8 » comme pilote ASIO, activez VASIO8, puis patchez-le dans la grille ou les groupes.",
        "VBAN natif : Diligence reçoit et envoie de l'audio sur le réseau (PC, téléphone, Voicemeeter, VB-Matrix, OBS…) sans autre logiciel. "
        "Les points d'accès ci-dessous apparaissent comme des périphériques dans les entrées / sorties Windows, la grille et les groupes.",
        "Informations sur le profil matériel actif, les entrées/sorties détectées et le diagnostic du pilote ASIO.",
        "Journal détaillé du démarrage, de l'interface audio, de VB-Matrix et des captures Windows (utile pour diagnostiquer un problème).",
        "La version installée, l'aide en ligne, le code source et la licence. Diligence est gratuit et libre : "
        "si l'application vous rend service, vous pouvez soutenir son développement.",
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
    findTascamButton.setTooltip (fr ("Sélectionne automatiquement une interface ASIO physique disponible"));
    findTascamButton.onClick = [this]
    {
        core.connectProfileDevice();
        refreshAudio();
        if (core.deviceManager.getCurrentAudioDevice() == nullptr)
            bufferNote.setText (fr ("Aucune interface ASIO physique libre trouvée : vérifiez le branchement ou choisissez le pilote ci-dessus."),
                                juce::dontSendNotification);
    };
    asioPanelButton.setTooltip (fr ("Ouvre le petit panneau du pilote (buffer quand le pilote l'impose). Diligence suit le changement tout seul."));
    asioPanelButton.onClick = [this] { core.showDriverPanel(); };

    add (repairAudioServiceButton, audio);
    repairAudioServiceButton.setTooltip (fr ("Redémarre le service audio Windows (AudioEndpointBuilder + Audiosrv) en cas d'erreur 0x800706CC, puis rouvre toutes les entrées/sorties Windows."));
    repairAudioServiceButton.onClick = [this]
    {
        repairAudioServiceButton.setEnabled (false);
        bufferNote.setText (fr ("Redémarrage du service audio Windows en cours…"), juce::dontSendNotification);
        juce::Component::SafePointer<SettingsView> safe (this);
        core.restartWindowsAudioService ([safe] (const juce::String& err)
        {
            if (safe == nullptr)
                return;
            safe->repairAudioServiceButton.setEnabled (true);
            safe->bufferNote.setText (err.isEmpty() ? fr ("Service audio Windows redémarré : les entrées/sorties Windows ont été rouvertes.") : err,
                                      juce::dontSendNotification);
            safe->multiPanel.rebuild();
            safe->refreshAudio();
        });
    };
   #if ! JUCE_WINDOWS
    repairAudioServiceButton.setEnabled (false);
   #endif

    multiTitle.setText (fr ("INTERFACES AUDIO SECONDAIRES (MULTI-INTERFACE SIMULTANÉ)"), juce::dontSendNotification);
    multiTitle.setFont (juce::FontOptions (12.0f, juce::Font::bold));
    multiTitle.setColour (juce::Label::textColourId, Colours::textDim);
    multiHelp.setText (fr ("Activez d'autres cartes son, micros USB ou casques en même temps que l'interface principale "
                           "(synchronisés automatiquement par ClockBridge, puis utilisables dans Groupes et Matrice)."),
                       juce::dontSendNotification);
    multiHelp.setFont (juce::FontOptions (12.0f));
    multiHelp.setColour (juce::Label::textColourId, Colours::textDim);
    multiViewport.setViewedComponent (&multiPanel, false);
    multiViewport.setScrollBarsShown (true, false);
    for (auto* comp : std::initializer_list<juce::Component*> { &multiTitle, &multiHelp, &multiRefreshButton, &multiViewport })
        add (*comp, audio);
    multiRefreshButton.onClick = [this]
    {
        core.rescanSystem();
        multiPanel.rebuild();
        resized();
    };
    multiPanel.rebuild();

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

    modeBox.addItem (fr ("Absolu (potard / fader)"), 1);
    modeBox.addItem (fr ("Relatif - complément à 2 (encodeur)"), 2);
    modeBox.addItem (fr ("Relatif - centre 64 (encodeur)"), 3);
    modeBox.addItem (fr ("Bascule (bouton)"), 4);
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
    sessionInfo.setText (fr ("Tout est aussi enregistré automatiquement (chaque minute et à la fermeture) dans ")
                             + AppCore::getDefaultSessionFile().getFullPathName(),
                         juce::dontSendNotification);
    sessionInfo.setColour (juce::Label::textColourId, Colours::textDim);
    add (sessionInfo, session);
    configCaption.setText (fr ("CONFIGURATIONS"), juce::dontSendNotification);
    configCaption.setFont (juce::FontOptions (12.0f, juce::Font::bold));
    configCaption.setColour (juce::Label::textColourId, Colours::textDim);
    add (configCaption, session);
    configList.setModel (&configModel);
    configList.setRowHeight (30);
    configList.setColour (juce::ListBox::backgroundColourId, Colours::panel);
    configList.setColour (juce::ListBox::outlineColourId, Colours::border);
    configList.setOutlineThickness (1);
    add (configList, session);
    for (auto* b : { &configLoadButton, &configOverwriteButton, &configNewButton, &configRenameButton, &configDeleteButton })
        add (*b, session);
    configLoadButton.setTooltip (fr ("Rappelle la configuration choisie (double-clic dans la liste fait pareil)"));
    configOverwriteButton.setTooltip (fr ("Remplace la configuration choisie par le réglage actuel"));
    configNewButton.setTooltip (fr ("Garde le réglage actuel sous un nouveau nom"));
    saveButton.setTooltip (fr ("Copie la configuration choisie (ou le réglage actuel) dans un fichier, pour la garder ailleurs ou la passer à un autre PC"));
    loadButton.setTooltip (fr ("Ajoute un fichier de configuration (ou une ancienne session) à la liste et le charge"));
    revealButton.setTooltip (fr ("Ouvre le dossier des configurations dans l'Explorateur"));
    configLoadButton.onClick = [this] { if (auto f = selectedConfig(); f.existsAsFile()) Configs::load (core, f); };
    configNewButton.onClick = [this] { Configs::saveAs (core, [this] { refreshConfigs(); }); };
    configOverwriteButton.onClick = [this]
    {
        const auto f = selectedConfig();
        if (! f.existsAsFile()) return;
        const auto name = AppCore::configNameOf (f);
        Configs::confirm ("Configuration", fr ("Remplacer « ") + name + fr (" » par le réglage actuel ?"), "Remplacer",
                          [this, name] { Configs::showError (core.saveConfig (name)); refreshConfigs(); });
    };
    configRenameButton.onClick = [this]
    {
        const auto f = selectedConfig();
        if (! f.existsAsFile()) return;
        Configs::askText ("Renommer", "Nouveau nom :", AppCore::configNameOf (f), "Renommer", [this, f] (const juce::String& name)
        {
            const auto target = core.configFileFor (name);
            if (target == f) return;
            if (target.existsAsFile()) { Configs::showError (fr ("« ") + name + fr (" » existe déjà.")); return; }
            if (! f.moveFileTo (target)) { Configs::showError (fr ("Impossible de renommer ") + f.getFileName()); return; }
            if (core.getCurrentConfigName() == AppCore::configNameOf (f))
                core.setCurrentConfigName (AppCore::configNameOf (target));
            refreshConfigs();
        });
    };
    configDeleteButton.onClick = [this]
    {
        const auto f = selectedConfig();
        if (! f.existsAsFile()) return;
        Configs::confirm ("Supprimer", fr ("Supprimer la configuration « ") + AppCore::configNameOf (f) + fr (" » ? (envoyée à la corbeille)"),
                          "Supprimer", [this, f]
        {
            if (! f.moveToTrash()) f.deleteFile();
            if (core.getCurrentConfigName() == AppCore::configNameOf (f))
                core.setCurrentConfigName ({});
            refreshConfigs();
        });
    };
    refreshConfigs();
    add (saveButton, session);
    add (loadButton, session);
    add (revealButton, session);
    add (infoViewToggle, display);
    infoViewToggle.setToggleState (core.isInfoViewEnabled(), juce::dontSendNotification);
    infoViewToggle.onClick = [this]
    {
        core.setInfoViewEnabled (infoViewToggle.getToggleState());
        showSection (current);
    };
    add (trayMinToggle, session);
    add (trayCloseToggle, session);
    add (autoStartToggle, session);
    add (updateAutoToggle, session);
    add (updateCheckButton, session);
    add (updateStatus, session);
    add (updateChannelCaption, session);
    add (updateChannelBox, session);
    updateChannelCaption.setText (fr ("Canal de mise à jour"), juce::dontSendNotification);
    updateChannelCaption.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    updateChannelBox.addItem (fr ("Stable : versions testées (recommandé)"), 1);
    updateChannelBox.addItem (fr ("Bêta : nouveautés en avant-première, peut contenir des bugs"), 2);
    updateChannelBox.setSelectedId (core.getUpdateChannel() + 1, juce::dontSendNotification);
    updateChannelBox.setTooltip (fr ("Bêta : Diligence propose aussi les pré-versions publiées sur GitHub. "
                                     "Revenir en Stable n'installe rien : la prochaine version stable remplacera la bêta."));
    updateChannelBox.onChange = [this]
    {
        core.setUpdateChannel (updateChannelBox.getSelectedId() - 1);
        core.saveSession (AppCore::getDefaultSessionFile());
    };
    if (AppInfo::isPortable())
    {
        autoStartToggle.setEnabled (false);
        autoStartToggle.setTooltip (fr ("Indisponible en version portable (rien n'est écrit dans le registre de Windows)."));
    }
    trayMinToggle.setToggleState (core.isTrayOnMinimise(), juce::dontSendNotification);
    trayCloseToggle.setToggleState (core.isTrayOnClose(), juce::dontSendNotification);
    autoStartToggle.setToggleState (Tray::isStartWithWindows(), juce::dontSendNotification);
    updateAutoToggle.setToggleState (core.isAutoCheckUpdatesEnabled(), juce::dontSendNotification);
    trayMinToggle.onClick    = [this] { core.setTrayOnMinimise (trayMinToggle.getToggleState()); };
    trayCloseToggle.onClick  = [this] { core.setTrayOnClose (trayCloseToggle.getToggleState()); };
    autoStartToggle.onClick  = [this] { Tray::setStartWithWindows (autoStartToggle.getToggleState()); };
    updateAutoToggle.onClick = [this] { core.setAutoCheckUpdatesEnabled (updateAutoToggle.getToggleState()); };
    updateStatus.setColour (juce::Label::textColourId, Colours::textDim);
    updateStatus.setFont (juce::FontOptions (12.5f));
    updateStatus.setText (fr ("Version installée : v") + AppInfo::version(), juce::dontSendNotification);
    updateCheckButton.onClick = [this]
    {
        updateCheckButton.setEnabled (false);
        updateStatus.setText (fr ("Vérification des mises à jour…"), juce::dontSendNotification);
        const juce::String curVersion (AppInfo::version());
        juce::Component::SafePointer<SettingsView> safe (this);
        AutoUpdater::checkAsync (curVersion, (AutoUpdater::Channel) core.getUpdateChannel(), [safe, curVersion] (bool ok, bool hasUpdate,
                                                                 const AutoUpdater::ReleaseInfo& info,
                                                                 const juce::String& error)
        {
            if (safe == nullptr)
                return;
            safe->updateCheckButton.setEnabled (true);
            if (! ok)
            {
                safe->updateStatus.setText (error, juce::dontSendNotification);
                return;
            }
            if (! hasUpdate)
            {
                safe->updateStatus.setText (fr ("Diligence est à jour (v") + curVersion + ").", juce::dontSendNotification);
                return;
            }
            safe->updateStatus.setText (fr ("Nouvelle version disponible : ") + info.tagName, juce::dontSendNotification);
            safe->core.setSkippedUpdateVersion ({});
            AutoUpdater::promptUpdate (info, curVersion, [safe] (const juce::String& skipped)
            {
                if (safe != nullptr)
                {
                    safe->core.setSkippedUpdateVersion (skipped);
                    safe->core.saveSession (AppCore::getDefaultSessionFile());
                }
            });
        });
    };
   #if ! JUCE_WINDOWS
    autoStartToggle.setEnabled (false);
   #endif
    add (alignToggle, session);
    add (alignButton, session);
    add (alignInfo, session);
    add (vaioRenameButton, session);
    vaioRenameButton.setTooltip (fr ("Windows a perdu le nom de certains VBMatrix (« Haut-parleurs (VB-Audio Matrix VAIO) »). "
                                     "Diligence les utilise quand même ; ce bouton leur rend « VBMatrix In / Out n » "
                                     "(Windows demande une autorisation administrateur)."));
    vaioRenameButton.onClick = [this] { core.renameVaioNow(); };
    vaioRenameButton.setVisible (core.getUnnamedVaioCount() > 0);
    alignToggle.setTooltip (fr ("Plus besoin du panneau Son de Windows : à chaque changement de fréquence, Diligence règle le « Format par défaut » "
                                "des VBMatrix In / Out et des périphériques qu'il utilise sur sa fréquence, et met les VBMatrix à 100 % (non muets)."));
    alignToggle.setToggleState (core.isWindowsAlignEnabled(), juce::dontSendNotification);
    alignInfo.setColour (juce::Label::textColourId, Colours::textDim);
    alignInfo.setFont (juce::FontOptions (12.5f));
    alignInfo.setText (core.getWindowsAlignSummary(), juce::dontSendNotification);
    alignToggle.onClick = [this]
    {
        core.setWindowsAlignEnabled (alignToggle.getToggleState());
        alignInfo.setText (core.getWindowsAlignSummary(), juce::dontSendNotification);
    };
    alignButton.onClick = [this]
    {
        alignInfo.setText (core.alignWindowsAudio (true), juce::dontSendNotification);   // résultat affiché dès qu'il arrive
    };

    saveButton.onClick = [this]   // exporter
    {
        const auto sel = selectedConfig();
        const auto name = sel.existsAsFile() ? AppCore::configNameOf (sel)
                                             : (core.getCurrentConfigName().isNotEmpty() ? core.getCurrentConfigName() : juce::String ("Diligence"));
        chooser = std::make_unique<juce::FileChooser> ("Exporter une configuration",
                                                       juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile (name + ".json"), "*.json");
        chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting,
                              [this, sel] (const juce::FileChooser& fc)
                              {
                                  const auto dest = fc.getResult();
                                  if (dest == juce::File()) return;
                                  if (sel.existsAsFile()) sel.copyFileTo (dest.withFileExtension ("json"));
                                  else                    core.saveSession (dest.withFileExtension ("json"));
                              });
    };
    loadButton.onClick = [this]   // importer
    {
        chooser = std::make_unique<juce::FileChooser> ("Importer une configuration",
                                                       juce::File::getSpecialLocation (juce::File::userDocumentsDirectory), "*.json");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this] (const juce::FileChooser& fc)
                              {
                                  const auto src = fc.getResult();
                                  if (! src.existsAsFile()) return;
                                  AppCore::getConfigFolder().createDirectory();
                                  auto dest = core.configFileFor (src.getFileNameWithoutExtension());
                                  if (src != dest)
                                  {
                                      dest = dest.getNonexistentSibling (false);
                                      src.copyFileTo (dest);
                                  }
                                  Configs::load (core, dest);
                              });
    };
    revealButton.onClick = [] { AppCore::getConfigFolder().createDirectory(); AppCore::getConfigFolder().startAsProcess(); };

    // ---- Diagnostic matériel ----
    juce::String info;
    info << core.profile.displayName << "  :  " << core.profile.numInputs() << fr (" entrées, ")
         << core.profile.numOutputs() << " sorties\n\n";
    for (auto& n : core.profile.notes)
        info << "-  " << n << "\n";
    profileInfo.setText (info, juce::dontSendNotification);
    dspNote.setText (fr ("Diligence effectue tout le traitement (EQ, compresseur, plugins VST3, mixage, routage) en temps réel dans le PC, "
                         "et expose aussi le périphérique virtuel « Diligence ASIO » pour Ableton / DAW ainsi que le pont OBS. "
                         "Si votre interface possède un mixeur DSP matériel interne, laissez-le neutre pour éviter un double monitoring."),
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
    add (exportProfileButton, tascam);
    exportProfileButton.setTooltip (fr ("Enregistre le profil de l'interface active en JSON dans %APPDATA%\\Diligence\\profiles, "
                                        "pour le corriger ou le proposer sur GitHub"));
    exportProfileButton.onClick = [this] { exportActiveProfile(); };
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

    // ---- 10. Journal (logs) ----
    logPathLabel.setFont (juce::FontOptions (12.0f));
    logPathLabel.setColour (juce::Label::textColourId, Colours::textDim);
    logViewer.setMultiLine (true, false);
    logViewer.setReadOnly (true);
    logViewer.setCaretVisible (false);
    logViewer.setScrollbarsShown (true);
    logViewer.setFont (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 12.5f, juce::Font::plain));
    for (auto* comp : std::initializer_list<juce::Component*> { &logRefreshButton, &logPrevToggle, &logCopyButton, &logRevealButton, &logPathLabel, &logViewer })
        add (*comp, logs);
    logRefreshButton.onClick = [this] { refreshLogs(); };
    logPrevToggle.onClick    = [this] { refreshLogs(); };
    logCopyButton.onClick    = [this]
    {
        juce::SystemClipboard::copyTextToClipboard (logViewer.getText());
        logPathLabel.setText (fr ("Journal copié dans le presse-papiers !"), juce::dontSendNotification);
    };
    logRevealButton.onClick  = [this]
    {
        const auto dir = AppInfo::dataFolder();
        const auto f = dir.getChildFile (logPrevToggle.getToggleState() ? "diligence-precedent.log" : "diligence.log");
        if (f.existsAsFile()) f.revealToUser();
        else                  dir.startAsProcess();
    };

    // ---- Modules ----
    for (int m = 0; m < Modules::numModules; ++m)
    {
        auto* t = moduleToggles.add (new juce::ToggleButton (Modules::name ((Modules::Id) m)));
        t->setToggleState (Modules::isEnabled ((Modules::Id) m), juce::dontSendNotification);
        t->onClick = [this, t, m]
        {
            Modules::setEnabled ((Modules::Id) m, t->getToggleState());
            resized();
            showSection (current);
        };
        add (*t, modulesSection);
        auto* n = moduleNotes.add (new juce::Label ({}, Modules::description ((Modules::Id) m)));
        n->setFont (juce::FontOptions (12.0f));
        n->setColour (juce::Label::textColourId, Colours::textDim);
        add (*n, modulesSection);
    }
    add (welcomeButton, modulesSection);
    welcomeButton.onClick = [this]
    {
        Welcome::open (core, [this] { showSection (audio); });
    };

    // ---- 11. À propos ----
    aboutVersion.setFont (juce::FontOptions (15.0f, juce::Font::bold));
    aboutVersion.setText ("Diligence v" + AppInfo::version()
                              + (AppInfo::isPrerelease() ? fr (" (bêta)") : juce::String())
                              + (AppInfo::isPortable() ? fr (" · version portable") : juce::String()),
                          juce::dontSendNotification);
    aboutText.setFont (juce::FontOptions (12.5f));
    aboutText.setColour (juce::Label::textColourId, Colours::textDim);
    aboutText.setJustificationType (juce::Justification::topLeft);
    aboutText.setText (fr ("Console de mixage et de routage audio pour Windows, gratuite et libre (licence AGPLv3).\n"
                           "Développée sur temps libre : chaque soutien aide à acheter du matériel de test et à ajouter "
                           "de nouvelles interfaces audio.\n\n"
                           "Données de l'utilisateur : ") + AppInfo::dataFolder().getFullPathName(),
                       juce::dontSendNotification);
    for (auto* comp : std::initializer_list<juce::Component*> { &aboutVersion, &aboutText, &guideButton, &githubButton, &releasesButton, &licenseButton })
        add (*comp, about);
    if (AppInfo::hasPatreon())
        add (patreonButton, about);
    patreonButton.setColour (juce::TextButton::buttonColourId, Colours::lcd.darker (0.35f));
    patreonButton.setColour (juce::TextButton::textColourOffId, Colours::text);
    patreonButton.onClick  = [] { juce::URL (AppInfo::patreonUrl).launchInDefaultBrowser(); };
    guideButton.onClick    = [] { juce::URL (AppInfo::guideUrl).launchInDefaultBrowser(); };
    githubButton.onClick   = [] { juce::URL (AppInfo::repoUrl).launchInDefaultBrowser(); };
    releasesButton.onClick = [] { juce::URL (AppInfo::releasesUrl).launchInDefaultBrowser(); };
    licenseButton.onClick  = []
    {
        const auto local = AppInfo::executableFolder().getChildFile ("LICENCE.txt");
        if (local.existsAsFile()) local.startAsProcess();
        else                      juce::URL (AppInfo::licenseUrl).launchInDefaultBrowser();
    };

    // ---- 6. Affichage ----
    themeCaption.setText (fr ("Thème de l'interface (12 thèmes)"), juce::dontSendNotification);
    themeCaption.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    add (themeCaption, display);
    add (themePicker, display);
    themeNote.setText (fr ("Cliquez sur un thème pour l'appliquer immédiatement à toute l'interface (9 thèmes sombres, 3 thèmes clairs)."),
                       juce::dontSendNotification);
    themeNote.setFont (juce::FontOptions (12.0f));
    themeNote.setColour (juce::Label::textColourId, Colours::textDim);
    add (themeNote, display);

    scaleCaption.setText (fr ("Taille d'affichage"), juce::dontSendNotification);
    scaleCaption.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    add (scaleCaption, display);
    add (scaleBox, display);
    scaleBox.setTooltip (fr ("Agrandit ou réduit toute l'interface de Diligence (Ctrl + / Ctrl - / Ctrl 0)"));
    scaleBox.onChange = [this]
    {
        const int id = scaleBox.getSelectedId();
        if (id <= 0) return;
        shownScaleChoice = id == 1 ? 0.0 : UiPrefs::scaleSteps()[id - 2];
        UiPrefs::setScaleChoice (shownScaleChoice);
    };
    scaleNote.setText (fr ("Raccourcis partout dans Diligence : Ctrl + pour agrandir, Ctrl - pour réduire, Ctrl 0 pour la taille automatique.\n"
                           "Automatique : 100 % sur un grand écran, un peu moins si l'écran est petit. "
                           "La mise à l'échelle de Windows (Paramètres Windows → Affichage) est déjà prise en compte."),
                       juce::dontSendNotification);
    scaleNote.setFont (juce::FontOptions (12.5f));
    scaleNote.setColour (juce::Label::textColourId, Colours::textDim);
    scaleNote.setJustificationType (juce::Justification::topLeft);
    add (scaleNote, display);
    add (animToggle, display);
    languageCaption.setText (fr ("Langue"), juce::dontSendNotification);
    languageCaption.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    add (languageCaption, display);
    add (languageBox, display);
    add (languageNote, display);
    languageBox.addItem (fr ("Automatique (langue de Windows)"), 1);
    languageBox.addItem ("Français", 2);
    languageBox.addItem ("English", 3);
    languageBox.setSelectedId (juce::jmax (1, Language::availableCodes().indexOf (UiPrefs::languageChoice()) + 1), juce::dontSendNotification);
    languageNote.setFont (juce::FontOptions (12.5f));
    languageNote.setColour (juce::Label::textColourId, Colours::textDim);
    languageNote.setText (fr ("La nouvelle langue s'applique au prochain démarrage de Diligence. "
                              "Traductions : Resources/lang sur GitHub, toute aide est la bienvenue."),
                          juce::dontSendNotification);
    languageBox.onChange = [this]
    {
        const auto code = Language::availableCodes()[languageBox.getSelectedId() - 1];
        if (code.isNotEmpty())
            UiPrefs::setLanguageChoice (code);
    };
    animToggle.setToggleState (UiPrefs::animationsEnabled(), juce::dontSendNotification);
    animToggle.onClick = [this] { UiPrefs::setAnimationsEnabled (animToggle.getToggleState()); };
    refreshScaleBox();

    refreshMidiInputs();
    refreshMappings();
    refreshAudio();
    navIndicator.setButtons ([this] { juce::Array<juce::Button*> a; for (auto* b : navButtons) a.add (b); return a; }());
    // ---- VB-Matrix / VASIO ----
    add (matrixAutoToggle, vbmatrix);
    matrixAutoToggle.setToggleState (core.isMatrixAutoEnabled(), juce::dontSendNotification);
    matrixAutoToggle.onClick = [this] { core.setMatrixAutoEnabled (matrixAutoToggle.getToggleState()); };
    add (matrixSyncButton, vbmatrix);
    matrixSyncButton.setTooltip (fr ("Renvoie immédiatement l'état en ligne de tous les slots et tous les points de patch à VB-Matrix (VBAN-TEXT)"));
    matrixSyncButton.onClick = [this]
    {
        core.persistMatrixConfig();
        MatrixEngine::sendPatch();
    };
    add (matrixRestartButton, vbmatrix);
    matrixRestartButton.setTooltip (fr ("Ferme proprement VB-Matrix, réécrit son fichier XML avec les slots/points de Diligence, puis le relance caché"));
    matrixRestartButton.onClick = [this]
    {
        matrixStatus.setText (fr ("Redémarrage de VB-Matrix en cours…"), juce::dontSendNotification);
        std::thread ([this]
        {
            MatrixEngine::closeForRestart();
            juce::MessageManager::callAsync ([this]
            {
                core.persistMatrixConfig();
                MatrixEngine::start (true);
                MatrixEngine::sendPatch();
            });
        }).detach();
    };
    add (matrixEnableVaioButton, vbmatrix);
    matrixEnableVaioButton.onClick = [this]
    {
        for (int i = 1; i <= 8; ++i)
            core.setMatrixSlotOnline ("VAIO" + juce::String (i), true);
        matrixPanel.sync();
    };
    add (matrixDisableUnusedButton, vbmatrix);
    matrixDisableUnusedButton.setTooltip (fr ("Désactive dans VB-Matrix (et retire de la Grille) les slots qui n'ont aucun patch actif"));
    matrixDisableUnusedButton.onClick = [this]
    {
        const auto& m = core.getMatrixModel();
        for (auto& sl : m.getSlots())
        {
            const bool used = m.isSlotUsed (sl.suid, true) || m.isSlotUsed (sl.suid, false);
            if (! used && sl.online)
                core.setMatrixSlotOnline (sl.suid, false);
        }
        matrixPanel.sync();
    };
    add (matrixStatus, vbmatrix);
    matrixStatus.setFont (juce::FontOptions (13.0f));
    add (matrixViewport, vbmatrix);
    matrixViewport.setViewedComponent (&matrixPanel, false);
    matrixViewport.setScrollBarsShown (true, false);
    matrixPanel.rebuild();

    // ---- VBAN réseau (cartes intuitives) ----
    add (vbanLocalIpLabel, vban);
    vbanLocalIpLabel.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    vbanLocalIpLabel.setColour (juce::Label::textColourId, Colours::on);
    vbanLocalIpLabel.setText (fr ("Adresse IP de ce PC : détection à l'ouverture de l'onglet…"), juce::dontSendNotification);
    add (vbanHelpLabel, vban);
    vbanHelpLabel.setFont (juce::FontOptions (12.5f));
    vbanHelpLabel.setColour (juce::Label::textColourId, Colours::textDim);
    vbanHelpLabel.setText (fr ("Créez un flux de réception ou d'émission en un clic, puis cliquez « Brancher… » pour l'affecter directement à un Groupe ou une entrée/sortie."),
                           juce::dontSendNotification);
    add (vbanAddInBtn, vban);
    add (vbanAddOutBtn, vban);
    vbanAddInBtn.onClick  = [this] { vbanPanel.addEndpoint (true);  resized(); };
    vbanAddOutBtn.onClick = [this] { vbanPanel.addEndpoint (false); resized(); };
    add (vbanViewport, vban);
    vbanViewport.setViewedComponent (&vbanPanel, false);
    vbanViewport.setScrollBarsShown (true, false);
    vbanPanel.loadFromConfig();

    // Whitelist / Blacklist VBAN
    vbanWhitelistLabel.setText (fr ("Whitelist (autoriser uniquement ces IP ou flux — vide = tout autoriser)"), juce::dontSendNotification);
    vbanWhitelistLabel.setFont (juce::FontOptions (12.0f, juce::Font::bold));
    vbanBlacklistLabel.setText (fr ("Blacklist (bloquer ces IP ou flux — ex. 192.168.1.50, 10.0.*, StreamBad)"), juce::dontSendNotification);
    vbanBlacklistLabel.setFont (juce::FontOptions (12.0f, juce::Font::bold));
    vbanFilterStatus.setFont (juce::FontOptions (12.0f));
    vbanFilterStatus.setColour (juce::Label::textColourId, Colours::textDim);
    vbanWhitelistEdit.setTextToShowWhenEmpty (fr ("Ex. : 192.168.1.20, 192.168.1.*, StreamPC2"), Colours::textDim);
    vbanBlacklistEdit.setTextToShowWhenEmpty (fr ("Ex. : 192.168.1.99, FluxIndesirable"), Colours::textDim);
    vbanWhitelistEdit.setText (Vban::getWhitelist().joinIntoString (", "), false);
    vbanBlacklistEdit.setText (Vban::getBlacklist().joinIntoString (", "), false);
    for (auto* comp : std::initializer_list<juce::Component*> { &vbanWhitelistLabel, &vbanWhitelistEdit, &vbanBlacklistLabel, &vbanBlacklistEdit, &vbanSaveFiltersBtn, &vbanFilterStatus })
        add (*comp, vban);
    vbanSaveFiltersBtn.onClick = [this]
    {
        auto splitRules = [] (const juce::String& t)
        {
            juce::StringArray arr = juce::StringArray::fromTokens (t, ",;\r\n", "");
            arr.trim();
            arr.removeEmptyStrings();
            return arr;
        };
        const auto wl = splitRules (vbanWhitelistEdit.getText());
        const auto bl = splitRules (vbanBlacklistEdit.getText());
        Vban::setFilterLists (wl, bl);
        vbanFilterStatus.setText (fr ("Filtres enregistrés : ") + juce::String (wl.size()) + fr (" autorisé(s), ")
                                  + juce::String (bl.size()) + fr (" bloqué(s)."), juce::dontSendNotification);
    };

    // Bouton MegaDock OBS dans Session
    add (obsMegaDockBtn, session);
    obsMegaDockBtn.setTooltip (fr ("Copie l'URL du MegaDock OBS (http://127.0.0.1:17420/megadock) et l'ouvre dans le navigateur. "
                                   "Dans OBS Studio : Docks → Docks de navigateur personnalisés → collez cette URL."));
    obsMegaDockBtn.onClick = []
    {
        const auto url = ObsMegaDockServer::dockUrl();
        juce::SystemClipboard::copyTextToClipboard (url);
        juce::URL (url).launchInDefaultBrowser();
    };

    showSection (audio);
    startTimerHz (10);
}

SettingsView::~SettingsView()
{
    core.midi.onLearned = nullptr;
}

bool SettingsView::isSectionAvailable (int section) const
{
    switch (section)
    {
        case external:    return Modules::isEnabled (Modules::windowsApps) || Modules::isEnabled (Modules::vbMatrix);
        case midiSection: return Modules::isEnabled (Modules::midi);
        case vbmatrix:    return Modules::isEnabled (Modules::vbMatrix);
        case vban:        return Modules::isEnabled (Modules::vban);
        case tascam:      return Modules::isEnabled (Modules::hardwareDiag);
        default:          return true;
    }
}

void SettingsView::showSection (int index)
{
    current = juce::jlimit (0, numSections - 1, index);
    if (! isSectionAvailable (current))
        current = audio;
    for (int i = 0; i < moduleToggles.size(); ++i)
        moduleToggles[i]->setToggleState (Modules::isEnabled ((Modules::Id) i), juce::dontSendNotification);
    for (int i = 0; i < navButtons.size(); ++i)
        navButtons[i]->setToggleState (i == current, juce::dontSendNotification);
    navIndicator.update();
    for (int s = 0; s < numSections; ++s)
        for (auto* comp : sectionComps[(size_t) s])
            comp->setVisible (s == current && (comp->getComponentID() != "help" || core.isInfoViewEnabled()));
    obsMegaDockBtn.setVisible (current == session && Modules::isEnabled (Modules::obs));
    vaioRenameButton.setVisible (current == session && Modules::isEnabled (Modules::vbMatrix) && core.isVbFixed());
    for (auto* t : midiInputToggles)
        t->setVisible (current == midiSection);
    if (current == external)
        ioPanel.refreshLists();
    if (current == midiSection)
        refreshMidiInputs();
    if (current == logs)
        refreshLogs();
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
        auto outs = type->getDeviceNames (false);
        auto ins  = type->getDeviceNames (true);
        outs.removeString ("Diligence ASIO");
        ins.removeString ("Diligence ASIO");
        fill (outBox, outs, setup.outputDeviceName);
        fill (inBox, ins, setup.inputDeviceName);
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
        audioStatus.setText (fr ("Aucune interface ouverte. Cliquez « Détecter ASIO » ou choisissez le pilote et le périphérique."),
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
    audioStatus.setText ((fr ("Interface active : ") + core.profile.displayName + ".  ")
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
    const auto states = core.getMidiInputStates();
    auto label = [] (const AppCore::MidiInputState& st)
    {
        if (st.userDisabled) return st.name + fr ("   (désactivé)");
        if (st.busy)         return st.name + fr ("   (occupé par une autre appli : ferme Reaper, Ableton… puis attends 3 s)");
        return st.name + (st.open ? fr ("   (ouvert)") : juce::String());
    };
    juce::StringArray ids;
    for (auto& d : devices) ids.add (d.identifier);
    if (ids == midiInputIds && midiInputToggles.size() == ids.size() && (int) states.size() == ids.size())
    {
        for (int i = 0; i < ids.size(); ++i)
        {
            midiInputToggles[i]->setToggleState (! states[(size_t) i].userDisabled, juce::dontSendNotification);
            midiInputToggles[i]->setButtonText (label (states[(size_t) i]));
            midiInputToggles[i]->setColour (juce::ToggleButton::textColourId, states[(size_t) i].busy ? Colours::mute : Colours::text);
        }
        return;
    }

    midiInputToggles.clear();
    midiInputIds = ids;
    for (size_t i = 0; i < (size_t) devices.size() && i < states.size(); ++i)
    {
        const auto d = devices[(int) i];
        auto* t = midiInputToggles.add (new juce::ToggleButton (label (states[i])));
        t->setColour (juce::ToggleButton::textColourId, states[i].busy ? Colours::mute : Colours::text);
        t->setColour (juce::ToggleButton::tickColourId, Colours::on);
        t->setToggleState (! states[i].userDisabled, juce::dontSendNotification);
        t->onClick = [this, t, d] { core.setMidiInputUserEnabled (d, t->getToggleState()); refreshMidiInputs(); };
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
    for (int i = 0; i < navButtons.size(); ++i)
    {
        navButtons[i]->setVisible (isSectionAvailable (i));   // modules masqués : leur page disparaît du menu
        if (navButtons[i]->isVisible())
            navButtons[i]->setBounds (nav.removeFromTop (38));
    }
    navIndicator.update (false);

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
        const int wideCtl = juce::jmin (560, juce::jmax (380, a.getWidth() - 160));
        auto row = [&a] (juce::Label* cap, juce::Component& ctl, int ctlW)
        {
            auto line = a.removeFromTop (30);
            cap->setBounds (line.removeFromLeft (150).withTrimmedTop (6));
            ctl.setBounds (line.removeFromLeft (ctlW));
            a.removeFromTop (8);
            return line;
        };
        auto line = row (typeCaption, typeBox, 240);
        line.removeFromLeft (12);
        findTascamButton.setBounds (line.removeFromLeft (160));
        line.removeFromLeft (8);
        repairAudioServiceButton.setBounds (line.removeFromLeft (200));
        row (outCaption, outBox, wideCtl);
        if (inBox.isVisible() || ! inCaption->isVisible())
            row (inCaption, inBox, wideCtl);
        a.removeFromTop (6);
        row (rateCaption, rateBox, 240);
        line = row (bufferCaption, bufferBox, 240);
        line.removeFromLeft (12);
        asioPanelButton.setBounds (line.removeFromLeft (170));
        bufferNote.setBounds (a.removeFromTop (34).withTrimmedLeft (150));
        a.removeFromTop (4);
        audioStatus.setBounds (a.removeFromTop (30).withTrimmedLeft (150));

        a.removeFromTop (14);
        auto mh = a.removeFromTop (24);
        multiTitle.setBounds (mh.removeFromLeft (460));
        multiRefreshButton.setBounds (mh.removeFromLeft (150).reduced (0, 1));
        multiHelp.setBounds (a.removeFromTop (32));
        a.removeFromTop (4);
        multiViewport.setBounds (a);
        multiPanel.setSize (juce::jmax (300, multiViewport.getMaximumVisibleWidth()), multiPanel.heightFor());
    }

    // 2. Entrées / sorties Windows
    ioViewport.setBounds (body.withWidth (juce::jmin (body.getWidth(), 680)));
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
        modeBox.setBounds (bottom.removeFromRight (320));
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
        configCaption.setBounds (s.removeFromTop (20));
        auto block = s.removeFromTop (190);
        const int buttonW = juce::jmin (180, block.getWidth() / 3);
        configList.setBounds (block.withWidth (juce::jmin (block.getWidth() - buttonW - 10, 560)));
        auto buttons = configList.getBounds().withX (configList.getRight() + 10).withWidth (buttonW);
        for (auto* b : { &configLoadButton, &configOverwriteButton, &configNewButton, &configRenameButton, &configDeleteButton })
        {
            b->setBounds (buttons.removeFromTop (30));
            buttons.removeFromTop (6);
        }
        s.removeFromTop (10);
        auto line = s.removeFromTop (30);
        saveButton.setBounds (line.removeFromLeft (150));
        line.removeFromLeft (8);
        loadButton.setBounds (line.removeFromLeft (150));
        line.removeFromLeft (8);
        revealButton.setBounds (line.removeFromLeft (170));
        if (Modules::isEnabled (Modules::obs))
        {
            line.removeFromLeft (10);
            obsMegaDockBtn.setBounds (line.removeFromLeft (230));
        }
        s.removeFromTop (6);
        sessionInfo.setBounds (s.removeFromTop (22).withWidth (juce::jmin (s.getWidth(), 900)));
        s.removeFromTop (14);
        trayMinToggle.setBounds (s.removeFromTop (28).withWidth (760));
        trayCloseToggle.setBounds (s.removeFromTop (28).withWidth (760));
        autoStartToggle.setBounds (s.removeFromTop (28).withWidth (760));
        s.removeFromTop (12);
        alignToggle.setBounds (s.removeFromTop (28).withWidth (860));
        auto line2 = s.removeFromTop (30);
        alignButton.setBounds (line2.removeFromLeft (190).reduced (0, 2));
        line2.removeFromLeft (10);
        if (vaioRenameButton.isVisible())
        {
            vaioRenameButton.setBounds (line2.removeFromLeft (260).reduced (0, 2));
            line2.removeFromLeft (10);
        }
        alignInfo.setBounds (line2.withWidth (juce::jmin (line2.getWidth(), 900)));
        s.removeFromTop (12);
        updateAutoToggle.setBounds (s.removeFromTop (28).withWidth (760));
        auto line3 = s.removeFromTop (30);
        updateCheckButton.setBounds (line3.removeFromLeft (210).reduced (0, 2));
        line3.removeFromLeft (10);
        updateStatus.setBounds (line3.withWidth (juce::jmin (line3.getWidth(), 680)));
        auto line4 = s.removeFromTop (30);
        updateChannelCaption.setBounds (line4.removeFromLeft (190));
        updateChannelBox.setBounds (line4.removeFromLeft (470).reduced (0, 2));
    }

    // 6. Affichage
    {
        auto d = body;
        themeCaption.setBounds (d.removeFromTop (24));
        themeNote.setBounds (d.removeFromTop (20).withWidth (juce::jmin (d.getWidth(), 900)));
        d.removeFromTop (6);
        const int pickerW = juce::jmin (d.getWidth(), 920);
        const int pickerH = themePicker.idealHeight (pickerW);
        themePicker.setBounds (d.removeFromTop (pickerH).withWidth (pickerW));
        d.removeFromTop (14);
        auto line = d.removeFromTop (30);
        scaleCaption.setBounds (line.removeFromLeft (170));
        scaleBox.setBounds (line.removeFromLeft (300).reduced (0, 2));
        d.removeFromTop (8);
        scaleNote.setBounds (d.removeFromTop (54).withWidth (juce::jmin (d.getWidth(), 900)));
        d.removeFromTop (10);
        auto langLine = d.removeFromTop (30);
        languageCaption.setBounds (langLine.removeFromLeft (170));
        languageBox.setBounds (langLine.removeFromLeft (300).reduced (0, 2));
        languageNote.setBounds (d.removeFromTop (22).withWidth (juce::jmin (d.getWidth(), 900)));
        d.removeFromTop (16);
        animToggle.setBounds (d.removeFromTop (28).withWidth (juce::jmin (d.getWidth(), 900)));
        infoViewToggle.setBounds (d.removeFromTop (28).withWidth (juce::jmin (d.getWidth(), 900)));
    }

    // 7. VB-Matrix / VASIO (2 lignes de boutons bien espacées : jamais de débordement)
    {
        auto m = body;
        matrixAutoToggle.setBounds (m.removeFromTop (28).withWidth (860));
        m.removeFromTop (4);
        auto line1 = m.removeFromTop (30);
        matrixSyncButton.setBounds (line1.removeFromLeft (226).reduced (0, 2));
        line1.removeFromLeft (10);
        matrixRestartButton.setBounds (line1.removeFromLeft (246).reduced (0, 2));
        m.removeFromTop (6);
        auto line2 = m.removeFromTop (30);
        matrixEnableVaioButton.setBounds (line2.removeFromLeft (180).reduced (0, 2));
        line2.removeFromLeft (10);
        matrixDisableUnusedButton.setBounds (line2.removeFromLeft (236).reduced (0, 2));
        m.removeFromTop (6);
        matrixStatus.setBounds (m.removeFromTop (24).withWidth (juce::jmin (m.getWidth(), 900)));
        m.removeFromTop (6);
        matrixViewport.setBounds (m);
        matrixPanel.setSize (juce::jmax (200, matrixViewport.getMaximumVisibleWidth()), matrixPanel.heightFor (matrixViewport.getMaximumVisibleWidth()));
    }

    // 8. VBAN réseau
    {
        auto v = body;
        vbanLocalIpLabel.setBounds (v.removeFromTop (24).withWidth (juce::jmin (v.getWidth(), 900)));
        vbanHelpLabel.setBounds (v.removeFromTop (32).withWidth (juce::jmin (v.getWidth(), 900)));
        v.removeFromTop (6);
        auto btns = v.removeFromTop (30);
        vbanAddInBtn.setBounds (btns.removeFromLeft (240).reduced (0, 1));
        btns.removeFromLeft (12);
        vbanAddOutBtn.setBounds (btns.removeFromLeft (240).reduced (0, 1));
        v.removeFromTop (8);

        // zone Whitelist / Blacklist ancrée en bas pour rester toujours accessible
        auto filterArea = v.removeFromBottom (138);
        v.removeFromBottom (8);
        auto filterCols = filterArea.removeFromTop (96);
        const int halfW = (filterCols.getWidth() - 14) / 2;
        auto leftCol = filterCols.removeFromLeft (halfW);
        filterCols.removeFromLeft (14);
        auto rightCol = filterCols;
        vbanWhitelistLabel.setBounds (leftCol.removeFromTop (20));
        vbanWhitelistEdit.setBounds (leftCol);
        vbanBlacklistLabel.setBounds (rightCol.removeFromTop (20));
        vbanBlacklistEdit.setBounds (rightCol);
        filterArea.removeFromTop (8);
        auto fBar = filterArea.removeFromTop (30);
        vbanSaveFiltersBtn.setBounds (fBar.removeFromLeft (230).reduced (0, 1));
        fBar.removeFromLeft (12);
        vbanFilterStatus.setBounds (fBar);

        vbanViewport.setBounds (v);
        vbanPanel.setSize (juce::jmax (300, vbanViewport.getMaximumVisibleWidth()), vbanPanel.heightFor());
    }

    // 9. TASCAM
    {
        auto t = body;
        profileInfo.setBounds (t.removeFromTop (160));
        t.removeFromTop (8);
        dspNote.setBounds (t.removeFromTop (56));
        t.removeFromTop (10);
        auto line = t.removeFromTop (30);
        diagButton.setBounds (line.removeFromLeft (210));
        line.removeFromLeft (10);
        asioPanelButton2.setBounds (line.removeFromLeft (180));
        line.removeFromLeft (10);
        exportProfileButton.setBounds (line.removeFromLeft (196));
    }

    // 10. Journal (logs)
    {
        auto lg = body;
        auto bar = lg.removeFromTop (30);
        logRefreshButton.setBounds (bar.removeFromLeft (128).reduced (0, 2));
        bar.removeFromLeft (10);
        logCopyButton.setBounds (bar.removeFromLeft (164).reduced (0, 2));
        bar.removeFromLeft (10);
        logRevealButton.setBounds (bar.removeFromLeft (154).reduced (0, 2));
        bar.removeFromLeft (14);
        logPrevToggle.setBounds (bar.removeFromLeft (250));
        lg.removeFromTop (6);
        logPathLabel.setBounds (lg.removeFromTop (20));
        lg.removeFromTop (6);
        logViewer.setBounds (lg);
    }

    // Modules
    {
        auto mo = body;
        for (int i = 0; i < moduleToggles.size(); ++i)
        {
            moduleToggles[i]->setBounds (mo.removeFromTop (26).withWidth (juce::jmin (mo.getWidth(), 700)));
            moduleNotes[i]->setBounds (mo.removeFromTop (20).withTrimmedLeft (28).withWidth (juce::jmin (mo.getWidth(), 860)));
            mo.removeFromTop (10);
        }
        mo.removeFromTop (8);
        welcomeButton.setBounds (mo.removeFromTop (32).withWidth (360).reduced (0, 2));
    }

    // 11. À propos
    {
        auto a = body;
        aboutVersion.setBounds (a.removeFromTop (26));
        a.removeFromTop (4);
        aboutText.setBounds (a.removeFromTop (84).withWidth (juce::jmin (a.getWidth(), 900)));
        a.removeFromTop (10);
        if (AppInfo::hasPatreon())
        {
            patreonButton.setBounds (a.removeFromTop (36).withWidth (260).reduced (0, 2));
            a.removeFromTop (12);
        }
        auto line = a.removeFromTop (30);
        for (auto* b : { &guideButton, &githubButton, &releasesButton, &licenseButton })
        {
            b->setBounds (line.removeFromLeft (180).reduced (0, 2));
            line.removeFromLeft (8);
        }
    }
}

void SettingsView::refreshLogs()
{
    const auto dir = AppInfo::dataFolder();
    const auto f = dir.getChildFile (logPrevToggle.getToggleState() ? "diligence-precedent.log" : "diligence.log");
    logPathLabel.setText (f.getFullPathName(), juce::dontSendNotification);
    if (! f.existsAsFile())
    {
        logViewer.setText (fr ("Aucun fichier journal trouvé à cet emplacement."), false);
        return;
    }
    auto text = f.loadFileAsString();
    if (text.length() > 200000)
        text = "...\n" + text.substring (text.length() - 200000);
    logViewer.setText (text, false);
    logViewer.moveCaretToEnd();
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

void SettingsView::refreshConfigs()
{
    const auto keep = selectedConfig();
    configFiles = core.listConfigs();
    shownConfigName = core.getCurrentConfigName();
    configList.updateContent();
    int row = configFiles.indexOf (keep);
    if (row < 0)
        for (int i = 0; i < configFiles.size(); ++i)
            if (AppCore::configNameOf (configFiles[i]) == shownConfigName) row = i;
    if (row >= 0) configList.selectRow (row);
    else          configList.deselectAllRows();
    configList.repaint();
    updateConfigButtons();
}

juce::File SettingsView::selectedConfig() const
{
    const int r = configList.getSelectedRow();
    return juce::isPositiveAndBelow (r, configFiles.size()) ? configFiles[r] : juce::File();
}

void SettingsView::updateConfigButtons()
{
    const bool sel = selectedConfig().existsAsFile();
    for (auto* b : { &configLoadButton, &configOverwriteButton, &configRenameButton, &configDeleteButton })
        b->setEnabled (sel);
}

void SettingsView::ConfigListModel::paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected)
{
    if (! juce::isPositiveAndBelow (row, owner.configFiles.size()))
        return;
    const auto& f = owner.configFiles.getReference (row);
    const auto name = AppCore::configNameOf (f);
    const bool current = name == owner.shownConfigName;
    g.fillAll (selected ? Colours::accent.withAlpha (0.25f) : (row % 2 ? Colours::panel : Colours::panel.darker (0.12f)));
    if (current)
    {
        g.setColour (Colours::lcd);
        g.fillRect (0, 0, 3, h);
    }
    g.setColour (Colours::text);
    g.setFont (juce::FontOptions (13.5f, current ? juce::Font::bold : juce::Font::plain));
    g.drawText (name, 14, 0, w - 200, h, juce::Justification::centredLeft, true);
    g.setColour (Colours::textDim);
    g.setFont (juce::FontOptions (11.5f));
    g.drawText ((current ? fr ("en cours  ·  ") : juce::String()) + f.getLastModificationTime().formatted ("%d/%m/%Y %H:%M"),
                w - 190, 0, 180, h, juce::Justification::centredRight);
}

void SettingsView::ConfigListModel::listBoxItemDoubleClicked (int row, const juce::MouseEvent&)
{
    if (juce::isPositiveAndBelow (row, owner.configFiles.size()))
        Configs::load (owner.core, owner.configFiles[row]);
}

void SettingsView::refreshScaleBox()
{
    shownScaleChoice = UiPrefs::getScaleChoice();
    scaleBox.clear (juce::dontSendNotification);
    // taille automatique pour cet écran (la valeur appliquée quand aucune taille n'est choisie)
    const double autoScale = UiPrefs::getAutoScale();
    scaleBox.addItem (fr ("Automatique (") + juce::String (juce::roundToInt (autoScale * 100.0)) + fr (" % pour cet écran)"), 1);
    const auto& steps = UiPrefs::scaleSteps();
    for (int i = 0; i < steps.size(); ++i)
        scaleBox.addItem (juce::String (juce::roundToInt (steps[i] * 100.0)) + " %", i + 2);
    int sel = 1;
    for (int i = 0; i < steps.size(); ++i)
        if (shownScaleChoice > 0.0 && std::abs (steps[i] - shownScaleChoice) < 0.001)
            sel = i + 2;
    scaleBox.setSelectedId (sel, juce::dontSendNotification);
}

void SettingsView::timerCallback()
{
    if (! juce::approximatelyEqual (shownScaleChoice, UiPrefs::getScaleChoice()))   // Ctrl + / Ctrl - pendant que la page est ouverte
        refreshScaleBox();
    if (current == session && isShowing() && (shownConfigName != core.getCurrentConfigName() || ++configPoll % 20 == 0))
        refreshConfigs();   // enregistrée depuis la barre du haut, ou fichier ajouté dans le dossier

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
    if (alignInfo.getText() != core.getWindowsAlignSummary())
        alignInfo.setText (core.getWindowsAlignSummary(), juce::dontSendNotification);
    if (vaioRenameButton.isVisible() != (core.getUnnamedVaioCount() > 0))
    {
        vaioRenameButton.setVisible (core.getUnnamedVaioCount() > 0);
        resized();
    }
    if (current == vbmatrix)
    {
        int onlineCount = 0;
        for (auto& sl : core.getMatrixModel().getSlots())
            if (sl.online) ++onlineCount;
        const auto d = MatrixEngine::describe() + fr ("  ·  ") + juce::String (onlineCount)
                     + fr (" slot(s) actif(s) affiché(s) sur la Grille  ·  ")
                     + juce::String ((int) core.getMatrixModel().getPoints().size()) + fr (" point(s) VB-Matrix");
        if (matrixStatus.getText() != d)
            matrixStatus.setText (d, juce::dontSendNotification);
        matrixPanel.sync();
    }
    if (current == vban)
    {
        if (vbanLocalIpLabel.getText().contains ("…"))
        {
            const auto ips = Vban::localIpAddresses();
            vbanLocalIpLabel.setText (fr ("Adresse IP de ce PC (à indiquer sur l'émetteur distant) : ")
                                      + (ips.isEmpty() ? juce::String ("127.0.0.1") : ips.joinIntoString ("  /  ")),
                                      juce::dontSendNotification);
        }
        vbanPanel.updateStatus();
    }
    if (current == tascam)
    {
        juce::String info;
        info << core.profile.displayName << "  :  " << core.profile.numInputs() << fr (" entrées, ")
             << core.profile.numOutputs() << " sorties\n\n";
        for (auto& n : core.profile.notes)
            info << "-  " << n << "\n";
        if (profileInfo.getText() != info)
            profileInfo.setText (info, juce::dontSendNotification);
    }
    mappingList.repaint();
}

//==============================================================================
void SettingsView::exportActiveProfile()
{
    auto profile = core.profile;
    // Un profil générique (« generic:Nom du pilote ») reçoit un identifiant valide tiré du nom du pilote.
    if (profile.status == "generic" || ! profile.id.containsOnly ("abcdefghijklmnopqrstuvwxyz0123456789-"))
    {
        juce::String id;
        for (auto c : profile.displayName.toLowerCase())
            id << (juce::CharacterFunctions::isLetterOrDigit (c) && c < 128 ? juce::String::charToString (c) : juce::String ("-"));
        while (id.contains ("--"))
            id = id.replace ("--", "-");
        profile.id = id.trimCharactersAtStart ("-").trimCharactersAtEnd ("-").substring (0, 64);
        if (profile.id.isEmpty())
            profile.id = "mon-interface";
        profile.status = "community";
    }

    const auto folder = AppInfo::dataFolder().getChildFile ("profiles");
    folder.createDirectory();
    const auto file = folder.getChildFile (profile.id + ".json");
    if (file.replaceWithText (juce::JSON::toString (ProfileRegistry::toJson (profile))))
    {
        juce::Logger::writeToLog (fr ("Profil exporté : ") + file.getFullPathName());
        file.revealToUser();
    }
    else
    {
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, fr ("Exporter le profil"),
                                                fr ("Impossible d'écrire ") + file.getFullPathName());
    }
}

//==============================================================================
void SettingsView::VbanPanel::loadFromConfig()
{
    rows.clear();
    auto entries = Vban::getEntries();
    if (entries.empty())
    {
        Vban::Endpoint defIn;
        defIn.input = true; defIn.port = 6980; defIn.stream = "Stream1";
        entries.push_back (defIn);
    }

    auto makeRow = [this] (const Vban::Endpoint& ep)
    {
        auto* r = rows.add (new Row());
        r->dirBox.addItem (fr ("Réception (IN)"), 1);
        r->dirBox.addItem (fr ("Émission (OUT)"), 2);
        r->dirBox.setSelectedId (ep.input ? 1 : 2, juce::dontSendNotification);

        r->hostEd.setTextToShowWhenEmpty (ep.input ? fr ("(toutes IP)") : fr ("IP destination (ex. 192.168.1.20)"), Colours::textDim);
        r->hostEd.setText (ep.input ? juce::String() : (ep.host.isEmpty() ? "192.168.1.20" : ep.host), juce::dontSendNotification);
        r->hostEd.setEnabled (! ep.input);

        r->portEd.setInputRestrictions (5, "0123456789");
        r->portEd.setText (juce::String (ep.port > 0 ? ep.port : 6980), juce::dontSendNotification);

        r->streamEd.setInputRestrictions (16);
        r->streamEd.setTextToShowWhenEmpty (ep.input ? fr ("Nom ou * (tous)") : fr ("Nom du flux"), Colours::textDim);
        r->streamEd.setText (ep.stream.isEmpty() ? (ep.input ? "*" : "Stream1") : ep.stream, juce::dontSendNotification);

        r->statusLabel.setFont (juce::FontOptions (11.5f));
        r->statusLabel.setColour (juce::Label::textColourId, Colours::textDim);

        r->dirBox.onChange = [this, r]
        {
            const bool isIn = r->dirBox.getSelectedId() == 1;
            r->hostEd.setEnabled (! isIn);
            if (! isIn && r->hostEd.getText().trim().isEmpty())
                r->hostEd.setText ("192.168.1.20", juce::dontSendNotification);
            if (isIn && r->streamEd.getText().trim().isEmpty())
                r->streamEd.setText ("*", juce::dontSendNotification);
            saveToConfig();
        };
        for (auto* ed : { &r->hostEd, &r->portEd, &r->streamEd })
        {
            ed->onFocusLost = [this] { saveToConfig(); };
            ed->onReturnKey = [this] { saveToConfig(); };
        }
        r->delBtn.setTooltip (fr ("Supprimer ce flux VBAN"));
        r->delBtn.onClick = [this, r]
        {
            rows.removeObject (r);
            saveToConfig();
            if (auto* p = getParentComponent()) p->resized();
            resized();
            repaint();
        };
        r->routeBtn.setTooltip (fr ("Affecter directement ce flux VBAN à un Groupe ou une entrée / sortie de Diligence"));
        r->routeBtn.onClick = [this, r]
        {
            saveToConfig();
            Vban::Endpoint cur;
            cur.input = (r->dirBox.getSelectedId() == 1);
            cur.host = r->hostEd.getText().trim();
            cur.port = juce::jlimit (1, 65535, r->portEd.getText().getIntValue());
            cur.stream = r->streamEd.getText().trim();
            if (cur.stream.isEmpty()) cur.stream = cur.input ? "*" : "Stream1";
            if (! cur.input && cur.host.isEmpty()) cur.host = "127.0.0.1";
            const auto devName = cur.name();

            juce::PopupMenu m;
            if (cur.input)
            {
                m.addSectionHeader (fr ("Envoyer « ") + devName + fr (" » vers un groupe :"));
                for (int b = 0; b < AudioEngine::numBuses; ++b)
                    m.addItem (100 + b, core.engine.getBusName (b));
                m.addSeparator();
                m.addItem (10, fr ("Ouvrir seulement dans une entrée externe libre"));
            }
            else
            {
                m.addSectionHeader (fr ("Envoyer vers « ") + devName + fr (" » depuis :"));
                m.addItem (200, "MASTER");
                for (int b = 0; b < AudioEngine::numBuses; ++b)
                    m.addItem (201 + b, core.engine.getBusName (b));
            }
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&r->routeBtn), [this, devName, isIn = cur.input] (int res)
            {
                if (res <= 0) return;
                if (isIn)
                {
                    int slot = -1;
                    for (int a = 0; a < AudioEngine::numExtIns; ++a)
                        if (core.getExtInKind (a) == AppCore::ExtInKind::Device && core.getExtInTarget (a) == devName)
                            slot = a;
                    if (slot < 0)
                    {
                        slot = core.firstFreeExtIn();
                        if (slot >= 0)
                            core.setExtIn (slot, AppCore::ExtInKind::Device, devName);
                    }
                    if (slot >= 0 && res >= 100 && res < 100 + AudioEngine::numBuses)
                    {
                        const int b = res - 100;
                        core.matrix.setGain (core.engine.sourceForExtIn (slot, 0), core.engine.destForBus (b, 0), 1.0f);
                        core.matrix.setGain (core.engine.sourceForExtIn (slot, 1), core.engine.destForBus (b, 1), 1.0f);
                    }
                }
                else
                {
                    const int srcL = res == 200 ? core.engine.sourceForMaster (0) : core.engine.sourceForBus (res - 201, 0);
                    const int srcR = res == 200 ? core.engine.sourceForMaster (1) : core.engine.sourceForBus (res - 201, 1);
                    core.setSourceSentToDevice (srcL, srcR, devName, true);
                }
                updateStatus();
            });
        };

        for (auto* c : std::initializer_list<juce::Component*> { &r->dirBox, &r->hostEd, &r->portEd, &r->streamEd, &r->statusLabel, &r->routeBtn, &r->delBtn })
            r->addAndMakeVisible (c);
        addAndMakeVisible (r);
    };

    for (auto& e : entries)
        makeRow (e);
    updateStatus();
    resized();
}

void SettingsView::VbanPanel::saveToConfig()
{
    std::vector<Vban::Endpoint> list;
    for (auto* r : rows)
    {
        Vban::Endpoint e;
        e.input = (r->dirBox.getSelectedId() == 1);
        e.host = r->hostEd.getText().trim();
        e.port = juce::jlimit (1, 65535, r->portEd.getText().getIntValue() > 0 ? r->portEd.getText().getIntValue() : 6980);
        e.stream = r->streamEd.getText().trim();
        if (e.stream.isEmpty()) e.stream = e.input ? "*" : "Stream1";
        if (! e.input && e.host.isEmpty()) e.host = "127.0.0.1";
        list.push_back (e);
    }
    Vban::setEntries (list);
    updateStatus();
}

void SettingsView::VbanPanel::addEndpoint (bool isInput)
{
    auto list = Vban::getEntries();
    Vban::Endpoint e;
    e.input = isInput;
    e.port = 6980;
    e.host = isInput ? juce::String() : juce::String ("192.168.1.20");
    e.stream = isInput ? "*" : ("Stream" + juce::String ((int) list.size() + 1));
    list.push_back (e);
    Vban::setEntries (list);
    loadFromConfig();
}

void SettingsView::VbanPanel::updateStatus()
{
    for (auto* r : rows)
    {
        Vban::Endpoint e;
        e.input = (r->dirBox.getSelectedId() == 1);
        e.host = r->hostEd.getText().trim();
        e.port = juce::jlimit (1, 65535, r->portEd.getText().getIntValue() > 0 ? r->portEd.getText().getIntValue() : 6980);
        e.stream = r->streamEd.getText().trim();
        if (e.stream.isEmpty()) e.stream = e.input ? "*" : "Stream1";
        if (! e.input && e.host.isEmpty()) e.host = "127.0.0.1";
        const auto devName = e.name();

        juce::String st = fr ("Prêt (non branché)");
        bool active = false;
        if (e.input)
        {
            for (int a = 0; a < AudioEngine::numExtIns; ++a)
                if (core.getExtInKind (a) == AppCore::ExtInKind::Device && core.getExtInTarget (a) == devName)
                {
                    st = core.getExtInStatus (a);
                    active = true;
                    break;
                }
        }
        else
        {
            for (int v = 0; v < AudioEngine::numExtOuts; ++v)
                if (core.getExtOutDevice (v) == devName)
                {
                    st = core.getExtOutStatus (v);
                    active = true;
                    break;
                }
        }
        if (r->statusLabel.getText() != st)
        {
            r->statusLabel.setText (st, juce::dontSendNotification);
            r->statusLabel.setColour (juce::Label::textColourId, active ? Colours::on : Colours::textDim);
        }
    }
}

void SettingsView::VbanPanel::paint (juce::Graphics& g)
{
    for (auto* r : rows)
    {
        auto b = r->getBounds().toFloat().reduced (1.0f, 2.0f);
        g.setColour (Colours::panelLight);
        g.fillRoundedRectangle (b, 4.0f);
        g.setColour (r->dirBox.getSelectedId() == 1 ? Colours::ext : Colours::output);
        g.fillRect (b.removeFromLeft (3.0f));
    }
}

void SettingsView::VbanPanel::resized()
{
    int y = 4;
    const int w = getWidth();
    for (auto* r : rows)
    {
        r->setBounds (0, y, w, 40);
        auto line = r->getLocalBounds().reduced (10, 6);
        r->dirBox.setBounds (line.removeFromLeft (140));
        line.removeFromLeft (6);
        r->hostEd.setBounds (line.removeFromLeft (155));
        line.removeFromLeft (6);
        r->portEd.setBounds (line.removeFromLeft (68));
        line.removeFromLeft (6);
        r->streamEd.setBounds (line.removeFromLeft (130));
        line.removeFromLeft (8);
        r->delBtn.setBounds (line.removeFromRight (30));
        line.removeFromRight (6);
        r->routeBtn.setBounds (line.removeFromRight (96));
        line.removeFromRight (6);
        r->statusLabel.setBounds (line);
        y += 44;
    }
}

//==============================================================================
void SettingsView::MultiInterfacePanel::rebuild()
{
    rows.clear();
    removeAllChildren();

    auto addDevices = [this] (bool isInput)
    {
        for (auto& name : core.listSecondaryHardwareDevices (isInput))
        {
            Row row;
            row.isInput = isInput;
            row.name = name;
            row.toggle = std::make_unique<juce::ToggleButton> ((isInput ? fr ("[Entrée] ") : fr ("[Sortie] ")) + name);
            row.toggle->setToggleState (core.isSecondaryDeviceEnabled (isInput, name), juce::dontSendNotification);
            row.toggle->onClick = [this, isInput, name, btn = row.toggle.get()]
            {
                const auto err = core.setSecondaryDeviceEnabled (isInput, name, btn->getToggleState());
                if (err.isNotEmpty())
                {
                    btn->setToggleState (! btn->getToggleState(), juce::dontSendNotification);
                    juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Multi-interface", err);
                }
                updateStatus();
            };
            row.status = std::make_unique<juce::Label>();
            row.status->setFont (juce::FontOptions (12.0f));
            row.status->setJustificationType (juce::Justification::centredRight);
            addAndMakeVisible (*row.toggle);
            addAndMakeVisible (*row.status);
            rows.push_back (std::move (row));
        }
    };

    addDevices (false);
    addDevices (true);

    if (rows.empty())
    {
        emptyLabel.setText (fr ("Aucune interface audio Windows secondaire détectée (cliquez « Actualiser la liste » ou « Réparer service Windows »)."),
                            juce::dontSendNotification);
        emptyLabel.setFont (juce::FontOptions (12.5f));
        emptyLabel.setColour (juce::Label::textColourId, Colours::textDim);
        addAndMakeVisible (emptyLabel);
    }

    updateStatus();
    resized();
}

void SettingsView::MultiInterfacePanel::updateStatus()
{
    for (auto& row : rows)
    {
        const bool enabled = core.isSecondaryDeviceEnabled (row.isInput, row.name);
        row.toggle->setToggleState (enabled, juce::dontSendNotification);
        const auto st = core.getSecondaryDeviceStatus (row.isInput, row.name);
        row.status->setText (st, juce::dontSendNotification);
        row.status->setColour (juce::Label::textColourId,
                               ! enabled ? Colours::textDim
                                         : st.startsWithIgnoreCase ("Actif") ? Colours::on : Colours::solo);
    }
}

void SettingsView::MultiInterfacePanel::resized()
{
    if (rows.empty())
    {
        emptyLabel.setBounds (getLocalBounds().reduced (6, 8));
        return;
    }
    int y = 4;
    const int w = getWidth();
    for (auto& row : rows)
    {
        auto line = juce::Rectangle<int> (0, y, w, 26);
        row.status->setBounds (line.removeFromRight (juce::jmin (260, w / 3)));
        line.removeFromRight (8);
        row.toggle->setBounds (line);
        y += 30;
    }
}

//==============================================================================
SettingsView::ThemePicker::ThemePicker()
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

int SettingsView::ThemePicker::idealHeight (int width) const
{
    const int cols = juce::jmax (2, juce::jmin (4, width / 215));
    const int n = (int) Colours::themes().size();
    const int rows = (n + cols - 1) / cols;
    return rows * 56 + juce::jmax (0, rows - 1) * 8;
}

juce::Rectangle<int> SettingsView::ThemePicker::cardBounds (int idx) const
{
    const int cols = juce::jmax (2, juce::jmin (4, getWidth() / 215));
    constexpr int gap = 8, cardH = 56;
    const int cardW = (getWidth() - gap * (cols - 1)) / cols;
    const int col = idx % cols, row = idx / cols;
    return { col * (cardW + gap), row * (cardH + gap), cardW, cardH };
}

int SettingsView::ThemePicker::indexAt (juce::Point<int> pt) const
{
    const int n = (int) Colours::themes().size();
    for (int i = 0; i < n; ++i)
        if (cardBounds (i).contains (pt))
            return i;
    return -1;
}

void SettingsView::ThemePicker::paint (juce::Graphics& g)
{
    const auto& list = Colours::themes();
    const auto activeId = UiPrefs::themeId();

    for (int i = 0; i < (int) list.size(); ++i)
    {
        const auto& t = list[(size_t) i];
        const bool active = activeId == t.id;
        const bool over = i == hovered;
        const auto r = cardBounds (i).toFloat().reduced (0.5f);

        // Carte dans les vraies couleurs du thème (aperçu en direct !)
        g.setColour (juce::Colour (t.panel));
        g.fillRoundedRectangle (r, 8.0f);

        // Bandeau haut dégradé accent → accentInk
        auto topBar = r.withHeight (4.0f).reduced (1.0f, 0.0f);
        juce::ColourGradient grad (juce::Colour (t.accent), topBar.getX(), topBar.getY(),
                                   juce::Colour (t.accentInk), topBar.getRight(), topBar.getY(), false);
        g.setGradientFill (grad);
        g.fillRoundedRectangle (topBar, 2.0f);

        // Bordure : épaisse et lumineuse si actif, douce sinon
        g.setColour (active ? Colours::accent : (over ? Colours::accent.withAlpha (0.7f) : juce::Colour (t.border)));
        g.drawRoundedRectangle (r, 8.0f, active ? 2.0f : 1.0f);

        // 4 pastilles de couleurs (fond, surface, accent 1, accent 2)
        auto inner = cardBounds (i).reduced (10, 8);
        inner.removeFromTop (4);
        auto swatchRow = inner.removeFromBottom (14);
        const juce::uint32 swatches[4] = { t.background, t.raised, t.accent, t.accentInk };
        for (int s = 0; s < 4; ++s)
        {
            auto dot = swatchRow.removeFromLeft (14).toFloat().reduced (1.0f);
            g.setColour (juce::Colour (swatches[s]));
            g.fillEllipse (dot);
            g.setColour (juce::Colour (t.border));
            g.drawEllipse (dot, 0.8f);
            swatchRow.removeFromLeft (5);
        }

        // Badge "ACTIF" à droite si sélectionné
        if (active)
        {
            g.setColour (juce::Colour (t.accent));
            g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
            g.drawText ("ACTIF", swatchRow, juce::Justification::centredRight);
        }

        // Nom du thème dans sa vraie couleur de texte
        g.setColour (juce::Colour (t.text));
        g.setFont (juce::FontOptions (12.5f, active ? juce::Font::bold : juce::Font::plain));
        g.drawFittedText (fr (t.name), inner, juce::Justification::centredLeft, 1, 0.85f);
    }
}

void SettingsView::ThemePicker::mouseMove (const juce::MouseEvent& e)
{
    const int idx = indexAt (e.getPosition());
    if (idx != hovered)
    {
        hovered = idx;
        repaint();
    }
}

void SettingsView::ThemePicker::mouseExit (const juce::MouseEvent&)
{
    if (hovered != -1)
    {
        hovered = -1;
        repaint();
    }
}

void SettingsView::ThemePicker::mouseDown (const juce::MouseEvent& e)
{
    const int idx = indexAt (e.getPosition());
    if (juce::isPositiveAndBelow (idx, (int) Colours::themes().size()))
        UiPrefs::setThemeId (Colours::themes()[(size_t) idx].id);
}

} // namespace diligence
