#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "Controls.h"
#include "RoutingView.h"
#include "../Core/AppCore.h"

namespace diligence
{

/**
    Page PARAMÈTRES : menu de sections à gauche, contenu à droite.
      1. Interface audio  (pilote, périphérique, fréquence, buffer, panneau du pilote)
      2. Entrées / sorties Windows  (applis, périphériques, VB-Cable)
      3. Contrôleurs MIDI  (entrées actives, liens MIDI Learn)
      4. Session  (enregistrer, ouvrir, emplacement)
      5. TASCAM US-16x08  (profil, DSP Mixer, diagnostic du pilote)
*/
class SettingsView : public juce::Component, private juce::ListBoxModel, private juce::Timer
{
public:
    explicit SettingsView (AppCore& core);
    ~SettingsView() override;

    void paint (juce::Graphics& g) override;
    void resized() override;
    void showSection (int index);

private:
    enum Section { audio = 0, external, midiSection, session, tascam, numSections };

    // ListBoxModel (liens MIDI)
    int getNumRows() override;
    void paintListBoxItem (int row, juce::Graphics& g, int width, int height, bool selected) override;
    void selectedRowsChanged (int lastRowSelected) override;

    void timerCallback() override;
    void refreshMappings();
    void refreshAudio();
    void refreshMidiInputs();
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
    juce::TextButton findTascamButton { "Rechercher la TASCAM" };
    juce::TextButton asioPanelButton { "Panneau du pilote" };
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
    juce::TextButton deleteMapping { "Supprimer le lien" };
    juce::Array<MidiMapper::Mapping> mappings;
    juce::Label *midiInputsTitle = nullptr, *mappingTitle = nullptr;

    // 4. Session
    juce::TextButton saveButton { "Enregistrer sous..." };
    juce::TextButton loadButton { "Ouvrir une session..." };
    juce::TextButton revealButton { "Ouvrir le dossier" };
    juce::ToggleButton infoViewToggle { fr ("Aide au survol : une barre en bas décrit l'élément sous la souris (comme l'Info View d'Ableton)") };
    juce::Label sessionInfo;
    std::unique_ptr<juce::FileChooser> chooser;

    // 5. TASCAM
    juce::Label profileInfo, dspNote;
    juce::TextButton diagButton { "Diagnostic du pilote" };
    juce::TextButton asioPanelButton2 { "Panneau du pilote" };
};

} // namespace diligence
