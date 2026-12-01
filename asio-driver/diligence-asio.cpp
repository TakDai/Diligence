/*
    Pilote ASIO virtuel 64 bits « Diligence ASIO » pour Windows.

    S'enregistre sous HKLM\SOFTWARE\ASIO\Diligence ASIO (et HKCR\CLSID\{...}\InprocServer32)
    pour qu'Ableton Live, Reaper, FL Studio, Cubase, Bitwig, etc. puissent sélectionner
    directement « Diligence ASIO » comme périphérique audio ASIO :
      - 8 sorties DAW (Ableton Out 1-2 … Out 7-8) -> envoyées vers Diligence (`Diligence ASIO 1-2` … `7-8`)
      - 8 entrées DAW (Ableton In 1-2 … In 7-8)   <- reçues depuis Diligence (`Diligence ASIO Out 1-2` … `7-8`
        ou les Bus 1..4 de Diligence si rien d'explicite n'est branché)

    Horloge haute précision (QueryPerformanceCounter + WaitableTimer haute résolution Windows 10+)
    synchronisée sur la fréquence d'échantillonnage de Diligence lorsqu'il tourne.
*/

#if defined (_WIN32)

#ifndef WIN32_LEAN_AND_MEAN
 #define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
 #define NOMINMAX
#endif
#ifndef CREATE_WAITABLE_TIMER_HIGH_RESOLUTION
 #define CREATE_WAITABLE_TIMER_HIGH_RESOLUTION 0x00000002
#endif

#include <windows.h>
#include <mmsystem.h>
#include <objbase.h>
#include <olectl.h>
#include <cwchar>
#include <iterator>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <thread>
#include <vector>

#include "../Source/Bridge/AsioShare.h"
#include "../Source/Bridge/BusShare.h"

namespace
{

// {D11163CE-A510-4D11-9A51-0D11163CEA51}
static const CLSID CLSID_DiligenceAsio =
{ 0xd11163ce, 0xa510, 0x4d11, { 0x9a, 0x51, 0x0d, 0x11, 0x16, 0x3c, 0xea, 0x51 } };

static constexpr const wchar_t* kClsidStr   = L"{D11163CE-A510-4D11-9A51-0D11163CEA51}";
static constexpr const wchar_t* kDriverName = L"Diligence ASIO";
static constexpr const char*    kDriverNameA = "Diligence ASIO";

static HMODULE gModule = nullptr;
static std::atomic<long> gDllLocks { 0 };

//==============================================================================
// Types binaires compatibles avec l'interface COM IASIO (convention Windows x64)
using ASIOBool       = long;
using ASIOError      = long;
using ASIOSampleType = long;
using ASIOSampleRate = double;

enum : ASIOError
{
    ASE_OK               = 0,
    ASE_SUCCESS          = 0x3f4847a0,
    ASE_NotPresent       = -1000,
    ASE_HWMalfunction    = -999,
    ASE_InvalidParameter = -998,
    ASE_InvalidMode      = -997,
    ASE_SPNotAdvancing   = -996,
    ASE_NoClock          = -995,
    ASE_NoMemory         = -994
};

enum : ASIOSampleType
{
    ASIOSTFloat32LSB = 19
};

enum : long
{
    kAsioSelectorSupported    = 1,
    kAsioEngineVersion        = 2,
    kAsioResetRequest         = 3,
    kAsioBufferSizeChange     = 4,
    kAsioResyncRequest        = 5,
    kAsioLatenciesChanged     = 6,
    kAsioSupportsTimeInfo     = 7,
    kAsioSupportsTimeCode     = 8,
    kAsioSupportsInputMonitor = 10,
    kAsioOverload             = 12
};

#pragma pack(push, 4)
struct ASIOSamples   { uint32_t hi; uint32_t lo; };
struct ASIOTimeStamp { uint32_t hi; uint32_t lo; };

struct AsioTimeInfo
{
    double        speed;
    ASIOTimeStamp systemTime;
    ASIOSamples   samplePosition;
    ASIOSampleRate sampleRate;
    unsigned long flags;
    char          reserved[12];
};

struct ASIOTimeCode
{
    double        speed;
    ASIOSamples   timeCodeSamples;
    unsigned long flags;
    char          future[64];
};

struct ASIOTime
{
    long          reserved[4];
    AsioTimeInfo  timeInfo;
    ASIOTimeCode  timeCode;
};

struct ASIOCallbacks
{
    void      (*bufferSwitch)         (long doubleBufferIndex, ASIOBool directProcess);
    void      (*sampleRateDidChange)  (ASIOSampleRate sRate);
    long      (*asioMessage)          (long selector, long value, void* message, double* opt);
    ASIOTime* (*bufferSwitchTimeInfo) (ASIOTime* params, long doubleBufferIndex, ASIOBool directProcess);
};

struct ASIOClockSource
{
    long     index;
    long     associatedChannel;
    long     associatedGroup;
    ASIOBool isCurrentSource;
    char     name[32];
};

struct ASIOChannelInfo
{
    long           channel;
    ASIOBool       isInput;
    ASIOBool       isActive;
    long           channelGroup;
    ASIOSampleType type;
    char           name[32];
};

struct ASIOBufferInfo
{
    ASIOBool isInput;
    long     channelNum;
    void*    buffers[2];
};
#pragma pack(pop)

// Interface COM IASIO : exactement l'ordre de la vtable attendue par tous les hôtes ASIO (Ableton, JUCE, Reaper…)
struct IASIO : public IUnknown
{
    virtual ASIOBool  init (void* sysHandle) = 0;
    virtual void      getDriverName (char* name) = 0;
    virtual long      getDriverVersion() = 0;
    virtual void      getErrorMessage (char* string) = 0;
    virtual ASIOError start() = 0;
    virtual ASIOError stop() = 0;
    virtual ASIOError getChannels (long* numInputChannels, long* numOutputChannels) = 0;
    virtual ASIOError getLatencies (long* inputLatency, long* outputLatency) = 0;
    virtual ASIOError getBufferSize (long* minSize, long* maxSize, long* preferredSize, long* granularity) = 0;
    virtual ASIOError canSampleRate (ASIOSampleRate sampleRate) = 0;
    virtual ASIOError getSampleRate (ASIOSampleRate* sampleRate) = 0;
    virtual ASIOError setSampleRate (ASIOSampleRate sampleRate) = 0;
    virtual ASIOError getClockSources (ASIOClockSource* clocks, long* numSources) = 0;
    virtual ASIOError setClockSource (long reference) = 0;
    virtual ASIOError getSamplePosition (ASIOSamples* sPos, ASIOTimeStamp* tStamp) = 0;
    virtual ASIOError getChannelInfo (ASIOChannelInfo* info) = 0;
    virtual ASIOError createBuffers (ASIOBufferInfo* bufferInfos, long numChannels, long bufferSize, ASIOCallbacks* callbacks) = 0;
    virtual ASIOError disposeBuffers() = 0;
    virtual ASIOError controlPanel() = 0;
    virtual ASIOError future (long selector, void* opt) = 0;
    virtual ASIOError outputReady() = 0;
};

static inline void setU64 (uint32_t& hi, uint32_t& lo, uint64_t v) noexcept
{
    hi = (uint32_t) (v >> 32);
    lo = (uint32_t) (v & 0xffffffffu);
}

//==============================================================================
class DiligenceAsioDriver final : public IASIO
{
public:
    static constexpr int kNumIns  = (int) diligence::asioshare::numChannels; // 8 entrées DAW (depuis Diligence)
    static constexpr int kNumOuts = (int) diligence::asioshare::numChannels; // 8 sorties DAW (vers Diligence)

    DiligenceAsioDriver()
    {
        gDllLocks.fetch_add (1, std::memory_order_relaxed);
        std::snprintf (errorMsg, sizeof (errorMsg), "OK");
    }

    ~DiligenceAsioDriver()
    {
        stop();
        disposeBuffers();
        asioMap.close();
        busMap.close();
        gDllLocks.fetch_sub (1, std::memory_order_relaxed);
    }

    // IUnknown
    HRESULT STDMETHODCALLTYPE QueryInterface (REFIID riid, void** ppv) override
    {
        if (ppv == nullptr)
            return E_POINTER;
        if (riid == IID_IUnknown || riid == CLSID_DiligenceAsio)
        {
            *ppv = static_cast<IASIO*> (this);
            AddRef();
            return S_OK;
        }
        *ppv = nullptr;
        return E_NOINTERFACE;
    }

    ULONG STDMETHODCALLTYPE AddRef() override  { return (ULONG) refCount.fetch_add (1, std::memory_order_relaxed) + 1; }
    ULONG STDMETHODCALLTYPE Release() override
    {
        const long r = refCount.fetch_sub (1, std::memory_order_acq_rel) - 1;
        if (r == 0)
            delete this;
        return (ULONG) r;
    }

    // IASIO
    ASIOBool init (void* /*sysHandle*/) override
    {
        wchar_t hostExe[MAX_PATH] {};
        if (GetModuleFileNameW (nullptr, hostExe, MAX_PATH) > 0)
        {
            const wchar_t* leaf = std::wcsrchr (hostExe, L'\\');
            leaf = leaf ? leaf + 1 : hostExe;
            if (_wcsicmp (leaf, L"Diligence.exe") == 0)
            {
                std::snprintf (errorMsg, sizeof (errorMsg), "Diligence ASIO est destine aux DAW externes (Ableton, Reaper...)");
                return 0;
            }
        }
        if (! asioMap.createOrOpen (false))
        {
            std::snprintf (errorMsg, sizeof (errorMsg), "Impossible d'ouvrir la memoire partagee DiligenceAsio");
            return 0;
        }
        busMap.open();
        if (auto* h = asioMap.header())
        {
            const uint32_t er = h->engineSampleRate.load (std::memory_order_relaxed);
            if (er == 44100 || er == 48000 || er == 88200 || er == 96000)
                sampleRate = (double) er;
            const uint32_t eb = h->engineBlockSize.load (std::memory_order_relaxed);
            if (eb >= 64 && eb <= 2048)
                preferredBlock = (long) eb;
        }
        return 1;
    }

    void getDriverName (char* name) override
    {
        if (name != nullptr)
            std::snprintf (name, 32, "%s", kDriverNameA);
    }

    long getDriverVersion() override { return 2; }

    void getErrorMessage (char* s) override
    {
        if (s != nullptr)
            std::snprintf (s, 124, "%s", errorMsg);
    }

    ASIOError getChannels (long* numIn, long* numOut) override
    {
        if (numIn == nullptr || numOut == nullptr)
            return ASE_InvalidParameter;
        *numIn  = kNumIns;
        *numOut = kNumOuts;
        return ASE_OK;
    }

    ASIOError getLatencies (long* inLat, long* outLat) override
    {
        if (inLat != nullptr)  *inLat  = blockSize;
        if (outLat != nullptr) *outLat = blockSize;
        return ASE_OK;
    }

    ASIOError getBufferSize (long* minSize, long* maxSize, long* preferredSize, long* granularity) override
    {
        if (! minSize || ! maxSize || ! preferredSize || ! granularity)
            return ASE_InvalidParameter;
        *minSize       = 64;
        *maxSize       = 2048;
        *preferredSize = preferredBlock;
        *granularity   = -1;   // puissances de 2 (64, 128, 256, 512, 1024, 2048)
        return ASE_OK;
    }

    ASIOError canSampleRate (ASIOSampleRate sr) override
    {
        const int r = (int) std::llround (sr);
        return (r == 44100 || r == 48000 || r == 88200 || r == 96000) ? ASE_OK : ASE_NoClock;
    }

    ASIOError getSampleRate (ASIOSampleRate* sr) override
    {
        if (sr == nullptr)
            return ASE_InvalidParameter;
        *sr = sampleRate;
        return ASE_OK;
    }

    ASIOError setSampleRate (ASIOSampleRate sr) override
    {
        if (canSampleRate (sr) != ASE_OK)
            return ASE_NoClock;
        sampleRate = sr;
        if (auto* h = asioMap.header())
            h->dawSampleRate.store ((uint32_t) std::llround (sr), std::memory_order_relaxed);
        return ASE_OK;
    }

    ASIOError getClockSources (ASIOClockSource* clocks, long* numSources) override
    {
        if (clocks == nullptr || numSources == nullptr || *numSources < 1)
            return ASE_InvalidParameter;
        clocks[0].index             = 0;
        clocks[0].associatedChannel = -1;
        clocks[0].associatedGroup   = -1;
        clocks[0].isCurrentSource   = 1;
        std::snprintf (clocks[0].name, sizeof (clocks[0].name), "Diligence Internal");
        *numSources = 1;
        return ASE_OK;
    }

    ASIOError setClockSource (long reference) override
    {
        return reference == 0 ? ASE_OK : ASE_InvalidParameter;
    }

    ASIOError getSamplePosition (ASIOSamples* sPos, ASIOTimeStamp* tStamp) override
    {
        if (! sPos || ! tStamp)
            return ASE_InvalidParameter;
        setU64 (sPos->hi, sPos->lo, samplePos.load (std::memory_order_relaxed));
        setU64 (tStamp->hi, tStamp->lo, systemNs.load (std::memory_order_relaxed));
        return ASE_OK;
    }

    ASIOError getChannelInfo (ASIOChannelInfo* info) override
    {
        if (info == nullptr || info->channel < 0)
            return ASE_InvalidParameter;
        const int maxCh = info->isInput ? kNumIns : kNumOuts;
        if (info->channel >= maxCh)
            return ASE_InvalidParameter;

        info->channelGroup = 0;
        info->type         = ASIOSTFloat32LSB;
        info->isActive     = 0;
        for (const auto& a : activeChans)
            if ((a.isInput != 0) == (info->isInput != 0) && a.channelNum == info->channel)
                info->isActive = 1;

        const int ch1 = (int) info->channel + 1;
        if (info->isInput)
            std::snprintf (info->name, sizeof (info->name), "Diligence Send %d", ch1);
        else
            std::snprintf (info->name, sizeof (info->name), "Diligence In %d", ch1);
        return ASE_OK;
    }

    ASIOError createBuffers (ASIOBufferInfo* infos, long numChannels, long bufferSize, ASIOCallbacks* cb) override
    {
        if (infos == nullptr || cb == nullptr || cb->bufferSwitch == nullptr || numChannels <= 0
            || bufferSize < 32 || bufferSize > 4096)
            return ASE_InvalidParameter;

        stop();
        disposeBuffers();

        blockSize = bufferSize;
        callbacks = *cb;
        useTimeInfo = false;
        if (callbacks.asioMessage != nullptr && callbacks.bufferSwitchTimeInfo != nullptr)
        {
            if (callbacks.asioMessage (kAsioSelectorSupported, kAsioSupportsTimeInfo, nullptr, nullptr) == 1)
                useTimeInfo = (callbacks.asioMessage (kAsioSupportsTimeInfo, 0, nullptr, nullptr) == 1);
        }

        storage.assign ((size_t) numChannels * 2 * (size_t) blockSize, 0.0f);
        activeChans.resize ((size_t) numChannels);
        for (long i = 0; i < numChannels; ++i)
        {
            float* b0 = storage.data() + (size_t) (i * 2) * (size_t) blockSize;
            float* b1 = b0 + (size_t) blockSize;
            infos[i].buffers[0] = b0;
            infos[i].buffers[1] = b1;
            activeChans[(size_t) i] = { infos[i].isInput != 0, infos[i].channelNum, { b0, b1 } };
        }

        if (auto* h = asioMap.header())
        {
            h->dawSampleRate.store ((uint32_t) std::llround (sampleRate), std::memory_order_relaxed);
            h->dawBlockSize.store ((uint32_t) blockSize, std::memory_order_relaxed);
        }
        buffersReady = true;
        return ASE_OK;
    }

    ASIOError disposeBuffers() override
    {
        stop();
        buffersReady = false;
        activeChans.clear();
        storage.clear();
        std::memset (&callbacks, 0, sizeof (callbacks));
        return ASE_OK;
    }

    ASIOError start() override
    {
        if (! buffersReady)
            return ASE_InvalidMode;
        if (running.exchange (true))
            return ASE_OK;

        samplePos.store (0, std::memory_order_relaxed);
        for (auto& r : toDawReaders)  r = {};
        for (auto& r : busReaders)    r = {};

        if (auto* h = asioMap.header())
        {
            h->dawSampleRate.store ((uint32_t) std::llround (sampleRate), std::memory_order_relaxed);
            h->dawBlockSize.store ((uint32_t) blockSize, std::memory_order_relaxed);
            h->dawActive.store (1, std::memory_order_release);
        }

        worker = std::thread ([this] { audioLoop(); });
        return ASE_OK;
    }

    ASIOError stop() override
    {
        if (! running.exchange (false))
            return ASE_OK;
        if (worker.joinable())
            worker.join();
        if (auto* h = asioMap.header())
        {
            h->dawActive.store (0, std::memory_order_release);
            for (auto& slot : h->fromDaw)
                slot.active.store (0, std::memory_order_relaxed);
        }
        return ASE_OK;
    }

    ASIOError controlPanel() override
    {
        // Ouvre Diligence au premier plan s'il tourne, sinon informe l'utilisateur.
        if (HWND w = FindWindowW (nullptr, L"Diligence"))
        {
            ShowWindow (w, SW_RESTORE);
            SetForegroundWindow (w);
        }
        return ASE_OK;
    }

    ASIOError future (long, void*) override { return ASE_InvalidParameter; }
    ASIOError outputReady() override        { return ASE_OK; }

private:
    struct ActiveChan
    {
        bool   isInput;
        long   channelNum;
        float* buf[2];
    };

    void audioLoop()
    {
        SetThreadPriority (GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL);
        timeBeginPeriod (1);

        HANDLE timer = CreateWaitableTimerExW (nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
        if (timer == nullptr)
            timer = CreateWaitableTimerW (nullptr, FALSE, nullptr);

        LARGE_INTEGER qpf {};
        QueryPerformanceFrequency (&qpf);
        LARGE_INTEGER qpcStart {};
        QueryPerformanceCounter (&qpcStart);

        long dbIdx = 0;
        uint64_t totalSamples = 0;
        std::vector<float> tmpL ((size_t) blockSize, 0.0f), tmpR ((size_t) blockSize, 0.0f);
        std::vector<float> busInterleaved ((size_t) blockSize * 2, 0.0f);

        while (running.load (std::memory_order_relaxed))
        {
            LARGE_INTEGER now {};
            QueryPerformanceCounter (&now);
            const uint64_t ns = (uint64_t) ((double) (now.QuadPart - qpcStart.QuadPart) * 1.0e9 / (double) qpf.QuadPart);
            systemNs.store (ns, std::memory_order_relaxed);
            samplePos.store (totalSamples, std::memory_order_relaxed);

            auto* h = asioMap.header();
            if (! busMap.isOpen())
                busMap.open();
            auto* bh = busMap.header();

            // 1) Remplir les entrées du DAW (ce que Diligence envoie au DAW : toDaw[p], ou à défaut Bus 1..4)
            float* inPtrs[kNumIns] {};
            float* outPtrs[kNumOuts] {};
            for (auto& a : activeChans)
            {
                if (a.isInput && a.channelNum >= 0 && a.channelNum < kNumIns)
                    inPtrs[a.channelNum] = a.buf[dbIdx];
                else if (! a.isInput && a.channelNum >= 0 && a.channelNum < kNumOuts)
                    outPtrs[a.channelNum] = a.buf[dbIdx];
            }

            for (uint32_t p = 0; p < diligence::asioshare::numPairs; ++p)
            {
                float* dstL = inPtrs[p * 2];
                float* dstR = inPtrs[p * 2 + 1];
                if (dstL == nullptr && dstR == nullptr)
                    continue;

                bool filled = false;
                if (h != nullptr && h->toDaw[p].active.load (std::memory_order_relaxed) != 0)
                {
                    toDawReaders[p].readExact (h->toDaw[p], diligence::asioshare::toDawData (h, p),
                                               tmpL.data(), tmpR.data(), (int) blockSize, (uint32_t) blockSize * 2);
                    filled = true;
                }
                else if (bh != nullptr && p < diligence::busshare::maxBuses && bh->buses[p].active.load (std::memory_order_relaxed) != 0)
                {
                    const int got = busReaders[p].read (bh, p, busInterleaved.data(), (int) blockSize, (uint32_t) blockSize * 2);
                    for (int i = 0; i < got; ++i)
                    {
                        tmpL[(size_t) i] = busInterleaved[(size_t) i * 2];
                        tmpR[(size_t) i] = busInterleaved[(size_t) i * 2 + 1];
                    }
                    for (int i = got; i < (int) blockSize; ++i)
                        tmpL[(size_t) i] = tmpR[(size_t) i] = 0.0f;
                    filled = true;
                }

                if (dstL != nullptr)
                    filled ? std::memcpy (dstL, tmpL.data(), (size_t) blockSize * sizeof (float))
                           : std::memset (dstL, 0, (size_t) blockSize * sizeof (float));
                if (dstR != nullptr)
                    filled ? std::memcpy (dstR, tmpR.data(), (size_t) blockSize * sizeof (float))
                           : std::memset (dstR, 0, (size_t) blockSize * sizeof (float));
            }

            for (int c = 0; c < kNumOuts; ++c)
                if (outPtrs[c] != nullptr)
                    std::memset (outPtrs[c], 0, (size_t) blockSize * sizeof (float));

            // 2) Appeler le DAW (Ableton calcule son bloc audio)
            if (useTimeInfo && callbacks.bufferSwitchTimeInfo != nullptr)
            {
                ASIOTime t {};
                t.timeInfo.speed      = 1.0;
                t.timeInfo.sampleRate = sampleRate;
                setU64 (t.timeInfo.systemTime.hi, t.timeInfo.systemTime.lo, ns);
                setU64 (t.timeInfo.samplePosition.hi, t.timeInfo.samplePosition.lo, totalSamples);
                t.timeInfo.flags = 1 | 2 | 4;   // kSystemTimeValid | kSamplePositionValid | kSampleRateValid
                callbacks.bufferSwitchTimeInfo (&t, dbIdx, 1);
            }
            else if (callbacks.bufferSwitch != nullptr)
            {
                callbacks.bufferSwitch (dbIdx, 1);
            }

            // 3) Publier les sorties du DAW vers Diligence (fromDaw[0..3])
            if (h != nullptr)
            {
                for (uint32_t p = 0; p < diligence::asioshare::numPairs; ++p)
                {
                    const float* srcL = outPtrs[p * 2];
                    const float* srcR = outPtrs[p * 2 + 1];
                    if (srcL != nullptr || srcR != nullptr)
                        diligence::asioshare::writePair (h->fromDaw[p], diligence::asioshare::fromDawData (h, p),
                                                         srcL, srcR, (int) blockSize);
                    else
                        h->fromDaw[p].active.store (0, std::memory_order_relaxed);
                }
                h->dawHeartbeat.fetch_add (1, std::memory_order_relaxed);
            }

            totalSamples += (uint64_t) blockSize;
            dbIdx ^= 1;

            // 4) Attendre l'échéance exacte du bloc suivant
            const double targetSec = (double) totalSamples / sampleRate;
            const LONGLONG targetQpc = qpcStart.QuadPart + (LONGLONG) std::llround (targetSec * (double) qpf.QuadPart);
            LARGE_INTEGER cur {};
            QueryPerformanceCounter (&cur);
            const LONGLONG remainTicks = targetQpc - cur.QuadPart;
            if (remainTicks > 0)
            {
                const double remainSec = (double) remainTicks / (double) qpf.QuadPart;
                if (timer != nullptr && remainSec > 0.0004)
                {
                    LARGE_INTEGER due {};
                    due.QuadPart = -(LONGLONG) ((remainSec - 0.00025) * 1.0e7);
                    SetWaitableTimer (timer, &due, 0, nullptr, nullptr, FALSE);
                    WaitForSingleObject (timer, 50);
                }
                while (running.load (std::memory_order_relaxed))
                {
                    QueryPerformanceCounter (&cur);
                    if (cur.QuadPart >= targetQpc)
                        break;
                    YieldProcessor();
                }
            }
            else if (-remainTicks > qpf.QuadPart / 10)   // > 100 ms de retard (veille, gel) : recalage
            {
                qpcStart = cur;
                totalSamples = 0;
            }
        }

        if (timer != nullptr)
            CloseHandle (timer);
        timeEndPeriod (1);
    }

    std::atomic<long> refCount { 1 };
    diligence::asioshare::Mapping asioMap;
    diligence::busshare::Mapping  busMap;
    diligence::asioshare::PairReader toDawReaders[diligence::asioshare::numPairs] {};
    diligence::busshare::Reader      busReaders[diligence::asioshare::numPairs] {};

    double sampleRate = 48000.0;
    long   preferredBlock = 128;
    long   blockSize = 128;
    bool   buffersReady = false;
    bool   useTimeInfo = false;
    ASIOCallbacks callbacks {};
    std::vector<float> storage;
    std::vector<ActiveChan> activeChans;

    std::atomic<bool>     running { false };
    std::atomic<uint64_t> samplePos { 0 };
    std::atomic<uint64_t> systemNs { 0 };
    std::thread           worker;
    char                  errorMsg[128] {};
};

//==============================================================================
// Fabrique COM standard (IClassFactory)
class AsioClassFactory final : public IClassFactory
{
public:
    HRESULT STDMETHODCALLTYPE QueryInterface (REFIID riid, void** ppv) override
    {
        if (ppv == nullptr)
            return E_POINTER;
        if (riid == IID_IUnknown || riid == IID_IClassFactory)
        {
            *ppv = static_cast<IClassFactory*> (this);
            AddRef();
            return S_OK;
        }
        *ppv = nullptr;
        return E_NOINTERFACE;
    }

    ULONG STDMETHODCALLTYPE AddRef() override  { return 2; }
    ULONG STDMETHODCALLTYPE Release() override { return 1; }

    HRESULT STDMETHODCALLTYPE CreateInstance (IUnknown* outer, REFIID riid, void** ppv) override
    {
        if (ppv == nullptr)
            return E_POINTER;
        *ppv = nullptr;
        if (outer != nullptr)
            return CLASS_E_NOAGGREGATION;
        auto* drv = new (std::nothrow) DiligenceAsioDriver();
        if (drv == nullptr)
            return E_OUTOFMEMORY;
        const HRESULT hr = drv->QueryInterface (riid, ppv);
        drv->Release();
        return hr;
    }

    HRESULT STDMETHODCALLTYPE LockServer (BOOL lock) override
    {
        if (lock) gDllLocks.fetch_add (1, std::memory_order_relaxed);
        else      gDllLocks.fetch_sub (1, std::memory_order_relaxed);
        return S_OK;
    }
};

static AsioClassFactory gFactory;

static bool setRegStr (HKEY root, const wchar_t* subKey, const wchar_t* name, const wchar_t* value)
{
    HKEY hk = nullptr;
    if (RegCreateKeyExW (root, subKey, 0, nullptr, 0, KEY_WRITE | KEY_WOW64_64KEY, nullptr, &hk, nullptr) != ERROR_SUCCESS)
        return false;
    const DWORD bytes = (DWORD) ((std::wcslen (value) + 1) * sizeof (wchar_t));
    const bool ok = RegSetValueExW (hk, name, 0, REG_SZ, reinterpret_cast<const BYTE*> (value), bytes) == ERROR_SUCCESS;
    RegCloseKey (hk);
    return ok;
}

} // namespace

BOOL APIENTRY DllMain (HMODULE hModule, DWORD reason, LPVOID)
{
    if (reason == DLL_PROCESS_ATTACH)
    {
        gModule = hModule;
        DisableThreadLibraryCalls (hModule);
    }
    return TRUE;
}

extern "C" HRESULT __stdcall DllGetClassObject (REFCLSID rclsid, REFIID riid, LPVOID* ppv)
{
    if (ppv == nullptr)
        return E_POINTER;
    *ppv = nullptr;
    if (rclsid != CLSID_DiligenceAsio)
        return CLASS_E_CLASSNOTAVAILABLE;
    return gFactory.QueryInterface (riid, ppv);
}

extern "C" HRESULT __stdcall DllCanUnloadNow()
{
    return gDllLocks.load (std::memory_order_relaxed) == 0 ? S_OK : S_FALSE;
}

extern "C" HRESULT __stdcall DllRegisterServer()
{
    wchar_t dllPath[MAX_PATH] {};
    if (GetModuleFileNameW (gModule, dllPath, MAX_PATH) == 0)
        return SELFREG_E_CLASS;

    wchar_t clsidKey[128] {}, inprocKey[160] {}, asioKey[128] {};
    std::swprintf (clsidKey,  std::size (clsidKey),  L"SOFTWARE\\Classes\\CLSID\\%ls", kClsidStr);
    std::swprintf (inprocKey, std::size (inprocKey), L"%ls\\InprocServer32", clsidKey);
    std::swprintf (asioKey,   std::size (asioKey),   L"SOFTWARE\\ASIO\\%ls", kDriverName);

    if (! setRegStr (HKEY_LOCAL_MACHINE, clsidKey,  nullptr,          kDriverName)) return E_ACCESSDENIED;
    if (! setRegStr (HKEY_LOCAL_MACHINE, inprocKey, nullptr,          dllPath))     return E_ACCESSDENIED;
    if (! setRegStr (HKEY_LOCAL_MACHINE, inprocKey, L"ThreadingModel", L"Apartment")) return E_ACCESSDENIED;
    if (! setRegStr (HKEY_LOCAL_MACHINE, asioKey,   L"CLSID",         kClsidStr))   return E_ACCESSDENIED;
    if (! setRegStr (HKEY_LOCAL_MACHINE, asioKey,   L"Description",   kDriverName)) return E_ACCESSDENIED;
    return S_OK;
}

extern "C" HRESULT __stdcall DllUnregisterServer()
{
    wchar_t clsidKey[128] {}, inprocKey[160] {}, asioKey[128] {};
    std::swprintf (clsidKey,  std::size (clsidKey),  L"SOFTWARE\\Classes\\CLSID\\%ls", kClsidStr);
    std::swprintf (inprocKey, std::size (inprocKey), L"%ls\\InprocServer32", clsidKey);
    std::swprintf (asioKey,   std::size (asioKey),   L"SOFTWARE\\ASIO\\%ls", kDriverName);

    RegDeleteKeyExW (HKEY_LOCAL_MACHINE, inprocKey, KEY_WOW64_64KEY, 0);
    RegDeleteKeyExW (HKEY_LOCAL_MACHINE, clsidKey,  KEY_WOW64_64KEY, 0);
    RegDeleteKeyExW (HKEY_LOCAL_MACHINE, asioKey,   KEY_WOW64_64KEY, 0);
    return S_OK;
}

#endif // _WIN32
