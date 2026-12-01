#pragma once

#include <juce_core/juce_core.h>
#include "ClockBridge.h"
#include "AsioShare.h"

namespace diligence::DawBridge
{
    /** Noms des 4 paires stéréo dans les listes de périphériques (entrées = sorties du DAW, sorties = entrées du DAW). */
    juce::StringArray listDevices (bool inputs);

    /** Décode un nom « Diligence ASIO (DAW 1-2) » / « Diligence ASIO → DAW 1-2 ». */
    bool parseEndpoint (const juce::String& deviceName, bool& isInput, int& pairIndex);

    inline bool isDawDevice (const juce::String& n) { return n.startsWith ("Diligence ASIO"); }

    /** Pont actif entre un ClockBridge de Diligence et une paire de `Local\DiligenceAsio`. */
    class Session : private juce::Thread
    {
    public:
        Session (ClockBridge& b, bool isInput, int pairIndex, double engineRate, int engineBlock);
        ~Session() override;

        bool start();
        void stop();
        bool isRunning() const    { return isThreadRunning(); }
        juce::String getStatus() const;

    private:
        void run() override;

        ClockBridge& bridge;
        const bool input;
        const int pair;
        const double engineRate;
        const int engineBlock;
        asioshare::Mapping mapping;
        std::atomic<int> activeRate { 0 };
        std::atomic<bool> dawConnected { false };
    };
}
