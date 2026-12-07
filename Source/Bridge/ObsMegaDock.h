#pragma once

#include <juce_core/juce_core.h>
#include "../Audio/AudioEngine.h"
#include "../Routing/RoutingMatrix.h"
#include <memory>

namespace diligence
{

/**
    Serveur HTTP local (127.0.0.1:17420) pour le panneau « Diligence MegaDock » dans OBS Studio.
    - Dans OBS Studio : Docks → Docks de navigateur personnalisés → http://127.0.0.1:17420/megadock
    - Affiche en direct le Master et tous les Groupes/Bus (noms, vu-mètres stéréo, faders, MUTE)
      et permet de les piloter directement depuis OBS.
*/
class ObsMegaDockServer : private juce::Thread
{
public:
    static constexpr int defaultPort = 17420;
    static juce::String dockUrl() { return "http://127.0.0.1:" + juce::String (defaultPort) + "/megadock"; }

    ObsMegaDockServer (AudioEngine& engine, RoutingMatrix& matrix);
    ~ObsMegaDockServer() override;

    bool start();
    void stop();
    bool isListening() const noexcept { return listening.load(); }

    /** Construit le JSON d'état (Master + 16 bus) ; utilisable aussi dans les tests unitaires. */
    juce::String buildStateJson() const;

private:
    void run() override;
    void handleClient (std::unique_ptr<juce::StreamingSocket> client);
    static juce::String buildMegaDockHtml();

    AudioEngine& engine;
    RoutingMatrix& matrix;
    std::unique_ptr<juce::StreamingSocket> server;
    std::atomic<bool> listening { false };
};

} // namespace diligence
