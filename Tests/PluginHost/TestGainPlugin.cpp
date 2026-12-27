// Plugin VST3 minimal (gain) qui sert uniquement à tester l'hébergement VST3 de Diligence.
#include <juce_audio_processors/juce_audio_processors.h>

class TestGainProcessor : public juce::AudioProcessor
{
public:
    TestGainProcessor()
        : AudioProcessor (BusesProperties().withInput ("In", juce::AudioChannelSet::stereo())
                                           .withOutput ("Out", juce::AudioChannelSet::stereo()))
    {
        addParameter (gainDb = new juce::AudioParameterFloat (juce::ParameterID { "gain", 1 }, "Gain", -24.0f, 24.0f, -6.0f));
    }

    const juce::String getName() const override              { return "DiligenceTestGain"; }
    void prepareToPlay (double, int) override                 {}
    void releaseResources() override                          {}
    bool isBusesLayoutSupported (const BusesLayout& l) const override
    {
        return l.getMainInputChannelSet() == l.getMainOutputChannelSet() && ! l.getMainInputChannelSet().isDisabled();
    }
    void processBlock (juce::AudioBuffer<float>& b, juce::MidiBuffer&) override
    {
        b.applyGain (juce::Decibels::decibelsToGain (gainDb->get()));
    }
    // createEditor() est privé depuis JUCE 8.0.13 : on surcharge la méthode publique
    // createEditorIfNeeded() (WrapperComponent), qui délègue ici à l'éditeur générique.
    juce::Component* createEditorIfNeeded() override { return new juce::GenericAudioProcessorEditor (*this); }
    bool hasEditor() const override                           { return true; }
    bool acceptsMidi() const override                         { return false; }
    bool producesMidi() const override                        { return false; }
    double getTailLengthSeconds() const override              { return 0.0; }
    int getNumPrograms() override                             { return 1; }
    int getCurrentProgram() override                          { return 0; }
    void setCurrentProgram (int) override                     {}
    const juce::String getProgramName (int) override          { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock& mb) override { juce::MemoryOutputStream (mb, false).writeFloat (gainDb->get()); }
    void setStateInformation (const void* d, int size) override
    {
        if (size >= 4)
            *gainDb = juce::MemoryInputStream (d, (size_t) size, false).readFloat();
    }

private:
    juce::AudioParameterFloat* gainDb = nullptr;
};

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new TestGainProcessor(); }
