#include "Language.h"
#include "BinaryData.h"

namespace diligence::Language
{

juce::StringArray availableCodes() { return { "auto", "fr", "en" }; }

juce::String resolve (const juce::String& choice)
{
    if (choice == "fr" || choice == "en")
        return choice;
    return juce::SystemStats::getUserLanguage().startsWithIgnoreCase ("fr") ? "fr" : "en";
}

void apply (const juce::String& choice)
{
    const auto code = resolve (choice);
    if (code == "fr")
    {
        juce::LocalisedStrings::setCurrentMappings (nullptr);
        return;
    }

    int size = 0;
    if (auto* data = BinaryData::getNamedResource ((code + "_txt").toRawUTF8(), size))
        juce::LocalisedStrings::setCurrentMappings (new juce::LocalisedStrings (juce::String::fromUTF8 (data, size), false));
}

} // namespace diligence::Language
