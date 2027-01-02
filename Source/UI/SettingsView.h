#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "Controls.h"
#include "RoutingView.h"
#include "FxView.h"
#include "../Core/AppCore.h"

namespace diligence
{

/**
    Page PARAMÈTRES : menu de sections à gauche, contenu à droite.
      1. Interface audio  (pilote, périphérique, fréquence, buffer, panneau du pilote)
      2. Entrées / sorties Windows  (applis, périphériques, VB-Cable)
      3. Contrôleurs MIDI  (entrées actives, liens MIDI Learn)
      4. Plugins VST3  (dossiers, recherche, liste)
      5. Session  (enregistrer, ouvrir, emplacement)
      6. Affichage  (taille d'affichage, animations, aide au survol)
      7. TASCAM US-16x08  (profil, DSP Mixer, diagnostic du pilote)
*/
class SettingsView : public juce::Component, private juce::ListBoxModel, private juce::Timer
{
public:
    explicit SettingsView (AppCore& core);
    ~SettingsView() override;

    void paint (juce::Graphics& g) override;
    void resized() override;
    void paintOverChildren (juce::Graphics& g) override { navIndicator.paint (g); }
    void showSection (int index);
    static constexpr int sessionSectionIndex = 4;   // Session (configurations)
    static constexpr int displaySectionIndex = 5;   // Affichage (thèmes)

private:
    enum Section { audio = 0, external, midiSection, plugins, session, display, modulesSection, vbmatrix, vban, tascam, logs, about, numSections };
    bool isSectionAvailable (int section) const;
    NavIndicator navIndicator { *this, true };

    // ListBoxModel (liens MIDI)
    int getNumRows() override;
    void paintListBoxItem (int row, juce::Graphics& g, int width, int height, bool selected) override;
    void selectedRowsChanged (int lastRowSelected) override;

    void timerCallback() override;
    void refreshMappings();
    void refreshAudio();
    void refreshMidiInputs();
    void refreshPlugins();
    void applyDevice (const juce::String& inputName, const juce::String& outputName);

    juce::Label& makeLabel (const juce::String& text, int section, float size = 12.5f, bool bold = false, bool dim = false);
    template <typename C> C& add (C& c, int section) { addChildComponent (c); sectionComps[(size_t) section].push_back (&c); return c; }

    AppCore& core;
    int current = audio;
    std::array<std::vector<juce::Component*>, numSections> sectionComps;
    juce::OwnedArray<juce::TextButton> navButtons;
    juce::OwnedArray<juce::Label> labels;
    juce::Rectangle<int> content;

    // 1. Interface audio
    juce::Label* audioTitle = nullptr;
    juce::Label *typeCaption = nullptr, *inCaption = nullptr, *outCaption = nullptr, *rateCaption = nullptr, *bufferCaption = nullptr;
    juce::ComboBox typeBox, inBox, outBox, rateBox, bufferBox;
    juce::Label audioStatus, bufferNote;
    juce::TextButton findTascamButton { fr ("Détecter ASIO") };
    juce::TextButton repairAudioServiceButton { fr ("Réparer service Windows") };
    juce::TextButton asioPanelButton { fr ("Panneau du pilote") };

    // Multi-interface : interfaces audio secondaires simultanées (entrées / sorties matérielles via ClockBridge)
    juce::Label multiTitle, multiHelp;
    juce::TextButton multiRefreshButton { fr ("Actualiser la liste") };
    struct MultiInterfacePanel : public juce::Component
    {
        explicit MultiInterfacePanel (AppCore& c) : core (c) {}
        struct Row
        {
            bool isInput = false;
            juce::String name;
            std::unique_ptr<juce::ToggleButton> toggle;
            std::unique_ptr<juce::Label> status;
        };
        void rebuild();
        void updateStatus();
        int heightFor() const { return juce::jmax (54, (int) rows.size() * 30 + 8); }
        void resized() override;
        AppCore& core;
        std::vector<Row> rows;
        juce::Label emptyLabel;
    };
    MultiInterfacePanel multiPanel { core };
    juce::Viewport multiViewport;
    juce::String lastDeviceKey;

    // 2. Entrées / sorties Windows
    juce::Viewport ioViewport;
    ExternalIoPanel ioPanel;
    juce::Label ioHelp;

    // 3. MIDI
    juce::Label midiActivity;
    juce::OwnedArray<juce::ToggleButton> midiInputToggles;
    juce::StringArray midiInputIds;
    juce::ListBox mappingList;
    juce::ComboBox modeBox;
    juce::TextButton deleteMapping { fr ("Supprimer le lien") };
    juce::Array<MidiMapper::Mapping> mappings;
    juce::Label *midiInputsTitle = nullptr, *mappingTitle = nullptr;

    // 4. Plugins VST3
    juce::Label pluginCount, foldersCaption;
    juce::TextEditor foldersEditor, pluginListText;
    juce::TextButton scanButton { fr ("Rechercher les plugins") };
    juce::TextButton addFolderButton { fr ("Ajouter un dossier…") };
    juce::TextButton addFileButton { fr ("Ajouter un fichier .vst3…") };

    // 5. Session : configurations nommées
    struct ConfigListModel : public juce::ListBoxModel
    {
        explicit ConfigListModel (SettingsView& o) : owner (o) {}
        int getNumRows() override { return owner.configFiles.size(); }
        void paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected) override;
        void listBoxItemDoubleClicked (int row, const juce::MouseEvent&) override;
        void selectedRowsChanged (int) override { owner.updateConfigButtons(); }
        SettingsView& owner;
    };
    ConfigListModel configModel { *this };
    juce::ListBox configList;
    juce::Array<juce::File> configFiles;
    juce::String shownConfigName;
    int configPoll = 0;
    juce::Label configCaption;
    juce::TextButton configLoadButton { fr ("Charger") };
    juce::TextButton configOverwriteButton { fr ("Enregistrer ici") };
    juce::TextButton configNewButton { fr ("Nouvelle...") };
    juce::TextButton configRenameButton { fr ("Renommer...") };
    juce::TextButton configDeleteButton { fr ("Supprimer") };
    void refreshConfigs();
    void updateConfigButtons();
    juce::File selectedConfig() const;

    juce::TextButton saveButton { fr ("Exporter...") };
    juce::TextButton loadButton { fr ("Importer...") };
    juce::TextButton revealButton { fr ("Ouvrir le dossier") };
    juce::ToggleButton infoViewToggle { fr ("Aide au survol : une barre en bas décrit l'élément sous la souris (comme l'Info View d'Ableton)") };
    juce::ToggleButton trayMinToggle { fr ("Le bouton « réduire » cache Diligence dans la zone de notification (icône près de l'horloge)") };
    juce::ToggleButton alignToggle { fr ("Windows suit Diligence : fréquence des VBMatrix et des périphériques utilisés, volume des VBMatrix à 100 %") };
    juce::TextButton alignButton { fr ("Aligner maintenant") };
    juce::Label alignInfo;
    juce::TextButton vaioRenameButton { fr ("Rendre leur nom aux VBMatrix") };
    juce::ToggleButton trayCloseToggle { fr ("Le bouton « fermer » cache aussi Diligence au lieu de quitter (quitter : clic droit sur l'icône)") };
    juce::ToggleButton autoStartToggle { fr ("Démarrer avec Windows (directement dans la zone de notification)") };
    juce::ToggleButton updateAutoToggle { fr ("Proposer automatiquement les mises à jour à l'ouverture de Diligence") };
    juce::TextButton updateCheckButton { fr ("Vérifier les mises à jour") };
    juce::Label updateStatus;
    juce::Label updateChannelCaption;
    juce::ComboBox updateChannelBox;
    juce::Label sessionInfo;
    std::unique_ptr<juce::FileChooser> chooser;

    // 7. VB-Matrix : un interrupteur par slot (VAIO, VASIO, VBAN…), reflété sur la grille et envoyé à VB-Matrix
    struct MatrixSlotsPanel : public juce::Component
    {
        explicit MatrixSlotsPanel (AppCore& c) : core (c) {}
        void rebuild()
        {
            toggles.clear();
            ids.clear();
            for (auto& sl : core.getMatrixModel().getSlots())
            {
                juce::String caption = sl.suid;
                if (sl.label.isNotEmpty() && sl.label != sl.suid)
                    caption << "  (" << sl.label << ")";
                caption << " · " << sl.numIns << "x" << sl.numOuts;
                auto* t = toggles.add (new juce::ToggleButton (caption));
                const auto suid = sl.suid;
                t->setToggleState (sl.online, juce::dontSendNotification);
                t->setTooltip (fr ("Active ce slot dans VB-Matrix et l'affiche dans la Grille de routage"));
                t->onClick = [this, t, suid] { core.setMatrixSlotOnline (suid, t->getToggleState()); };
                addAndMakeVisible (t);
                ids.add (suid);
            }
            resized();
        }
        void sync()
        {
            if (toggles.size() != (int) core.getMatrixModel().getSlots().size()) { rebuild(); return; }
            for (int i = 0; i < toggles.size(); ++i)
                if (auto* sl = core.getMatrixModel().findSlot (ids[i]))
                    if (sl->online != toggles[i]->getToggleState() && ! toggles[i]->isMouseButtonDown())
                        toggles[i]->setToggleState (sl->online, juce::dontSendNotification);
        }
        int heightFor (int w) const
        {
            const int cols = juce::jmax (1, w / 300);
            return ((toggles.size() + cols - 1) / cols) * 28 + 8;
        }
        void resized() override
        {
            const int cols = juce::jmax (1, getWidth() / 300), cw = getWidth() / cols;
            for (int i = 0; i < toggles.size(); ++i)
                toggles[i]->setBounds ((i % cols) * cw, (i / cols) * 28, cw - 6, 26);
        }
        AppCore& core;
        juce::OwnedArray<juce::ToggleButton> toggles;
        juce::StringArray ids;
    };
    MatrixSlotsPanel matrixPanel { core };
    juce::Viewport matrixViewport;
    juce::ToggleButton matrixAutoToggle { fr ("Lancer VB-Matrix automatiquement avec Diligence (caché)") };
    juce::TextButton matrixSyncButton { fr ("Renvoyer le patch maintenant") };
    juce::TextButton matrixRestartButton { fr ("Redémarrer VB-Matrix & appliquer") };
    juce::TextButton matrixEnableVaioButton { fr ("Activer les 8 VAIO") };
    juce::TextButton matrixDisableUnusedButton { fr ("Désactiver les slots inutilisés") };
    juce::Label matrixStatus;

    // 8. VBAN réseau natif (interface visuelle par cartes : + Réception / + Émission)
    struct VbanPanel : public juce::Component
    {
        struct Row : public juce::Component
        {
            juce::ComboBox dirBox;
            juce::TextEditor hostEd, portEd, streamEd;
            juce::Label statusLabel;
            juce::TextButton routeBtn { fr ("Brancher…") };
            juce::TextButton delBtn { "X" };
        };

        explicit VbanPanel (AppCore& c) : core (c) {}
        void loadFromConfig();
        void saveToConfig();
        void updateStatus();
        void addEndpoint (bool isInput);
        int heightFor() const { return juce::jmax (64, rows.size() * 44 + 8); }
        void resized() override;
        void paint (juce::Graphics& g) override;

        AppCore& core;
        juce::OwnedArray<Row> rows;
    };
    VbanPanel vbanPanel { core };
    juce::Viewport vbanViewport;
    juce::Label vbanLocalIpLabel, vbanHelpLabel;
    juce::TextButton vbanAddInBtn { fr ("+ Recevoir un flux (VBAN IN)") };
    juce::TextButton vbanAddOutBtn { fr ("+ Envoyer un flux (VBAN OUT)") };
    juce::Label vbanWhitelistLabel, vbanBlacklistLabel, vbanFilterStatus;
    juce::TextEditor vbanWhitelistEdit, vbanBlacklistEdit;
    juce::TextButton vbanSaveFiltersBtn { fr ("Appliquer les filtres") };
    juce::TextButton obsMegaDockBtn { fr ("Ouvrir MegaDock OBS (copier URL)") };

    // 6. Affichage
    juce::Label themeCaption, themeNote;
    struct ThemePicker : public juce::Component
    {
        ThemePicker();
        void paint (juce::Graphics& g) override;
        void mouseMove (const juce::MouseEvent& e) override;
        void mouseExit (const juce::MouseEvent&) override;
        void mouseDown (const juce::MouseEvent& e) override;
        int indexAt (juce::Point<int> pt) const;
        juce::Rectangle<int> cardBounds (int idx) const;
        int idealHeight (int width) const;
        int hovered = -1;
    };
    ThemePicker themePicker;
    juce::Label scaleCaption, scaleNote;
    juce::ComboBox scaleBox;
    juce::Label languageCaption, languageNote;
    juce::ComboBox languageBox;
    juce::ToggleButton animToggle { fr ("Animations de l'interface : onglets, volets et changements de page en douceur (très courtes, sans effet sur le son)") };
    void refreshScaleBox();
    double shownScaleChoice = -1.0;

    // 9. TASCAM / Diagnostic matériel
    juce::Label profileInfo, dspNote;
    juce::TextButton diagButton { fr ("Diagnostic du pilote") };
    juce::TextButton exportProfileButton { fr ("Exporter le profil") };
    void exportActiveProfile();
    juce::TextButton asioPanelButton2 { fr ("Panneau du pilote") };

    // 10. Journal (logs)
    juce::TextButton logRefreshButton { fr ("Actualiser") };
    juce::ToggleButton logPrevToggle { fr ("Afficher le journal précédent") };
    juce::TextButton logCopyButton { fr ("Copier le journal") };
    juce::TextButton logRevealButton { fr ("Ouvrir le fichier") };

    // Modules : ce que l'interface affiche pour ce setup
    juce::OwnedArray<juce::ToggleButton> moduleToggles;
    juce::OwnedArray<juce::Label> moduleNotes;
    juce::TextButton welcomeButton { fr ("Relancer l'assistant de premier lancement") };

    // 11. À propos
    juce::Label aboutVersion, aboutText;
    juce::TextButton patreonButton { fr ("Soutenir sur Patreon") };
    juce::TextButton guideButton { fr ("Guide de démarrage") };
    juce::TextButton githubButton { fr ("Code source (GitHub)") };
    juce::TextButton releasesButton { fr ("Toutes les versions") };
    juce::TextButton licenseButton { fr ("Licence AGPLv3") };
    juce::Label logPathLabel;
    juce::TextEditor logViewer;
    void refreshLogs();
};

} // namespace diligence
