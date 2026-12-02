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
bool AppCapture::startEndpoint (const juce::String&, double)   { return false; }
juce::uint64 AppCapture::getFramesReceived() const               { return 0; }
float AppCapture::takePeak()                                    { return 0.0f; }
void AppCapture::stop()                                       { pid = 0; appName.clear(); }
bool AppCapture::isRunning() const                            { return false; }
juce::String AppCapture::getLastError() const                 { return "Capture d'applis : Windows uniquement"; }
bool AppCapture::isSupported()                                { return false; }

bool AppRouting::isSupported()                                { return false; }
juce::Array<AudioSessionInfo> AppRouting::listSessions()      { return {}; }
juce::String AppRouting::setOutput (juce::uint32, const juce::String&) { return "Windows uniquement"; }
juce::String AppRouting::getOutput (juce::uint32)             { return {}; }
juce::Array<AudioSessionInfo> AppRouting::listWindowApps()     { return {}; }
juce::Array<juce::uint32> AppRouting::rootProcesses (const juce::Array<juce::uint32>& pids) { return pids; }
juce::Array<AppRouting::VaioEndpoint> AppRouting::listVaioEndpoints (bool)   { return {}; }
juce::String AppRouting::renameEndpoint (const juce::String&, const juce::String&) { return "Windows uniquement"; }
bool AppRouting::isElevated()                                    { return false; }
juce::String AppRouting::renameEndpointsElevated (const juce::StringArray&) { return "Windows uniquement"; }
juce::String AppRouting::setDefaultOutput (const juce::String&) { return "Windows uniquement"; }
juce::String AppRouting::getDefaultOutput()                    { return {}; }
juce::String AppRouting::checkAudioService()                   { return {}; }
juce::String AppRouting::restartAudioService()                 { return "Windows uniquement"; }
AppRouting::AlignReport AppRouting::alignEndpoints (int, const juce::StringArray&, const juce::StringArray&) { return {}; }

} // namespace diligence
