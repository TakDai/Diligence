#include "DawBridge.h"
#include "../Core/Text.h"
#include <array>
#include <chrono>
#include <thread>

#if JUCE_WINDOWS
 #include <windows.h>
 #include <mmsystem.h>
#endif

namespace diligence::DawBridge
{

namespace
{
    juce::String pairLabel (int p)
    {
        return juce::String (p * 2 + 1) + "-" + juce::String (p * 2 + 2);
    }

    int targetFramesFor (int engineBlock) noexcept
    {
        return juce::jmax (engineBlock * 3 + 256, 768);
    }

    struct TimerResolutionGuard
    {
       #if JUCE_WINDOWS
        TimerResolutionGuard()  { timeBeginPeriod (1); }
        ~TimerResolutionGuard() { timeEndPeriod (1); }
       #endif
    };
}

juce::StringArray listDevices (bool inputs)
{
    juce::StringArray out;
    for (int p = 0; p < (int) asioshare::numPairs; ++p)
    {
        if (inputs)
            out.add ("Diligence ASIO (DAW " + pairLabel (p) + ")");
        else
            out.add ("Diligence ASIO -> DAW " + pairLabel (p));
    }
    return out;
}

bool parseEndpoint (const juce::String& n, bool& isInput, int& pairIndex)
{
    for (int p = 0; p < (int) asioshare::numPairs; ++p)
    {
        if (n == "Diligence ASIO (DAW " + pairLabel (p) + ")")
        {
            isInput = true;
            pairIndex = p;
            return true;
        }
        if (n == "Diligence ASIO -> DAW " + pairLabel (p))
        {
            isInput = false;
            pairIndex = p;
            return true;
        }
    }
    return false;
}

Session::Session (ClockBridge& b, bool in, int p, double rate, int block)
    : juce::Thread ("DiligenceASIO"), bridge (b), input (in), pair (p),
      engineRate (rate > 0.0 ? rate : 48000.0), engineBlock (juce::jmax (64, block))
{
}

Session::~Session() { stop(); }

bool Session::start()
{
    if (! mapping.createOrOpen (true))
        return false;
    if (auto* h = mapping.header())
    {
        h->engineSampleRate.store ((uint32_t) juce::roundToInt (engineRate), std::memory_order_relaxed);
        h->engineBlockSize.store ((uint32_t) engineBlock, std::memory_order_relaxed);
    }
    const int maxBlock = juce::jmax (2048, engineBlock);
    const int target = targetFramesFor (engineBlock);
    bridge.prepare (engineRate, engineRate, maxBlock, target);
    startThread (juce::Thread::Priority::highest);
    return true;
}

void Session::stop()
{
    signalThreadShouldExit();
    stopThread (1500);
    if (! input)
        if (auto* h = mapping.header())
            h->toDaw[pair].active.store (0, std::memory_order_relaxed);
    mapping.close();
}

juce::String Session::getStatus() const
{
    if (! isRunning())
        return "Libre";
    if (! dawConnected.load (std::memory_order_relaxed))
        return fr ("Actif — en attente d'Ableton / DAW (choisissez « Diligence ASIO » dans le DAW)");
    const int r = activeRate.load (std::memory_order_relaxed);
    return fr ("Actif — DAW connecté (") + juce::String ((r > 0 ? r : (int) engineRate) / 1000.0, 1) + " kHz)";
}

void Session::run()
{
    [[maybe_unused]] TimerResolutionGuard timerGuard;

    constexpr int chunk = 128;
    std::array<float, chunk> l {}, r {};
    const int maxBlock = juce::jmax (2048, engineBlock);
    const int target = targetFramesFor (engineBlock);
    int currentDawRate = juce::roundToInt (engineRate);
    uint64_t readPos = 0;
    bool readerStarted = false;

    auto next = std::chrono::steady_clock::now();

    while (! threadShouldExit())
    {
        auto* h = mapping.header();
        if (h == nullptr)
        {
            juce::Thread::sleep (20);
            continue;
        }
        h->engineSampleRate.store ((uint32_t) juce::roundToInt (engineRate), std::memory_order_relaxed);
        h->engineBlockSize.store ((uint32_t) engineBlock, std::memory_order_relaxed);
        h->engineHeartbeat.fetch_add (1, std::memory_order_relaxed);

        const bool active = h->dawActive.load (std::memory_order_acquire) != 0;
        dawConnected.store (active, std::memory_order_relaxed);
        int dawRate = (int) h->dawSampleRate.load (std::memory_order_relaxed);
        if (dawRate <= 0)
            dawRate = juce::roundToInt (engineRate);
        activeRate.store (dawRate, std::memory_order_relaxed);

        if (dawRate != currentDawRate)
        {
            currentDawRate = dawRate;
            if (input) bridge.prepare ((double) dawRate, engineRate, maxBlock, target);
            else       bridge.prepare (engineRate, (double) dawRate, maxBlock, target);
            readerStarted = false;
        }

        if (input)
        {
            const auto& slot = h->fromDaw[pair];
            const uint64_t w = slot.writePos.load (std::memory_order_acquire);
            if (! active || slot.active.load (std::memory_order_relaxed) == 0)
            {
                readerStarted = false;
                juce::Thread::sleep (4);
                next = std::chrono::steady_clock::now();
                continue;
            }
            if (! readerStarted || w < readPos || (w - readPos) > asioshare::capacity / 2)
            {
                const uint64_t back = (uint64_t) juce::jmin (target, (int) (asioshare::capacity / 4));
                readPos = w > back ? w - back : 0;
                readerStarted = true;
            }
            const int avail = (int) std::min<uint64_t> (w - readPos, (uint64_t) chunk);
            if (avail <= 0)
            {
                juce::Thread::sleep (1);
                continue;
            }
            const float* data = asioshare::fromDawData (h, (uint32_t) pair);
            for (int i = 0; i < avail; ++i)
            {
                const float* f = data + ((readPos + (uint64_t) i) & (asioshare::capacity - 1)) * 2;
                l[(size_t) i] = f[0];
                r[(size_t) i] = f[1];
            }
            readPos += (uint64_t) avail;
            bridge.push (l.data(), r.data(), avail);
        }
        else
        {
            const auto period = std::chrono::duration<double> ((double) chunk / (double) dawRate);
            next += std::chrono::duration_cast<std::chrono::steady_clock::duration> (period);
            std::this_thread::sleep_until (next);
            bridge.pull (l.data(), r.data(), chunk);
            asioshare::writePair (h->toDaw[pair], asioshare::toDawData (h, (uint32_t) pair), l.data(), r.data(), chunk);
        }
    }
}

} // namespace diligence::DawBridge
