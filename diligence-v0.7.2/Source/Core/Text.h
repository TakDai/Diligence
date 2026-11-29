#pragma once

#include <juce_core/juce_core.h>

namespace diligence
{

/**
    Texte français (UTF-8) → juce::String.
    juce::String ("é") interprète l'octet comme ASCII (et déclenche une assertion en Debug),
    donc tous les littéraux accentués passent par fr(). Les sources sont en UTF-8 (/utf-8 sous MSVC).
*/
inline juce::String fr (const char* utf8) { return juce::String::fromUTF8 (utf8); }

} // namespace diligence
