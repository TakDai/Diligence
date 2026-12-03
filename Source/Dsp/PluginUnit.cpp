#include "PluginUnit.h"
#include "../Core/Text.h"

namespace diligence
{

PluginUnit::PluginUnit (std::unique_ptr<juce::AudioPluginInstance> inst, juce::PluginDescription desc)
    : instance (std::move (inst)), description (std::move (desc))
{
}

PluginUnit::~PluginUnit()
{
    if (prepared)
        instance->releaseResources();
}

void PluginUnit::prepare (double sampleRate, int maxBlockSize)
{
    if (prepared)
        instance->releaseResources();

    // stéréo de préférence ; sinon on garde la configuration proposée par le plugin
    instance->enableAllBuses();
    juce::AudioProcessor::BusesLayout stereo;
    if (instance->getBusCount (true) > 0)  stereo.inputBuses.add (juce::AudioChannelSet::stereo());
    if (instance->getBusCount (false) > 0) stereo.outputBuses.add (juce::AudioChannelSet::stereo());
    for (int i = 1; i < instance->getBusCount (true); ++i)  stereo.inputBuses.add (juce::AudioChannelSet::disabled());
    for (int i = 1; i < instance->getBusCount (false); ++i) stereo.outputBuses.add (juce::AudioChannelSet::disabled());
    if (! instance->setBusesLayout (stereo))
        instance->enableAllBuses();

    numPluginChannels = juce::jmax (2, instance->getTotalNumInputChannels(), instance->getTotalNumOutputChannels());
    juce::Logger::writeToLog ("Plugin " + description.name + " : " + juce::String (instance->getTotalNumInputChannels()) + " in / "
                              + juce::String (instance->getTotalNumOutputChannels()) + " out ("
                              + instance->getBusesLayout().getMainInputChannelSet().getDescription() + " -> "
                              + instance->getBusesLayout().getMainOutputChannelSet().getDescription() + ")");
    scratch.setSize (numPluginChannels, maxBlockSize, false, true, false);
    midi.ensureSize (1024);

    instance->setRateAndBufferSizeDetails (sampleRate, maxBlockSize);
    instance->prepareToPlay (sampleRate, maxBlockSize);
    prepared = true;
}

void PluginUnit::process (float* const* channels, int numChannels, int numSamples) noexcept
{
    if (! prepared || numSamples > scratch.getNumSamples())
        return;

    const bool stereoIn = numChannels > 1 && channels[1] != nullptr;
    scratch.copyFrom (0, 0, channels[0], numSamples);
    scratch.copyFrom (1, 0, stereoIn ? channels[1] : channels[0], numSamples);
    for (int c = 2; c < numPluginChannels; ++c)
        scratch.clear (c, 0, numSamples);

    // vue sur le tampon préalloué (pas d'allocation : moins de 32 canaux)
    juce::AudioBuffer<float> view (scratch.getArrayOfWritePointers(), numPluginChannels, numSamples);
    midi.clear();
    {
        // Jamais d'attente sur le thread audio (#5) : si l'interface tient le verrou du plugin
        // (chargement d'un état, ouverture de l'éditeur…), ce bloc passe sans traitement.
        const juce::ScopedTryLock sl (instance->getCallbackLock());
        if (! sl.isLocked() || instance->isSuspended())
            return;
        instance->processBlock (view, midi);
    }

    const bool stereoOut = instance->getTotalNumOutputChannels() > 1;
    if (stereoOut)   // plugin qui ne traite que la gauche : sa droite brute (ou muette) est remplacée par la gauche traitée
        if (fixIgnoredRight (channels[0], stereoIn ? channels[1] : channels[0],
                             view.getWritePointer (0), view.getWritePointer (1), numSamples))
            rightIgnored.store (true, std::memory_order_relaxed);

    if (stereoIn)
    {
        juce::FloatVectorOperations::copy (channels[0], view.getReadPointer (0), numSamples);
        juce::FloatVectorOperations::copy (channels[1], view.getReadPointer (stereoOut ? 1 : 0), numSamples);
    }
    else if (stereoOut)
    {
        // voie mono dans un plugin stéréo : on remet les deux côtés ensemble
        juce::FloatVectorOperations::copyWithMultiply (channels[0], view.getReadPointer (0), 0.5f, numSamples);
        juce::FloatVectorOperations::addWithMultiply (channels[0], view.getReadPointer (1), 0.5f, numSamples);
    }
    else
        juce::FloatVectorOperations::copy (channels[0], view.getReadPointer (0), numSamples);
}

juce::String PluginUnit::getStateBase64() const
{
    juce::MemoryBlock mb;
    instance->getStateInformation (mb);
    return mb.toBase64Encoding();
}

void PluginUnit::setStateBase64 (const juce::String& state)
{
    juce::MemoryBlock mb;
    if (state.isNotEmpty() && mb.fromBase64Encoding (state) && mb.getSize() > 0)
        instance->setStateInformation (mb.getData(), (int) mb.getSize());
}

//==============================================================================
PluginHost::PluginHost()
{
    formats.addFormat (new juce::VST3PluginFormat());

    if (auto xml = juce::parseXML (getSettingsFile()))
    {
        if (auto* known = xml->getChildByName ("KNOWNPLUGINS"))
            list.recreateFromXml (*known);
        if (auto* folders = xml->getChildByName ("FOLDERS"))
            for (auto* f : folders->getChildIterator())
                extraFolders.addIfNotAlreadyThere (f->getStringAttribute ("path"));
    }
}

juce::File PluginHost::getSettingsFile() const
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
        .getChildFile ("Diligence").getChildFile ("plugins.xml");
}

void PluginHost::save() const
{
    juce::XmlElement root ("DILIGENCEPLUGINS");
    auto* folders = root.createNewChildElement ("FOLDERS");
    for (auto& f : extraFolders)
        folders->createNewChildElement ("FOLDER")->setAttribute ("path", f);
    if (auto known = list.createXml())
    {
        known->setTagName ("KNOWNPLUGINS");
        root.addChildElement (known.release());
    }
    getSettingsFile().getParentDirectory().createDirectory();
    root.writeTo (getSettingsFile());
}

juce::StringArray PluginHost::getSearchFolders() const
{
    juce::StringArray all;
    for (auto* f : formats.getFormats())
    {
        const auto def = f->getDefaultLocationsToSearch();
        for (int i = 0; i < def.getNumPaths(); ++i)
            all.addIfNotAlreadyThere (def[i].getFullPathName());
    }
    for (auto& f : extraFolders)
        all.addIfNotAlreadyThere (f);
    return all;
}

void PluginHost::setSearchFolders (const juce::StringArray& folders)
{
    extraFolders.clear();
    juce::StringArray defaults;
    for (auto* f : formats.getFormats())
    {
        const auto def = f->getDefaultLocationsToSearch();
        for (int i = 0; i < def.getNumPaths(); ++i)
            defaults.add (def[i].getFullPathName());
    }
    for (auto& f : folders)
        if (! defaults.contains (f))
            extraFolders.addIfNotAlreadyThere (f);
    save();
}

int PluginHost::scan (const std::function<bool (float, const juce::String&)>& progressShouldContinue)
{
    const auto pedal = getSettingsFile().getSiblingFile ("plugins-scan-en-cours.txt");
    juce::FileSearchPath path;
    for (auto& f : getSearchFolders())
        if (juce::File (f).isDirectory())
            path.add (juce::File (f));

    for (auto* format : formats.getFormats())
    {
        juce::PluginDirectoryScanner scanner (list, *format, path, true, pedal, false);
        juce::String name;
        for (;;)
        {
            if (progressShouldContinue != nullptr && ! progressShouldContinue (scanner.getProgress(), scanner.getNextPluginFileThatWillBeScanned()))
                break;
            if (! scanner.scanNextFile (true, name))
                break;
        }
    }
    save();
    return list.getNumTypes();
}

juce::String PluginHost::addFile (const juce::File& file)
{
    juce::OwnedArray<juce::PluginDescription> found;
    for (auto* format : formats.getFormats())
        if (format->fileMightContainThisPluginType (file.getFullPathName()))
            list.scanAndAddFile (file.getFullPathName(), true, found, *format);
    save();
    return found.isEmpty() ? fr ("Aucun plugin VST3 trouvé dans « ") + file.getFileName() + fr (" ».") : juce::String();
}

std::unique_ptr<PluginUnit> PluginHost::create (const juce::PluginDescription& desc, double sampleRate, int blockSize, juce::String& error)
{
    auto instance = formats.createPluginInstance (desc, sampleRate, blockSize, error);
    if (instance == nullptr)
    {
        if (error.isEmpty())
            error = fr ("Impossible d'ouvrir le plugin « ") + desc.name + fr (" ».");
        return nullptr;
    }
    return std::make_unique<PluginUnit> (std::move (instance), desc);
}

std::optional<juce::PluginDescription> PluginHost::descriptionFromXml (const juce::String& xml)
{
    juce::PluginDescription d;
    if (auto e = juce::parseXML (xml))
        if (d.loadFromXml (*e))
            return d;
    return std::nullopt;
}

} // namespace diligence
