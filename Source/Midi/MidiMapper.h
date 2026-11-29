#pragma once

#include <juce_audio_devices/juce_audio_devices.h>
#include "../Core/Parameter.h"

namespace diligence
{

/**
    Mappage MIDI générique : n'importe quel contrôleur (M-Audio Oxygen 49,
    contrôleur DIY, surface Mackie…) peut piloter n'importe quel paramètre.

    - "MIDI Learn" : clic droit sur un contrôle → bouger le potard/fader/bouton.
    - Messages pris en charge : CC 7 bits, Note On (bouton), Pitch Bend 14 bits.
    - Modes : absolu (potards, faders), relatif (encodeurs sans fin, 2 conventions),
      bascule (boutons → mute/solo), momentané.
*/
class MidiMapper : public juce::MidiInputCallback
{
public:
    enum class MessageType { CC, Note, PitchBend };

    enum class Mode
    {
        Absolute,           // 0..127 → min..max
        RelativeTwosComp,   // 1..63 = +, 65..127 = - (Behringer, nombreux DIY)
        RelativeOffset64,   // 64 = 0, >64 = +, <64 = - (Arturia, certaines surfaces)
        Toggle,             // chaque appui inverse la valeur
        Momentary           // appuyé = On, relâché = Off
    };

    struct Mapping
    {
        MessageType type = MessageType::CC;
        int channel = 1;              // 1..16, 0 = n'importe quel canal
        int number = 0;               // n° CC ou note (ignoré pour pitch bend)
        juce::String paramId;
        Mode mode = Mode::Absolute;
        float minNorm = 0.0f, maxNorm = 1.0f;   // sous-plage normalisée
    };

    explicit MidiMapper (ParameterStore& store);

    //==============================================================================
    /** Prochain message MIDI reçu → lié à ce paramètre. */
    void startLearning (const juce::String& paramId);
    void cancelLearning();
    bool isLearning() const;
    juce::String getLearningParamId() const;

    void addMapping (const Mapping& m);
    void removeMappingsFor (const juce::String& paramId);
    void clearMappings();
    juce::Array<Mapping> getMappings() const;
    juce::String describeMappingFor (const juce::String& paramId) const;

    /** Appelé (thread message) quand un apprentissage se termine. */
    std::function<void (const Mapping&)> onLearned;

    /** Dernier message reçu, pour l'affichage "activité MIDI". */
    juce::String getLastMessageDescription() const;

    juce::var toVar() const;
    void fromVar (const juce::var& v);

    static juce::String describe (const Mapping& m);

    //==============================================================================
    void handleIncomingMidiMessage (juce::MidiInput* source, const juce::MidiMessage& message) override;

    /** Traite un message (accessible aux tests). */
    void handleMessage (const juce::MidiMessage& message);

private:
    static bool matches (const Mapping& m, MessageType type, int channel, int number);
    void apply (const Mapping& m, Parameter& p, int value7or14, bool isPress, bool is14bit);

    ParameterStore& store;
    mutable juce::CriticalSection lock;   // jamais pris par le thread audio
    juce::Array<Mapping> mappings;
    juce::String learningParamId;
    juce::String lastMessage;
};

} // namespace diligence
