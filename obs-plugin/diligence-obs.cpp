/*
    Plugin OBS « Diligence » : une source audio par bus de Diligence.

    Diligence publie le son de ses bus (après fader) dans une mémoire partagée
    (voir Source/Bridge/BusShare.h). Ce plugin ajoute dans OBS la source « Diligence (bus audio) » :
    on choisit le bus (Casque, Stream, Retour…) et OBS reçoit son son, que l'on range ensuite
    sur la piste voulue (Propriétés audio avancées). Aucun pilote, aucun périphérique Windows.
*/

#include <obs-module.h>
#include <util/platform.h>

#include <atomic>
#include <chrono>
#include <string>
#include <thread>
#include <vector>

#include "../Source/Bridge/BusShare.h"

OBS_DECLARE_MODULE()

MODULE_EXPORT const char* obs_module_description (void)
{
    return "Diligence : sources audio des bus de Diligence (pistes OBS separees).";
}

namespace
{
namespace bs = diligence::busshare;

struct DiligenceSource
{
    obs_source_t* source = nullptr;
    std::atomic<int> bus { 0 };
    std::atomic<bool> running { true };
    std::thread worker;

    explicit DiligenceSource (obs_source_t* s) : source (s)
    {
        worker = std::thread ([this] { run(); });
    }

    ~DiligenceSource()
    {
        running = false;
        if (worker.joinable())
            worker.join();
    }

    void run()
    {
        bs::Mapping mapping;
        bs::Reader reader;
        std::vector<float> buffer (2048 * 2);
        int currentBus = -1;
        uint32_t currentRate = 0;
        uint64_t nextTimestamp = 0;
        uint64_t lastHeartbeat = 0;
        auto lastBeatChange = std::chrono::steady_clock::now();
        auto lastOpenTry = std::chrono::steady_clock::time_point {};

        while (running.load())
        {
            const auto now = std::chrono::steady_clock::now();

            if (! mapping.isOpen())
            {
                if (now - lastOpenTry > std::chrono::seconds (1))
                {
                    lastOpenTry = now;
                    if (mapping.open())
                    {
                        reader = {};
                        nextTimestamp = 0;
                        lastBeatChange = now;
                        lastHeartbeat = mapping.header()->heartbeat.load();
                    }
                }
                std::this_thread::sleep_for (std::chrono::milliseconds (20));
                continue;
            }

            auto* h = mapping.header();

            // Diligence fermé ou arrêté : plus de battement -> on attend sans rien envoyer
            const uint64_t beat = h->heartbeat.load (std::memory_order_relaxed);
            if (beat != lastHeartbeat)
            {
                lastHeartbeat = beat;
                lastBeatChange = now;
            }
            else if (now - lastBeatChange > std::chrono::milliseconds (500))
            {
                reader = {};
                nextTimestamp = 0;
                std::this_thread::sleep_for (std::chrono::milliseconds (20));
                continue;
            }

            const int b = bus.load();
            const uint32_t rate = h->sampleRate.load();
            if (b != currentBus || rate != currentRate)
            {
                currentBus = b;
                currentRate = rate;
                reader = {};
                nextTimestamp = 0;
            }

            if (rate == 0 || b < 0 || b >= (int) bs::maxBuses
                || h->buses[b].active.load (std::memory_order_acquire) == 0)
            {
                reader = {};
                nextTimestamp = 0;
                std::this_thread::sleep_for (std::chrono::milliseconds (20));
                continue;
            }

            const uint32_t latency = rate / 50;   // 20 ms de marge contre les à-coups
            const int frames = reader.read (h, (uint32_t) b, buffer.data(), (int) buffer.size() / 2, latency);

            if (frames > 0)
            {
                const uint64_t clock = os_gettime_ns();
                const uint64_t duration = (uint64_t) frames * 1000000000ull / rate;

                // horodatage continu ; on se recale si l'écart avec l'horloge d'OBS dépasse 40 ms
                if (nextTimestamp == 0 || (nextTimestamp > clock ? nextTimestamp - clock : clock - nextTimestamp) > 40000000ull)
                    nextTimestamp = clock > duration ? clock - duration : clock;

                obs_source_audio audio {};
                audio.data[0] = reinterpret_cast<const uint8_t*> (buffer.data());
                audio.frames = (uint32_t) frames;
                audio.speakers = SPEAKERS_STEREO;
                audio.format = AUDIO_FORMAT_FLOAT;
                audio.samples_per_sec = rate;
                audio.timestamp = nextTimestamp;
                obs_source_output_audio (source, &audio);
                nextTimestamp += duration;
            }

            std::this_thread::sleep_for (std::chrono::milliseconds (5));
        }
    }
};

std::string busLabel (const bs::Header* h, int b)
{
    std::string name;
    bool active = false;
    if (h != nullptr)
    {
        name.assign (h->buses[b].name, strnlen (h->buses[b].name, bs::nameBytes));
        active = h->buses[b].active.load (std::memory_order_acquire) != 0;
    }
    if (name.empty())
        name = "Bus " + std::to_string (b + 1);
    return std::to_string (b + 1) + " - " + name + (active ? "  [actif OBS]" : "");
}

const char* getName (void*)
{
    return "Diligence (bus audio)";
}

void* create (obs_data_t* settings, obs_source_t* source)
{
    auto* s = new DiligenceSource (source);
    s->bus = (int) obs_data_get_int (settings, "bus");
    return s;
}

void destroy (void* data)
{
    delete static_cast<DiligenceSource*> (data);
}

void update (void* data, obs_data_t* settings)
{
    static_cast<DiligenceSource*> (data)->bus = (int) obs_data_get_int (settings, "bus");
}

void getDefaults (obs_data_t* settings)
{
    obs_data_set_default_int (settings, "bus", 0);
}

obs_properties_t* getProperties (void*)
{
    bs::Mapping mapping;
    const bool live = mapping.open();

    auto* props = obs_properties_create();
    auto* list = obs_properties_add_list (props, "bus", "Piste / Groupe de Diligence", OBS_COMBO_TYPE_LIST, OBS_COMBO_FORMAT_INT);
    const auto* h = live ? mapping.header() : nullptr;
    // Afficher d'abord les groupes explicitement envoyés vers OBS dans Diligence, puis les autres
    for (int pass = 0; pass < 2; ++pass)
    {
        for (int b = 0; b < (int) bs::maxBuses; ++b)
        {
            const bool active = h != nullptr && h->buses[b].active.load (std::memory_order_acquire) != 0;
            if ((pass == 0 && active) || (pass == 1 && ! active))
                obs_property_list_add_int (list, busLabel (h, b).c_str(), b);
        }
    }

    obs_properties_add_text (props, "info",
                             live ? "Diligence est ouvert : activez « OBS Studio » sur le groupe voulu dans Diligence (Groupes -> + Envoyer vers -> OBS Studio)."
                                  : "Diligence n'est pas ouvert : la source restera muette jusqu'a son lancement.",
                             OBS_TEXT_INFO);
    obs_properties_add_text (props, "megadock",
                             "MegaDock OBS : menu Docks -> Docks de navigateur personnalises -> http://127.0.0.1:17420/megadock",
                             OBS_TEXT_INFO);
    return props;
}

obs_source_info makeInfo()
{
    obs_source_info info {};
    info.id = "diligence_bus_source";
    info.type = OBS_SOURCE_TYPE_INPUT;
    info.output_flags = OBS_SOURCE_AUDIO;
    info.get_name = getName;
    info.create = create;
    info.destroy = destroy;
    info.update = update;
    info.get_defaults = getDefaults;
    info.get_properties = getProperties;
    info.icon_type = OBS_ICON_TYPE_AUDIO_INPUT;
    return info;
}

obs_source_info sourceInfo = makeInfo();
} // namespace

bool obs_module_load (void)
{
    obs_register_source (&sourceInfo);
    return true;
}
