/*
    Test du plugin OBS sans OBS : une fausse libobs minimale enregistre la source,
    un faux « Diligence » écrit un sinus dans le bus 3, et on vérifie que la source
    le renvoie à OBS sans trou ni saut, au bon format.

    Compilation (Linux) : voir obs-plugin/test/run-test.sh
*/
#include <obs-module.h>
#include <util/platform.h>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include "../../Source/Bridge/BusShare.h"

static obs_source_info registered {};
static std::mutex mutex;
static std::vector<float> received;
static uint32_t receivedRate = 0;
static int calls = 0, badFormat = 0;
static uint64_t lastTs = 0;
static int nonMonotonic = 0;
static long long busSetting = 2;

extern "C" {
void obs_register_source_s (const struct obs_source_info* info, size_t size) { std::memcpy (&registered, info, std::min (size, sizeof registered)); }
void obs_source_output_audio (obs_source_t*, const struct obs_source_audio* a)
{
    std::lock_guard<std::mutex> l (mutex);
    ++calls;
    if (a->format != AUDIO_FORMAT_FLOAT || a->speakers != SPEAKERS_STEREO) ++badFormat;
    if (a->timestamp <= lastTs) ++nonMonotonic;
    lastTs = a->timestamp;
    receivedRate = a->samples_per_sec;
    auto* f = reinterpret_cast<const float*> (a->data[0]);
    received.insert (received.end(), f, f + a->frames * 2);
}
uint64_t os_gettime_ns (void) { return (uint64_t) std::chrono::duration_cast<std::chrono::nanoseconds> (std::chrono::steady_clock::now().time_since_epoch()).count(); }
long long obs_data_get_int (obs_data_t*, const char*) { return busSetting; }
void obs_data_set_default_int (obs_data_t*, const char*, long long) {}
obs_properties_t* obs_properties_create (void) { return nullptr; }
obs_property_t* obs_properties_add_list (obs_properties_t*, const char*, const char*, enum obs_combo_type, enum obs_combo_format) { return nullptr; }
size_t obs_property_list_add_int (obs_property_t*, const char* name, long long v) { std::printf ("  choix %lld : %s\n", v, name); return 0; }
obs_property_t* obs_properties_add_text (obs_properties_t*, const char*, const char* d, enum obs_text_type) { std::printf ("  info : %s\n", d); return nullptr; }
}

int main()
{
    namespace bs = diligence::busshare;
    int failures = 0;
    auto check = [&] (bool ok, const char* what) { std::printf ("%s %s\n", ok ? "OK  " : "FAIL", what); failures += ok ? 0 : 1; };

    check (obs_module_load(), "le module se charge");
    check (registered.id != nullptr && std::string (registered.id) == "diligence_bus_source", "la source est enregistree");
    check ((registered.output_flags & OBS_SOURCE_AUDIO) != 0, "source audio");

    // faux Diligence
    bs::Mapping writer;
    check (writer.create(), "memoire partagee creee");
    auto* h = writer.header();
    h->sampleRate = 48000;
    bs::setName (h, 2, "Stream");

    std::printf ("Proprietes :\n");
    registered.get_properties (nullptr);

    void* src = registered.create (nullptr, reinterpret_cast<obs_source_t*> (0x1));

    // 1,5 s de sinus 440 Hz, blocs de 128 comme la TASCAM
    const double sr = 48000.0;
    std::vector<float> l (128), r (128);
    long long t = 0;
    const auto start = std::chrono::steady_clock::now();
    while (std::chrono::steady_clock::now() - start < std::chrono::milliseconds (1500))
    {
        for (int i = 0; i < 128; ++i, ++t)
        {
            l[i] = (float) std::sin (2.0 * M_PI * 440.0 * (double) t / sr);
            r[i] = -l[i];
        }
        bs::write (h, 2, l.data(), r.data(), 128);
        bs::write (h, 0, r.data(), l.data(), 128);   // autre bus : ne doit pas se mélanger
        h->heartbeat.fetch_add (1);
        std::this_thread::sleep_until (start + std::chrono::microseconds ((long long) (t * 1e6 / sr)));
    }
    std::this_thread::sleep_for (std::chrono::milliseconds (100));
    registered.destroy (src);

    {
    std::lock_guard<std::mutex> lock (mutex);
    const size_t frames = received.size() / 2;
    std::printf ("recu : %zu trames en %d envois, %u Hz\n", frames, calls, receivedRate);
    check (receivedRate == 48000, "frequence transmise");
    check (badFormat == 0, "format float stereo");
    check (nonMonotonic == 0, "horodatage croissant");
    check (frames > 48000 * 13 / 10, "au moins 1,3 s de son recu");

    // continuité : échantillon suivant = sinus avancé d'un pas ; R = -L (bon bus)
    int jumps = 0, wrongBus = 0;
    const double step = 2.0 * M_PI * 440.0 / sr;
    for (size_t i = 1; i < frames; ++i)
    {
        const double a = received[(i - 1) * 2], b = received[i * 2];
        const double predicted1 = a * std::cos (step) + std::sqrt (std::max (0.0, 1.0 - a * a)) * std::sin (step);
        const double predicted2 = a * std::cos (step) - std::sqrt (std::max (0.0, 1.0 - a * a)) * std::sin (step);
        if (std::abs (b - predicted1) > 2e-3 && std::abs (b - predicted2) > 2e-3) ++jumps;
        if (std::abs (received[i * 2] + received[i * 2 + 1]) > 1e-6) ++wrongBus;
    }
    std::printf ("ruptures : %d, echantillons d'un autre bus : %d\n", jumps, wrongBus);
    check (jumps == 0, "son continu, sans trou");
    check (wrongBus == 0, "bon bus (pas de melange)");
    }

    // Diligence s'arrête : la source doit se taire sans planter
    busSetting = 2;
    void* src2 = registered.create (nullptr, reinterpret_cast<obs_source_t*> (0x1));
    int before;
    { std::lock_guard<std::mutex> l (mutex); before = calls; }
    std::this_thread::sleep_for (std::chrono::milliseconds (800));
    registered.destroy (src2);
    check (calls - before <= 2, "silence quand Diligence ne tourne plus");

    std::printf (failures == 0 ? "\nPLUGIN OBS : TOUS LES TESTS PASSENT\n" : "\nPLUGIN OBS : ECHECS %d\n", failures);
    return failures == 0 ? 0 : 1;
}
