#pragma once

/*
    Pont mémoire partagée « Diligence ASIO » (pilote ASIO virtuel <-> application Diligence).

    Permet à Ableton Live, Reaper, FL Studio ou n'importe quel DAW Windows de sélectionner
    directement « Diligence ASIO » dans ses préférences de périphérique audio, sans passer
    par VB-Matrix ni VB-Cable.

    Sens des flux (du point de vue du DAW, ex. Ableton) :
      - Sorties du DAW (Out 1-2 … Out 7-8)  --> `fromDaw[0..3]` : arrivent dans Diligence comme sources stéréo (ASIO DAW 1-2 … 7-8)
      - Entrées du DAW (In 1-2 … In 15-16)  <-- Bus de Diligence (via BusShare) ou `toDaw[0..3]` : permettent d'enregistrer dans le DAW

    Fichier autonome (sans JUCE) : inclus tel quel par `asio-driver/diligence-asio.cpp` et par Diligence.
*/

#include <atomic>
#include <cstdint>
#include <cstring>
#include <algorithm>

#if defined (_WIN32)
 #ifndef WIN32_LEAN_AND_MEAN
  #define WIN32_LEAN_AND_MEAN
 #endif
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #include <windows.h>
#else
 #include <fcntl.h>
 #include <sys/mman.h>
 #include <sys/stat.h>
 #include <unistd.h>
#endif

namespace diligence::asioshare
{

constexpr uint32_t magic = 0x4F495344;      // "DSIO"
constexpr uint32_t version = 1;
constexpr uint32_t numPairs = 4;            // 8 canaux (4 paires stéréo : 1-2, 3-4, 5-6, 7-8)
constexpr uint32_t numChannels = numPairs * 2;
constexpr uint32_t capacity = 16384;        // trames par paire (~340 ms à 48 kHz), puissance de 2
constexpr uint32_t nameBytes = 48;

#if defined (_WIN32)
constexpr const wchar_t* mappingName = L"Local\\DiligenceAsio";
#else
constexpr const char* mappingName = "/DiligenceAsio";
#endif

struct RingSlot
{
    std::atomic<uint64_t> writePos;         // trames écrites (monotone)
    std::atomic<uint32_t> active;           // 1 quand un producteur écrit activement
    uint32_t reserved;
    char name[nameBytes];
};

struct Header
{
    uint32_t magic;
    uint32_t version;
    uint32_t pairCount;
    uint32_t ringCapacity;
    std::atomic<uint32_t> engineSampleRate; // fréquence de Diligence (ex. 48000)
    std::atomic<uint32_t> engineBlockSize;  // bloc de Diligence (ex. 128)
    std::atomic<uint32_t> dawSampleRate;    // fréquence ouverte par le DAW
    std::atomic<uint32_t> dawBlockSize;     // bloc ouvert par le DAW
    std::atomic<uint32_t> dawActive;        // >0 tant que le DAW fait tourner le pilote ASIO
    std::atomic<uint64_t> engineHeartbeat;  // incrémenté par Diligence
    std::atomic<uint64_t> dawHeartbeat;     // incrémenté par le pilote ASIO dans le DAW
    RingSlot fromDaw[numPairs];             // DAW Out -> Diligence In (4 paires = 8 canaux)
    RingSlot toDaw[numPairs];               // Diligence Out -> DAW In (4 paires = 8 canaux)
};

constexpr size_t dataOffset = (sizeof (Header) + 63) & ~size_t (63);
constexpr size_t ringFloats = size_t (capacity) * 2;
constexpr size_t totalBytes = dataOffset + size_t (numPairs * 2) * ringFloats * sizeof (float);

inline float* fromDawData (Header* h, uint32_t pair) noexcept
{
    return reinterpret_cast<float*> (reinterpret_cast<char*> (h) + dataOffset) + size_t (pair) * ringFloats;
}

inline float* toDawData (Header* h, uint32_t pair) noexcept
{
    return reinterpret_cast<float*> (reinterpret_cast<char*> (h) + dataOffset) + size_t (numPairs + pair) * ringFloats;
}

/** Ouvre ou crée la mémoire partagée (les deux côtés peuvent démarrer dans n'importe quel ordre). */
class Mapping
{
public:
    Mapping() = default;
    ~Mapping() { close(); }
    Mapping (const Mapping&) = delete;
    Mapping& operator= (const Mapping&) = delete;

    bool createOrOpen (bool isCreator = true)
    {
        close();
       #if defined (_WIN32)
        handle = CreateFileMappingW (INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE,
                                     0, (DWORD) totalBytes, mappingName);
        if (handle == nullptr)
            return false;
        view = MapViewOfFile (handle, FILE_MAP_ALL_ACCESS, 0, 0, totalBytes);
       #else
        fd = shm_open (mappingName, O_CREAT | O_RDWR, 0600);
        if (fd < 0 || ftruncate (fd, (off_t) totalBytes) != 0)
            return close(), false;
        view = mmap (nullptr, totalBytes, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
        if (view == MAP_FAILED)
            view = nullptr;
       #endif
        if (view == nullptr)
            return close(), false;

        auto* h = header();
        if (h->magic != magic || h->version != version)
        {
            std::memset (view, 0, totalBytes);
            h->pairCount = numPairs;
            h->ringCapacity = capacity;
            h->engineSampleRate.store (48000, std::memory_order_relaxed);
            h->engineBlockSize.store (128, std::memory_order_relaxed);
            h->version = version;
            std::atomic_thread_fence (std::memory_order_release);
            h->magic = magic;
        }
        owner = isCreator;
        return true;
    }

    void close()
    {
       #if defined (_WIN32)
        if (view != nullptr) UnmapViewOfFile (view);
        if (handle != nullptr) CloseHandle (handle);
        handle = nullptr;
       #else
        if (view != nullptr) munmap (view, totalBytes);
        if (fd >= 0) ::close (fd);
        if (owner) shm_unlink (mappingName);
        fd = -1;
       #endif
        view = nullptr;
        owner = false;
    }

    bool isOpen() const noexcept    { return view != nullptr; }
    Header* header() const noexcept { return static_cast<Header*> (view); }

private:
    void* view = nullptr;
    bool owner = false;
   #if defined (_WIN32)
    HANDLE handle = nullptr;
   #else
    int fd = -1;
   #endif
};

inline void writePair (RingSlot& slot, float* data, const float* l, const float* r, int frames) noexcept
{
    if (frames <= 0)
        return;
    uint64_t pos = slot.writePos.load (std::memory_order_relaxed);
    for (int i = 0; i < frames; ++i, ++pos)
    {
        float* f = data + (pos & (capacity - 1)) * 2;
        f[0] = l != nullptr ? l[i] : 0.0f;
        f[1] = r != nullptr ? r[i] : (l != nullptr ? l[i] : 0.0f);
    }
    slot.writePos.store (pos, std::memory_order_release);
    slot.active.store (1, std::memory_order_relaxed);
}

struct PairReader
{
    uint64_t pos = 0;
    bool started = false;

    /** Lit exactement `frames` échantillons dans `outL` / `outR` (complète avec 0 ou recale si besoin). */
    int readExact (const RingSlot& slot, const float* data, float* outL, float* outR, int frames, uint32_t targetLatency = 512) noexcept
    {
        if (frames <= 0)
            return 0;
        const uint64_t w = slot.writePos.load (std::memory_order_acquire);
        if (slot.active.load (std::memory_order_relaxed) == 0 || w == 0)
        {
            std::memset (outL, 0, (size_t) frames * sizeof (float));
            std::memset (outR, 0, (size_t) frames * sizeof (float));
            started = false;
            return 0;
        }

        const uint32_t minAvail = (uint32_t) frames;
        const uint32_t maxLag = std::max<uint32_t> (targetLatency * 4, (uint32_t) frames * 6);
        if (! started || w < pos + minAvail || (w - pos) > std::min<uint32_t> (capacity / 2, maxLag))
        {
            const uint32_t back = std::max<uint32_t> (targetLatency, (uint32_t) frames * 2);
            pos = w > back ? w - back : 0;
            started = true;
        }

        const int avail = (int) std::min<uint64_t> (w - pos, (uint64_t) frames);
        for (int i = 0; i < avail; ++i)
        {
            const float* f = data + ((pos + (uint64_t) i) & (capacity - 1)) * 2;
            outL[i] = f[0];
            outR[i] = f[1];
        }
        for (int i = avail; i < frames; ++i)
        {
            outL[i] = avail > 0 ? outL[avail - 1] : 0.0f;
            outR[i] = avail > 0 ? outR[avail - 1] : 0.0f;
        }
        pos += (uint64_t) avail;
        return avail;
    }
};

} // namespace diligence::asioshare
