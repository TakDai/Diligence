#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "Controls.h"
#include "../Core/AppCore.h"

namespace diligence
{

/** Onglet "Interface & MIDI" : périphérique ASIO, panneau TASCAM, liens MIDI, session. */
class SettingsView : public juce::Component, private juce::ListBoxModel, private juce::Timer
{
public:
    explicit SettingsView (AppCore& core);
    ~SettingsView() override;

    void paint (juce::Graphics& g) override;
    void resized() override;

private:
    // ListBoxModel
    int getNumRows() override;
    void paintListBoxItem (int row, juce::Graphics& g, int width, int height, bool selected) override;
    void selectedRowsChanged (int lastRowSelected) override;

    void timerCallback() override;
    void refreshMappings();

    AppCore& core;
    juce::AudioDeviceSelectorComponent deviceSelector;

    void refreshInterfaceCard();
    juce::Rectangle<int> interfaceCard;
    juce::Label ifTitle, rateCaption, bufferCaption, bufferNote, dspNote;
    juce::ComboBox rateBox, bufferBox;
    juce::TextButton asioPanelButton { "Panneau du pilote" };
    juce::TextButton diagButton { "Diagnostic du pilote" };
    juce::String lastDeviceKey;
    juce::TextButton saveButton { "Enregistrer la session..." };
    juce::TextButton loadButton { "Ouvrir une session..." };
    juce::Label profileInfo;

    juce::Label midiTitle, midiActivity;
    juce::ListBox mappingList;
    juce::ComboBox modeBox;
    juce::TextButton deleteMapping { "Supprimer le lien" };
    juce::Array<MidiMapper::Mapping> mappings;

    std::unique_ptr<juce::FileChooser> chooser;
};

} // namespace diligence
