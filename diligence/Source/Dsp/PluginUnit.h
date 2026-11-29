#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "FxUnit.h"
#include <optional>

namespace diligence
{

/** Un plugin VST3 dans la chaîne FX d'une piste. */
class PluginUnit : public FxUnit
{
public:
    PluginUnit (std::unique_ptr<juce::AudioPluginInstance> instance, juce::PluginDescription description);
    ~PluginUnit() override;

    Kind getKind() const noexcept override         { return Kind::Plugin; }
    juce::String getName() const override          { return description.name; }
    void prepare (double sampleRate, int maxBlockSize) override;
    void process (float* const* channels, int numChannels, int numSamples) noexcept override;
    bool isBypassed() const noexcept override      { return bypassed.load (std::memory_order_relaxed); }
    void setBypassed (bool b) override             { bypassed.store (b, std::memory_order_relaxed); }
    int getLatencySamples() const noexcept override { return instance->getLatencySamples(); }

    juce::AudioPluginInstance& getInstance() noexcept           { return *instance; }
    const juce::PluginDescription& getDescription() const noexcept { return description; }

    /** Vrai si le plugin a été vu ignorer son entrée droite (pour l'information de l'interface). */
    bool ignoresRight() const noexcept { return rightIgnored.load (std::memory_order_relaxed); }

    /** État du plugin (réglages) en base64, pour la session. Thread message. */
    juce::String getStateBase64() const;
    void setStateBase64 (const juce::String& state);

private:
    std::unique_ptr<juce::AudioPluginInstance> instance;
    juce::PluginDescription description;
    juce::AudioBuffer<float> scratch;
    juce::MidiBuffer midi;
    int numPluginChannels = 2;
    bool prepared = false;
    std::atomic<bool> bypassed { false }, rightIgnored { false };
};

/**
    Plugins VST3 connus de Diligence : recherche dans les dossiers (C:\Program Files\Common Files\VST3 par défaut),
    liste mémorisée dans %APPDATA%\Diligence\plugins.xml, création des instances.
*/
class PluginHost
{
public:
    PluginHost();

    juce::AudioPluginFormatManager formats;
    juce::KnownPluginList list;

    /** Dossiers parcourus par la recherche (défaut du format VST3 + dossiers ajoutés). */
    juce::StringArray getSearchFolders() const;
    void setSearchFolders (const juce::StringArray& folders);

    /** Parcourt les dossiers (à appeler depuis un fil secondaire). `progress` reçoit (0..1, nom du fichier).
        Renvoie le nombre de plugins connus à la fin. Un plugin qui fait planter la recherche est ignoré la fois suivante. */
    int scan (const std::function<bool (float, const juce::String&)>& progressShouldContinue);

    /** Ajoute un fichier .vst3 précis. Renvoie un message d'erreur, vide si tout va bien. */
    juce::String addFile (const juce::File& file);

    std::unique_ptr<PluginUnit> create (const juce::PluginDescription& desc, double sampleRate, int blockSize, juce::String& error);

    /** Description d'après le XML sauvegardé dans une session (vide si illisible). */
    static std::optional<juce::PluginDescription> descriptionFromXml (const juce::String& xml);

    void save() const;

private:
    juce::File getSettingsFile() const;
    juce::StringArray extraFolders;
};

} // namespace diligence
