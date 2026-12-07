#pragma once

/*
    Pont mémoire partagée Diligence → autres programmes (plugin OBS).

    Diligence publie le son de chaque bus (après fader) dans une zone de mémoire partagée
    nommée « DiligenceBuses ». Le plugin OBS la lit et en fait une source audio par bus.
    Aucun pilote : c'est une simple mémoire commune entre deux programmes du même PC.

    Fichier autonome (sans JUCE) : il est inclus tel quel par le plugin OBS.

    Disposition (version 1) :
        Header (taille fixe) puis, pour chaque bus, `capacity` trames stéréo float entrelacées (L, R).
    Écriture : un seul écrivain (le fil audio de Diligence), sans verrou ni allocation.
    Lecture  : chaque lecteur garde sa propre position ; s'il prend trop de retard, il se recale.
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

namespace diligence::busshare
{

constexpr uint32_t magic = 0x42474C44;     // "DLGB"
constexpr uint32_t version = 3;
constexpr uint32_t maxBuses = 32;
constexpr uint32_t capacity = 16384;       // trames par bus (~340 ms à 48 kHz), puissance de 2
constexpr uint32_t nameBytes = 64;

#if defined (_WIN32)
constexpr const wchar_t* mappingName = L"Local\\DiligenceBuses";
#else
constexpr const char* mappingName = "/DiligenceBuses";
#endif

struct BusSlot
{
    std::atomic<uint64_t> writePos;        // nombre total de trames écrites depuis le démarrage
    std::atomic<uint32_t> active;          // 1 quand Diligence alimente ce bus
    uint32_t reserved;
    char name[nameBytes];                  // nom du bus en UTF-8 (ex. « Stream »)
};

struct Header
{
    uint32_t magic;
    uint32_t version;
    uint32_t numBuses;
    uint32_t capacity;
    std::atomic<uint32_t> sampleRate;
    std::atomic<uint32_t> nameSerial;      // incrémenté à chaque changement de nom
    std::atomic<uint64_t> heartbeat;       // incrémenté à chaque bloc audio : Diligence tourne
    BusSlot buses[maxBuses];
};

constexpr size_t dataOffset = (sizeof (Header) + 63) & ~size_t (63);
constexpr size_t totalBytes = dataOffset + size_t (maxBuses) * capacity * 2 * sizeof (float);

inline float* busData (Header* h, uint32_t bus)
{
    return reinterpret_cast<float*> (reinterpret_cast<char*> (h) + dataOffset) + size_t (bus) * capacity * 2;
}

/** Ouverture / création de la zone partagée. */
class Mapping
{
public:
    Mapping() = default;
    ~Mapping() { close(); }
    Mapping (const Mapping&) = delete;
    Mapping& operator= (const Mapping&) = delete;

    /** Écrivain : crée la zone (ou rouvre celle d'une instance précédente). */
    bool create()
    {
        close();
       #if defined (_WIN32)
        handle = CreateFileMappingW (INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, (DWORD) totalBytes, mappingName);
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
            std::memset (view, 0, dataOffset);
            h->numBuses = maxBuses;
            h->capacity = capacity;
            h->version = version;
            h->magic = magic;
        }
        writer = true;
        return true;
    }

    /** Lecteur : ouvre la zone si Diligence l'a créée. */
    bool open()
    {
        close();
       #if defined (_WIN32)
        handle = OpenFileMappingW (FILE_MAP_ALL_ACCESS, FALSE, mappingName);
        if (handle == nullptr)
            return false;
        view = MapViewOfFile (handle, FILE_MAP_ALL_ACCESS, 0, 0, totalBytes);
       #else
        fd = shm_open (mappingName, O_RDWR, 0600);
        if (fd < 0)
            return close(), false;
        view = mmap (nullptr, totalBytes, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
        if (view == MAP_FAILED)
            view = nullptr;
       #endif
        if (view == nullptr || header()->magic != magic || header()->version != version)
            return close(), false;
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
        if (writer) shm_unlink (mappingName);
        fd = -1;
       #endif
        view = nullptr;
        writer = false;
    }

    bool isOpen() const noexcept    { return view != nullptr; }
    Header* header() const noexcept { return static_cast<Header*> (view); }

private:
    void* view = nullptr;
    bool writer = false;
   #if defined (_WIN32)
    HANDLE handle = nullptr;
   #else
    int fd = -1;
   #endif
};

/** Côté Diligence : écrit un bloc stéréo dans un bus (fil audio, sans verrou). */
inline void write (Header* h, uint32_t bus, const float* l, const float* r, int frames)
{
    if (h == nullptr || bus >= maxBuses || frames <= 0)
        return;
    auto& slot = h->buses[bus];
    float* data = busData (h, bus);
    uint64_t pos = slot.writePos.load (std::memory_order_relaxed);
    for (int i = 0; i < frames; ++i, ++pos)
    {
        float* f = data + (pos & (capacity - 1)) * 2;
        f[0] = l[i];
        f[1] = r[i];
    }
    slot.writePos.store (pos, std::memory_order_release);
}

/** Côté Diligence : publie un nom de bus (fil principal). */
inline void setName (Header* h, uint32_t bus, const char* utf8)
{
    if (h == nullptr || bus >= maxBuses)
        return;
    char tmp[nameBytes] {};
    size_t len = 0;
    while (len < nameBytes - 1 && utf8[len] != 0)
        ++len;
    std::memcpy (tmp, utf8, len);
    if (std::memcmp (tmp, h->buses[bus].name, nameBytes) != 0)
    {
        std::memcpy (h->buses[bus].name, tmp, nameBytes);
        h->nameSerial.fetch_add (1, std::memory_order_release);
    }
}

/**
    Côté lecteur : position de lecture d'un bus.
    `read` copie au plus `maxFrames` trames entrelacées (L, R) et renvoie le nombre copié.
    Au premier appel, ou après un trop grand retard, on se recale à `targetLatency` trames du présent.
*/
struct Reader
{
    uint64_t pos = 0;
    bool started = false;

    int read (Header* h, uint32_t bus, float* outInterleaved, int maxFrames, uint32_t targetLatency = 1024)
    {
        if (h == nullptr || bus >= maxBuses || maxFrames <= 0)
            return 0;
        const auto& slot = h->buses[bus];
        const uint64_t w = slot.writePos.load (std::memory_order_acquire);

        if (! started || w < pos || w - pos > capacity / 2)
        {
            pos = w > targetLatency ? w - targetLatency : 0;
            started = true;
        }

        const int n = (int) std::min<uint64_t> (w - pos, (uint64_t) maxFrames);
        const float* data = busData (h, bus);
        for (int i = 0; i < n; ++i)
        {
            const float* f = data + ((pos + (uint64_t) i) & (capacity - 1)) * 2;
            outInterleaved[i * 2] = f[0];
            outInterleaved[i * 2 + 1] = f[1];
        }

        // si l'écrivain a doublé la lecture pendant la copie, les données sont abîmées : on se recale
        if (slot.writePos.load (std::memory_order_acquire) - pos > capacity)
        {
            started = false;
            return 0;
        }
        pos += (uint64_t) n;
        return n;
    }
};

} // namespace diligence::busshare
