// Implémentation vide pour les plateformes autres que Windows (compilation et tests sous Linux).
#include "AppCapture.h"

namespace diligence
{

struct AppCapture::Impl {};

AppCapture::AppCapture (ClockBridge& b) : bridge (b) {}
AppCapture::~AppCapture() = default;
juce::Array<AudioAppInfo> AppCapture::listAudioApps()        { return {}; }
bool AppCapture::start (juce::uint32, const juce::String&, double) { return false; }
bool AppCapture::startSystem (double)                         { return false; }
void AppCapture::stop()                                       { pid = 0; appName.clear(); }
bool AppCapture::isRunning() const                            { return false; }
juce::String AppCapture::getLastError() const                 { return "Capture d'applis : Windows uniquement"; }
bool AppCapture::isSupported()                                { return false; }

bool AppRouting::isSupported()                                { return false; }
juce::Array<AudioSessionInfo> AppRouting::listSessions()      { return {}; }
juce::String AppRouting::setOutput (juce::uint32, const juce::String&) { return "Windows uniquement"; }
juce::String AppRouting::getOutput (juce::uint32)             { return {}; }

} // namespace diligence
