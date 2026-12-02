// Capture audio par processus (WASAPI process loopback) — Windows 10 build 19041+.
// Référence : exemple Microsoft "ApplicationLoopback" (Windows-classic-samples).

#include <map>
#include "AppCapture.h"

#ifndef NOMINMAX
 #define NOMINMAX
#endif
#include <windows.h>
#include <tlhelp32.h>
#include <shellapi.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <audiopolicy.h>
#include <endpointvolume.h>
#include <functiondiscoverykeys_devpkey.h>
#include <psapi.h>
#include <thread>
#include <atomic>

#if __has_include(<audioclientactivationparams.h>)
 #include <audioclientactivationparams.h>
#else
// SDK trop ancien (ou MinGW) : déclarations identiques à celles du SDK Windows 10.0.20348.
typedef enum AUDIOCLIENT_ACTIVATION_TYPE
{
    AUDIOCLIENT_ACTIVATION_TYPE_DEFAULT = 0,
    AUDIOCLIENT_ACTIVATION_TYPE_PROCESS_LOOPBACK = 1
} AUDIOCLIENT_ACTIVATION_TYPE;

typedef enum PROCESS_LOOPBACK_MODE
{
    PROCESS_LOOPBACK_MODE_INCLUDE_TARGET_PROCESS_TREE = 0,
    PROCESS_LOOPBACK_MODE_EXCLUDE_TARGET_PROCESS_TREE = 1
} PROCESS_LOOPBACK_MODE;

typedef struct AUDIOCLIENT_PROCESS_LOOPBACK_PARAMS
{
    DWORD TargetProcessId;
    PROCESS_LOOPBACK_MODE ProcessLoopbackMode;
} AUDIOCLIENT_PROCESS_LOOPBACK_PARAMS;

typedef struct AUDIOCLIENT_ACTIVATION_PARAMS
{
    AUDIOCLIENT_ACTIVATION_TYPE ActivationType;
    union
    {
        AUDIOCLIENT_PROCESS_LOOPBACK_PARAMS ProcessLoopbackParams;
    };
} AUDIOCLIENT_ACTIVATION_PARAMS;

 #define VIRTUAL_AUDIO_DEVICE_PROCESS_LOOPBACK L"VAD\\Process_Loopback"
#endif

#ifdef _MSC_VER
 #pragma comment (lib, "mmdevapi.lib")
 #pragma comment (lib, "ole32.lib")
#endif

namespace diligence
{

namespace
{
    template <typename T>
    struct ComPtr
    {
        T* p = nullptr;
        ~ComPtr()                   { reset(); }
        void reset()                { if (p != nullptr) { p->Release(); p = nullptr; } }
        T** put()                   { reset(); return &p; }
        T* operator->() const       { return p; }
        explicit operator bool() const { return p != nullptr; }
    };

    /** Reçoit la fin de ActivateAudioInterfaceAsync. Doit être « agile » (appelée depuis un autre thread). */
    class ActivationHandler : public IActivateAudioInterfaceCompletionHandler, public IAgileObject
    {
    public:
        ActivationHandler()  { done = CreateEventW (nullptr, TRUE, FALSE, nullptr); }
        virtual ~ActivationHandler() { CloseHandle (done); }

        HRESULT STDMETHODCALLTYPE QueryInterface (REFIID riid, void** out) override
        {
            if (riid == __uuidof (IUnknown) || riid == __uuidof (IActivateAudioInterfaceCompletionHandler))
                *out = static_cast<IActivateAudioInterfaceCompletionHandler*> (this);
            else if (riid == __uuidof (IAgileObject))
                *out = static_cast<IAgileObject*> (this);
            else
            {
                *out = nullptr;
                return E_NOINTERFACE;
            }
            AddRef();
            return S_OK;
        }

        ULONG STDMETHODCALLTYPE AddRef() override  { return (ULONG) ++refs; }
        ULONG STDMETHODCALLTYPE Release() override
        {
            const auto r = --refs;
            if (r == 0) delete this;
            return (ULONG) r;
        }

        HRESULT STDMETHODCALLTYPE ActivateCompleted (IActivateAudioInterfaceAsyncOperation* op) override
        {
            HRESULT hr = E_FAIL;
            IUnknown* unk = nullptr;
            if (SUCCEEDED (op->GetActivateResult (&hr, &unk)) && SUCCEEDED (hr) && unk != nullptr)
            {
                result = unk->QueryInterface (__uuidof (IAudioClient), (void**) &client);
                unk->Release();
            }
            else
            {
                result = FAILED (hr) ? hr : E_FAIL;
            }
            SetEvent (done);
            return S_OK;
        }

        HANDLE done = nullptr;
        HRESULT result = E_PENDING;
        IAudioClient* client = nullptr;   // à libérer par l'appelant

    private:
        std::atomic<long> refs { 1 };
    };

    juce::String processName (DWORD pid)
    {
        juce::String name = "PID " + juce::String ((int) pid);
        if (HANDLE h = OpenProcess (PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid))
        {
            wchar_t path[MAX_PATH] = {};
            DWORD size = MAX_PATH;
            if (QueryFullProcessImageNameW (h, 0, path, &size))
                name = juce::File (juce::String (path)).getFileNameWithoutExtension();
            CloseHandle (h);
        }
        return name;
    }

    juce::String hrText (const char* what, HRESULT hr)
    {
        return juce::String (what) + " (0x" + juce::String::toHexString ((int) hr) + ")";
    }
}

namespace { juce::StringPairArray listRenderIds(); }

//==============================================================================
struct AppCapture::Impl
{
    explicit Impl (ClockBridge& b) : bridge (b) {}
    ~Impl() { stop(); }

    bool start (DWORD pid, double sampleRate, bool exclude = false, const juce::String& endpointId = {})
    {
        stop();
        shouldRun = true;
        startedOk = false;
        error.clear();

        HANDLE ready = CreateEventW (nullptr, TRUE, FALSE, nullptr);
        worker = std::thread ([this, pid, sampleRate, ready, exclude, endpointId] { run (pid, sampleRate, ready, exclude, endpointId); });
        WaitForSingleObject (ready, 3000);
        CloseHandle (ready);
        return startedOk.load();
    }

    void stop()
    {
        shouldRun = false;
        if (worker.joinable())
            worker.join();
        running = false;
    }

    void run (DWORD pid, double sampleRate, HANDLE ready, bool exclude, const juce::String& endpointId)
    {
        CoInitializeEx (nullptr, COINIT_MULTITHREADED);
        {
            ComPtr<IAudioClient> client;
            ComPtr<IAudioCaptureClient> capture;
            HANDLE packetEvent = CreateEventW (nullptr, FALSE, FALSE, nullptr);

            auto fail = [&] (const juce::String& msg)
            {
                const juce::SpinLock::ScopedLockType sl (errorLock);
                error = msg;
            };

            HRESULT hr = S_OK;
            int channels = 2;   // canaux du flux reçu (2 en mode converti, ceux de la sortie sinon)
            if (endpointId.isNotEmpty())
            {
                // 1 bis) Écoute d'une sortie Windows (loopback) : tout ce qui y joue, sans pilote ni VB-Matrix.
                ComPtr<IMMDeviceEnumerator> enumerator;
                ComPtr<IMMDevice> device;
                hr = CoCreateInstance (__uuidof (MMDeviceEnumerator), nullptr, CLSCTX_ALL, __uuidof (IMMDeviceEnumerator), (void**) enumerator.put());
                if (SUCCEEDED (hr)) hr = enumerator->GetDevice (endpointId.toWideCharPointer(), device.put());
                if (SUCCEEDED (hr)) hr = device->Activate (__uuidof (IAudioClient), CLSCTX_ALL, nullptr, (void**) client.put());
                if (FAILED (hr) || ! client)
                    fail (hrText ("Ouverture de la sortie Windows impossible", hr));
                else
                {
                    WAVEFORMATEX fmt {};
                    fmt.wFormatTag = WAVE_FORMAT_IEEE_FLOAT;
                    fmt.nChannels = 2;
                    fmt.nSamplesPerSec = (DWORD) sampleRate;
                    fmt.wBitsPerSample = 32;
                    fmt.nBlockAlign = (WORD) (fmt.nChannels * fmt.wBitsPerSample / 8);
                    fmt.nAvgBytesPerSec = fmt.nSamplesPerSec * fmt.nBlockAlign;
                    hr = client->Initialize (AUDCLNT_SHAREMODE_SHARED,
                                             AUDCLNT_STREAMFLAGS_LOOPBACK | AUDCLNT_STREAMFLAGS_EVENTCALLBACK
                                               | AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM | AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY,
                                             200000, 0, &fmt, nullptr);
                    if (FAILED (hr))
                    {
                        // Windows refuse la conversion : format de la sortie (toujours float 32 en partagé),
                        // à condition qu'elle tourne à la fréquence de Diligence (Diligence aligne les VBMatrix).
                        client.reset();
                        device->Activate (__uuidof (IAudioClient), CLSCTX_ALL, nullptr, (void**) client.put());
                        WAVEFORMATEX* mix = nullptr;
                        hr = client ? client->GetMixFormat (&mix) : E_FAIL;
                        if (SUCCEEDED (hr) && mix != nullptr)
                        {
                            if ((double) mix->nSamplesPerSec != sampleRate || mix->wBitsPerSample != 32)
                                hr = AUDCLNT_E_UNSUPPORTED_FORMAT;
                            else
                            {
                                channels = juce::jmax (1, (int) mix->nChannels);
                                hr = client->Initialize (AUDCLNT_SHAREMODE_SHARED,
                                                         AUDCLNT_STREAMFLAGS_LOOPBACK | AUDCLNT_STREAMFLAGS_EVENTCALLBACK,
                                                         200000, 0, mix, nullptr);
                            }
                            CoTaskMemFree (mix);
                        }
                    }
                    if (SUCCEEDED (hr)) hr = client->SetEventHandle (packetEvent);
                    if (SUCCEEDED (hr)) hr = client->GetService (__uuidof (IAudioCaptureClient), (void**) capture.put());
                    if (SUCCEEDED (hr)) hr = client->Start();
                    if (FAILED (hr))
                        fail (hrText ("Écoute de la sortie Windows impossible", hr));
                }
            }
            else
            {
            // 1) Activation du client audio virtuel "Process_Loopback" ciblé sur le processus.
            AUDIOCLIENT_ACTIVATION_PARAMS params {};
            params.ActivationType = AUDIOCLIENT_ACTIVATION_TYPE_PROCESS_LOOPBACK;
            params.ProcessLoopbackParams.TargetProcessId = pid;
            // exclude : tout le son de Windows SAUF ce processus (utilisé avec le PID de Diligence)
            params.ProcessLoopbackParams.ProcessLoopbackMode = exclude ? PROCESS_LOOPBACK_MODE_EXCLUDE_TARGET_PROCESS_TREE
                                                                       : PROCESS_LOOPBACK_MODE_INCLUDE_TARGET_PROCESS_TREE;

            PROPVARIANT pv {};
            pv.vt = VT_BLOB;
            pv.blob.cbSize = sizeof (params);
            pv.blob.pBlobData = reinterpret_cast<BYTE*> (&params);

            auto* handler = new ActivationHandler();
            IActivateAudioInterfaceAsyncOperation* op = nullptr;
            hr = ActivateAudioInterfaceAsync (VIRTUAL_AUDIO_DEVICE_PROCESS_LOOPBACK, __uuidof (IAudioClient),
                                                      &pv, handler, &op);
            if (SUCCEEDED (hr))
            {
                WaitForSingleObject (handler->done, 5000);
                hr = handler->result;
                client.p = handler->client;
            }
            if (op != nullptr) op->Release();
            handler->Release();

            if (FAILED (hr) || ! client)
            {
                fail (hrText ("Activation de la capture impossible (Windows 10 2004 minimum)", hr));
            }
            else
            {
                // 2) Format demandé : float 32 bits stéréo à la fréquence du moteur (Windows convertit).
                WAVEFORMATEX fmt {};
                fmt.wFormatTag = WAVE_FORMAT_IEEE_FLOAT;
                fmt.nChannels = 2;
                fmt.nSamplesPerSec = (DWORD) sampleRate;
                fmt.wBitsPerSample = 32;
                fmt.nBlockAlign = (WORD) (fmt.nChannels * fmt.wBitsPerSample / 8);
                fmt.nAvgBytesPerSec = fmt.nSamplesPerSec * fmt.nBlockAlign;

                hr = client->Initialize (AUDCLNT_SHAREMODE_SHARED,
                                         AUDCLNT_STREAMFLAGS_LOOPBACK | AUDCLNT_STREAMFLAGS_EVENTCALLBACK
                                           | AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM | AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY,
                                         200000 /* 20 ms */, 0, &fmt, nullptr);
                if (SUCCEEDED (hr)) hr = client->SetEventHandle (packetEvent);
                if (SUCCEEDED (hr)) hr = client->GetService (__uuidof (IAudioCaptureClient), (void**) capture.put());
                if (SUCCEEDED (hr)) hr = client->Start();

                if (FAILED (hr))
                    fail (hrText ("Initialisation de la capture impossible", hr));
            }
            }

            startedOk = SUCCEEDED (hr) && capture;
            running = startedOk.load();
            SetEvent (ready);

            // 3) Boucle de capture
            std::vector<float> left (8192), right (8192);
            while (shouldRun && running)
            {
                // en écoute de sortie, Windows ne signale pas toujours l'évènement : on relit aussi toutes les 5 ms
                WaitForSingleObject (packetEvent, endpointId.isNotEmpty() ? 5 : 100);

                UINT32 frames = 0;
                while (shouldRun && SUCCEEDED (capture->GetNextPacketSize (&frames)) && frames > 0)
                {
                    BYTE* data = nullptr;
                    DWORD flags = 0;
                    if (FAILED (capture->GetBuffer (&data, &frames, &flags, nullptr, nullptr)))
                        break;

                    const int n = (int) juce::jmin<UINT32> (frames, (UINT32) left.size());
                    if ((flags & AUDCLNT_BUFFERFLAGS_SILENT) != 0 || data == nullptr)
                    {
                        std::fill (left.begin(), left.begin() + n, 0.0f);
                        std::fill (right.begin(), right.begin() + n, 0.0f);
                    }
                    else
                    {
                        const auto* src = reinterpret_cast<const float*> (data);
                        const int r = channels > 1 ? 1 : 0;
                        for (int i = 0; i < n; ++i)
                        {
                            left[(size_t) i]  = src[i * channels];
                            right[(size_t) i] = src[i * channels + r];
                        }
                    }
                    float pk = 0.0f;
                    for (int i = 0; i < n; ++i)
                        pk = juce::jmax (pk, std::abs (left[(size_t) i]), std::abs (right[(size_t) i]));
                    if (pk > peak.load()) peak = pk;
                    framesIn += (juce::uint64) n;
                    bridge.push (left.data(), right.data(), n);
                    capture->ReleaseBuffer (frames);
                }
            }

            if (client) client->Stop();
            CloseHandle (packetEvent);
        }
        running = false;
        CoUninitialize();
    }

    juce::String getError() const
    {
        const juce::SpinLock::ScopedLockType sl (errorLock);
        return error;
    }

    ClockBridge& bridge;
    std::thread worker;
    std::atomic<bool> shouldRun { false }, running { false }, startedOk { false };
    std::atomic<juce::uint64> framesIn { 0 };
    std::atomic<float> peak { 0.0f };
    mutable juce::SpinLock errorLock;
    juce::String error;
};

//==============================================================================
AppCapture::AppCapture (ClockBridge& b) : impl (std::make_unique<Impl> (b)), bridge (b) {}
AppCapture::~AppCapture() = default;

bool AppCapture::isSupported()
{
    return true;   // la version de Windows (10 build 19041+) est vérifiée au démarrage de la capture
}

bool AppCapture::start (juce::uint32 newPid, const juce::String& name, double sampleRate)
{
    pid = newPid;
    appName = name;
    return impl->start ((DWORD) newPid, sampleRate);
}

bool AppCapture::startSystem (double sampleRate)
{
    pid = (juce::uint32) GetCurrentProcessId();
    appName = "Windows";
    return impl->start ((DWORD) pid, sampleRate, true);
}

bool AppCapture::startEndpoint (const juce::String& deviceName, double sampleRate)
{
    juce::String id;
    const auto ids = listRenderIds();
    for (auto& key : ids.getAllKeys())
        if (ids[key] == deviceName)
            id = key;
    pid = 0;
    appName = deviceName;
    if (id.isEmpty())
    {
        impl->stop();
        const juce::SpinLock::ScopedLockType sl (impl->errorLock);
        impl->error = juce::String (juce::CharPointer_UTF8 ("Sortie Windows introuvable : ")) + deviceName;
        return false;
    }
    return impl->start (0, sampleRate, false, id);
}

void AppCapture::stop()
{
    impl->stop();
    pid = 0;
    appName.clear();
}

bool AppCapture::isRunning() const          { return impl->running.load(); }
juce::uint64 AppCapture::getFramesReceived() const { return impl->framesIn.load(); }
float AppCapture::takePeak()                { return impl->peak.exchange (0.0f); }
juce::String AppCapture::getLastError() const { return impl->getError(); }

juce::Array<AudioAppInfo> AppCapture::listAudioApps()
{
    juce::Array<AudioAppInfo> apps;
    const bool comInit = SUCCEEDED (CoInitializeEx (nullptr, COINIT_APARTMENTTHREADED));

    {
        ComPtr<IMMDeviceEnumerator> enumerator;
        ComPtr<IMMDeviceCollection> devices;
        if (SUCCEEDED (CoCreateInstance (__uuidof (MMDeviceEnumerator), nullptr, CLSCTX_ALL,
                                         __uuidof (IMMDeviceEnumerator), (void**) enumerator.put()))
            && SUCCEEDED (enumerator->EnumAudioEndpoints (eRender, DEVICE_STATE_ACTIVE, devices.put())))
        {
            UINT count = 0;
            devices->GetCount (&count);
            for (UINT d = 0; d < count; ++d)
            {
                ComPtr<IMMDevice> device;
                ComPtr<IAudioSessionManager2> manager;
                ComPtr<IAudioSessionEnumerator> sessions;
                if (FAILED (devices->Item (d, device.put()))
                    || FAILED (device->Activate (__uuidof (IAudioSessionManager2), CLSCTX_ALL, nullptr, (void**) manager.put()))
                    || FAILED (manager->GetSessionEnumerator (sessions.put())))
                    continue;

                int n = 0;
                sessions->GetCount (&n);
                for (int i = 0; i < n; ++i)
                {
                    ComPtr<IAudioSessionControl> control;
                    ComPtr<IAudioSessionControl2> control2;
                    DWORD pid = 0;
                    if (FAILED (sessions->GetSession (i, control.put()))
                        || FAILED (control->QueryInterface (__uuidof (IAudioSessionControl2), (void**) control2.put()))
                        || FAILED (control2->GetProcessId (&pid)) || pid == 0
                        || pid == GetCurrentProcessId())
                        continue;

                    bool known = false;
                    for (auto& a : apps)
                        known = known || a.pid == pid;
                    if (! known)
                        apps.add ({ (juce::uint32) pid, processName (pid) });
                }
            }
        }
    }

    if (comInit)
        CoUninitialize();

    std::sort (apps.begin(), apps.end(), [] (const AudioAppInfo& a, const AudioAppInfo& b) { return a.name.compareIgnoreCase (b.name) < 0; });
    return apps;
}

} // namespace diligence

//==============================================================================
// Sortie par appli : interface interne « Windows.Media.Internal.AudioPolicyConfig »
// (non documentée ; disposition reprise d'EarTrumpet, licence MIT).
//==============================================================================
#include <inspectable.h>
#include <winstring.h>

namespace diligence
{
namespace
{
    struct IAudioPolicyConfigFactoryCompat : public IInspectable
    {
        // 19 méthodes inutilisées (contexte de volume, sonnerie, appli de chat…)
        virtual HRESULT STDMETHODCALLTYPE unused01() = 0; virtual HRESULT STDMETHODCALLTYPE unused02() = 0;
        virtual HRESULT STDMETHODCALLTYPE unused03() = 0; virtual HRESULT STDMETHODCALLTYPE unused04() = 0;
        virtual HRESULT STDMETHODCALLTYPE unused05() = 0; virtual HRESULT STDMETHODCALLTYPE unused06() = 0;
        virtual HRESULT STDMETHODCALLTYPE unused07() = 0; virtual HRESULT STDMETHODCALLTYPE unused08() = 0;
        virtual HRESULT STDMETHODCALLTYPE unused09() = 0; virtual HRESULT STDMETHODCALLTYPE unused10() = 0;
        virtual HRESULT STDMETHODCALLTYPE unused11() = 0; virtual HRESULT STDMETHODCALLTYPE unused12() = 0;
        virtual HRESULT STDMETHODCALLTYPE unused13() = 0; virtual HRESULT STDMETHODCALLTYPE unused14() = 0;
        virtual HRESULT STDMETHODCALLTYPE unused15() = 0; virtual HRESULT STDMETHODCALLTYPE unused16() = 0;
        virtual HRESULT STDMETHODCALLTYPE unused17() = 0; virtual HRESULT STDMETHODCALLTYPE unused18() = 0;
        virtual HRESULT STDMETHODCALLTYPE unused19() = 0;
        virtual HRESULT STDMETHODCALLTYPE SetPersistedDefaultAudioEndpoint (UINT32 pid, EDataFlow flow, ERole role, HSTRING deviceId) = 0;
        virtual HRESULT STDMETHODCALLTYPE GetPersistedDefaultAudioEndpoint (UINT32 pid, EDataFlow flow, ERole role, HSTRING* deviceId) = 0;
        virtual HRESULT STDMETHODCALLTYPE ClearAllPersistedApplicationDefaultEndpoints() = 0;
    };

    using RoGetActivationFactoryFn = HRESULT (WINAPI*) (HSTRING, REFIID, void**);
    using WindowsCreateStringFn = HRESULT (WINAPI*) (PCNZWCH, UINT32, HSTRING*);
    using WindowsDeleteStringFn = HRESULT (WINAPI*) (HSTRING);
    using WindowsGetStringRawBufferFn = PCWSTR (WINAPI*) (HSTRING, UINT32*);

    struct PolicyConfig
    {
        RoGetActivationFactoryFn roGetActivationFactory = nullptr;
        WindowsCreateStringFn createString = nullptr;
        WindowsDeleteStringFn deleteString = nullptr;
        WindowsGetStringRawBufferFn rawBuffer = nullptr;
        IAudioPolicyConfigFactoryCompat* factory = nullptr;

        PolicyConfig()
        {
            HMODULE combase = LoadLibraryW (L"combase.dll");
            if (combase == nullptr)
                return;
            roGetActivationFactory = (RoGetActivationFactoryFn) (void*) GetProcAddress (combase, "RoGetActivationFactory");
            createString = (WindowsCreateStringFn) (void*) GetProcAddress (combase, "WindowsCreateString");
            deleteString = (WindowsDeleteStringFn) (void*) GetProcAddress (combase, "WindowsDeleteString");
            rawBuffer = (WindowsGetStringRawBufferFn) (void*) GetProcAddress (combase, "WindowsGetStringRawBuffer");
            if (roGetActivationFactory == nullptr || createString == nullptr || deleteString == nullptr || rawBuffer == nullptr)
                return;

            const wchar_t* cls = L"Windows.Media.Internal.AudioPolicyConfig";
            HSTRING name = nullptr;
            if (FAILED (createString (cls, (UINT32) wcslen (cls), &name)))
                return;

            // Windows 11 / 10 21H2+ puis versions plus anciennes
            const GUID iid21H2    = { 0xab3d4648, 0xe242, 0x459f, { 0xb0, 0x2f, 0x54, 0x1c, 0x70, 0x30, 0x63, 0x24 } };
            const GUID iidOlder   = { 0x2a59116d, 0x6c4f, 0x45e0, { 0xa7, 0x4f, 0x70, 0x7e, 0x3f, 0xef, 0x92, 0x58 } };
            for (auto& iid : { iid21H2, iidOlder })
                if (SUCCEEDED (roGetActivationFactory (name, iid, (void**) &factory)) && factory != nullptr)
                    break;
            deleteString (name);
        }

        static PolicyConfig& get()
        {
            static PolicyConfig instance;   // créé sur le fil message (COM déjà initialisé par JUCE)
            return instance;
        }
    };

    const wchar_t* mmdevToken = L"\\\\?\\SWD#MMDEVAPI#";
    const wchar_t* renderInterface = L"#{e6327cad-dcec-4949-ae8a-991e976a79d2}";

    juce::StringPairArray scanRenderIds();

    /** id MMDevice (« {0.0.0.00000000}.{guid} ») <-> nom Windows, pour les sorties actives.
        Gardé 2 s : relire chaque périphérique à chaque appel coûtait cher (une fois par appli). */
    juce::StringPairArray listRenderIds()
    {
        static juce::CriticalSection lock;
        static juce::StringPairArray cache;
        static juce::uint32 cachedAt = 0;
        const juce::ScopedLock sl (lock);
        const auto now = juce::Time::getMillisecondCounter();
        if (cachedAt == 0 || now - cachedAt > 2000)
        {
            cache = scanRenderIds();
            cachedAt = juce::jmax ((juce::uint32) 1, now);
        }
        return cache;
    }

    juce::StringPairArray scanRenderIds()
    {
        juce::StringPairArray idToName;
        ComPtr<IMMDeviceEnumerator> enumerator;
        ComPtr<IMMDeviceCollection> devices;
        if (FAILED (CoCreateInstance (__uuidof (MMDeviceEnumerator), nullptr, CLSCTX_ALL, __uuidof (IMMDeviceEnumerator), (void**) enumerator.put()))
            || FAILED (enumerator->EnumAudioEndpoints (eRender, DEVICE_STATE_ACTIVE, devices.put())))
            return idToName;

        UINT count = 0;
        devices->GetCount (&count);
        juce::StringArray ids, names;
        for (UINT d = 0; d < count; ++d)
        {
            ComPtr<IMMDevice> device;
            ComPtr<IPropertyStore> props;
            LPWSTR id = nullptr;
            if (FAILED (devices->Item (d, device.put())) || FAILED (device->GetId (&id)))
                continue;
            juce::String name;
            if (SUCCEEDED (device->OpenPropertyStore (STGM_READ, props.put())))
            {
                PROPVARIANT pv;
                PropVariantInit (&pv);
                // PKEY_Device_FriendlyName, défini ici pour ne dépendre d'aucune bibliothèque de GUID
                const PROPERTYKEY friendlyName { { 0xa45c254e, 0xdf1c, 0x4efd, { 0x80, 0x20, 0x67, 0xd1, 0x46, 0xa8, 0x50, 0xe0 } }, 14 };
                if (SUCCEEDED (props->GetValue (friendlyName, &pv)) && pv.vt == VT_LPWSTR)
                    name = juce::String (pv.pwszVal);
                PropVariantClear (&pv);
            }
            ids.add (juce::String (id));
            names.add (name);
            CoTaskMemFree (id);
        }

        // Mêmes noms que la liste de Diligence (JUCE) : sortie par défaut en tête, puis numéros sur les doublons
        // (« Haut-parleurs (VB-Audio Matrix VAIO) (2) »…), sinon deux sorties au même nom seraient confondues.
        if (enumerator)
        {
            ComPtr<IMMDevice> def;
            LPWSTR defId = nullptr;
            if (SUCCEEDED (enumerator->GetDefaultAudioEndpoint (eRender, eConsole, def.put())) && SUCCEEDED (def->GetId (&defId)))
            {
                const int i = ids.indexOf (juce::String (defId));
                if (i > 0) { ids.move (i, 0); names.move (i, 0); }
                CoTaskMemFree (defId);
            }
        }
        names.appendNumbersToDuplicates (false, false);
        for (int i = 0; i < ids.size(); ++i)
            idToName.set (ids[i], names[i]);
        return idToName;
    }
}

bool AppRouting::isSupported()
{
    return PolicyConfig::get().factory != nullptr;
}

juce::Array<AudioSessionInfo> AppRouting::listSessions()
{
    // COM n'est pas forcément initialisé sur ce fil : sans ça, CoCreateInstance échoue et la liste reste vide
    struct ComScope
    {
        bool owned = SUCCEEDED (CoInitializeEx (nullptr, COINIT_APARTMENTTHREADED));
        ~ComScope() { if (owned) CoUninitialize(); }
    } com;

    juce::Array<AudioSessionInfo> list;
    bool systemAdded = false;

    ComPtr<IMMDeviceEnumerator> enumerator;
    ComPtr<IMMDeviceCollection> devices;
    if (FAILED (CoCreateInstance (__uuidof (MMDeviceEnumerator), nullptr, CLSCTX_ALL, __uuidof (IMMDeviceEnumerator), (void**) enumerator.put()))
        || FAILED (enumerator->EnumAudioEndpoints (eRender, DEVICE_STATE_ACTIVE, devices.put())))
        return list;

    UINT count = 0;
    devices->GetCount (&count);
    for (UINT d = 0; d < count; ++d)
    {
        ComPtr<IMMDevice> device;
        ComPtr<IAudioSessionManager2> manager;
        ComPtr<IAudioSessionEnumerator> sessions;
        if (FAILED (devices->Item (d, device.put()))
            || FAILED (device->Activate (__uuidof (IAudioSessionManager2), CLSCTX_ALL, nullptr, (void**) manager.put()))
            || FAILED (manager->GetSessionEnumerator (sessions.put())))
            continue;

        int n = 0;
        sessions->GetCount (&n);
        for (int i = 0; i < n; ++i)
        {
            ComPtr<IAudioSessionControl> control;
            ComPtr<IAudioSessionControl2> control2;
            if (FAILED (sessions->GetSession (i, control.put()))
                || FAILED (control->QueryInterface (__uuidof (IAudioSessionControl2), (void**) control2.put())))
                continue;

            if (control2->IsSystemSoundsSession() == S_OK)
            {
                if (! systemAdded)
                    list.add ({ 0, systemSoundsName(), true });
                systemAdded = true;
                continue;
            }

            DWORD pid = 0;
            if (FAILED (control2->GetProcessId (&pid)) || pid == 0 || pid == GetCurrentProcessId())
                continue;
            bool known = false;
            for (auto& s : list)
                known = known || s.pid == pid;
            if (! known)
                list.add ({ (juce::uint32) pid, processName (pid), false });
        }
    }

    std::sort (list.begin(), list.end(), [] (const AudioSessionInfo& a, const AudioSessionInfo& b)
    {
        if (a.isSystemSounds != b.isSystemSounds) return a.isSystemSounds;
        return a.name.compareIgnoreCase (b.name) < 0;
    });
    return list;
}

juce::Array<AudioSessionInfo> AppRouting::listWindowApps()
{
    struct Ctx { juce::Array<DWORD> pids; };
    Ctx ctx;
    EnumWindows ([] (HWND h, LPARAM lp) -> BOOL
    {
        auto& c = *reinterpret_cast<Ctx*> (lp);
        if (! IsWindowVisible (h) || GetWindow (h, GW_OWNER) != nullptr || GetWindowTextLengthW (h) == 0
            || (GetWindowLongW (h, GWL_EXSTYLE) & WS_EX_TOOLWINDOW) != 0)
            return TRUE;
        DWORD pid = 0;
        GetWindowThreadProcessId (h, &pid);
        if (pid != 0 && pid != GetCurrentProcessId())
            c.pids.addIfNotAlreadyThere (pid);
        return TRUE;
    }, reinterpret_cast<LPARAM> (&ctx));

    // fenêtres du système, pas des applis qui jouent du son
    static const char* ignored[] = { "explorer", "ApplicationFrameHost", "TextInputHost", "SystemSettings", "ShellExperienceHost",
                                     "StartMenuExperienceHost", "SearchHost", "LockApp", "Diligence", "SearchApp", "dwm",
                                     "VBAudioMatrix", "VBAudioMatrixCoconut", "VBAudioMatrix_x64", "VBAudioMatrixCoconut_x64" };
    juce::Array<AudioSessionInfo> list;
    juce::StringArray names;
    for (auto pid : ctx.pids)
    {
        const auto name = processName (pid);
        bool skip = name.startsWith ("PID ") || names.contains (name, true);
        for (auto* ig : ignored)
            skip = skip || name.equalsIgnoreCase (ig);
        if (skip)
            continue;
        names.add (name);
        list.add ({ (juce::uint32) pid, name, false });
    }
    return list;
}

juce::String AppRouting::setOutput (juce::uint32 pid, const juce::String& deviceName)
{
    auto& pc = PolicyConfig::get();
    if (pc.factory == nullptr)
        return juce::String (juce::CharPointer_UTF8 ("Cette version de Windows ne permet pas de choisir la sortie d'une appli depuis Diligence."));

    HSTRING hs = nullptr;
    if (deviceName.isNotEmpty())
    {
        juce::String id;
        const auto ids = listRenderIds();
        for (auto& key : ids.getAllKeys())
            if (ids[key] == deviceName)
                id = key;
        if (id.isEmpty())
            return juce::String (juce::CharPointer_UTF8 ("Sortie introuvable : ")) + deviceName;

        const auto full = juce::String (mmdevToken) + id + juce::String (renderInterface);
        const auto w = full.toWideCharPointer();
        if (FAILED (pc.createString (w, (UINT32) wcslen (w), &hs)))
            return "WindowsCreateString";
    }

    const HRESULT a = pc.factory->SetPersistedDefaultAudioEndpoint ((UINT32) pid, eRender, eMultimedia, hs);
    const HRESULT b = pc.factory->SetPersistedDefaultAudioEndpoint ((UINT32) pid, eRender, eConsole, hs);
    if (hs != nullptr)
        pc.deleteString (hs);
    return SUCCEEDED (a) && SUCCEEDED (b) ? juce::String()
                                          : juce::String (juce::CharPointer_UTF8 ("Windows a refus\xc3\xa9 le changement (code 0x")) + juce::String::toHexString ((int) (FAILED (a) ? a : b)) + ")";
}

juce::String AppRouting::getOutput (juce::uint32 pid)
{
    auto& pc = PolicyConfig::get();
    if (pc.factory == nullptr)
        return {};

    HSTRING hs = nullptr;
    if (FAILED (pc.factory->GetPersistedDefaultAudioEndpoint ((UINT32) pid, eRender, eMultimedia, &hs)) || hs == nullptr)
        return {};
    UINT32 len = 0;
    juce::String full (pc.rawBuffer (hs, &len));
    pc.deleteString (hs);

    full = full.fromFirstOccurrenceOf ("SWD#MMDEVAPI#", false, true).upToFirstOccurrenceOf ("#{", false, false);
    return listRenderIds()[full];
}

//==============================================================================
// Sortie par défaut de Windows : interface IPolicyConfig (non documentée, stable depuis Windows 7 ;
// utilisée par SoundSwitch, EarTrumpet, AudioDeviceCmdlets…). Seul moyen de déplacer les sons système.
namespace
{
    struct DECLSPEC_UUID ("f8679f50-850a-41cf-9c72-430f290290c8") IPolicyConfigWin : public IUnknown
    {
        virtual HRESULT STDMETHODCALLTYPE GetMixFormat (PCWSTR, void**) = 0;
        virtual HRESULT STDMETHODCALLTYPE GetDeviceFormat (PCWSTR, INT, void**) = 0;
        virtual HRESULT STDMETHODCALLTYPE ResetDeviceFormat (PCWSTR) = 0;
        virtual HRESULT STDMETHODCALLTYPE SetDeviceFormat (PCWSTR, void*, void*) = 0;
        virtual HRESULT STDMETHODCALLTYPE GetProcessingPeriod (PCWSTR, INT, PINT64, PINT64) = 0;
        virtual HRESULT STDMETHODCALLTYPE SetProcessingPeriod (PCWSTR, PINT64) = 0;
        virtual HRESULT STDMETHODCALLTYPE GetShareMode (PCWSTR, void*) = 0;
        virtual HRESULT STDMETHODCALLTYPE SetShareMode (PCWSTR, void*) = 0;
        virtual HRESULT STDMETHODCALLTYPE GetPropertyValue (PCWSTR, const PROPERTYKEY&, PROPVARIANT*) = 0;
        virtual HRESULT STDMETHODCALLTYPE SetPropertyValue (PCWSTR, const PROPERTYKEY&, PROPVARIANT*) = 0;
        virtual HRESULT STDMETHODCALLTYPE SetDefaultEndpoint (PCWSTR wszDeviceId, ERole role) = 0;
        virtual HRESULT STDMETHODCALLTYPE SetEndpointVisibility (PCWSTR, INT) = 0;
    };

    const CLSID clsidPolicyConfigClient { 0x870af99c, 0x171d, 0x4f9e, { 0xaf, 0x0d, 0xe6, 0x3d, 0xf4, 0x0c, 0x2b, 0xc9 } };
    const IID   iidPolicyConfig         { 0xf8679f50, 0x850a, 0x41cf, { 0x9c, 0x72, 0x43, 0x0f, 0x29, 0x02, 0x90, 0xc8 } };
}

juce::String AppRouting::setDefaultOutput (const juce::String& deviceName)
{
    juce::String id;
    const auto ids = listRenderIds();
    for (auto& key : ids.getAllKeys())
        if (ids[key] == deviceName)
            id = key;
    if (id.isEmpty())
        return juce::String (juce::CharPointer_UTF8 ("Sortie introuvable : ")) + deviceName;

    ComPtr<IPolicyConfigWin> policy;
    if (FAILED (CoCreateInstance (clsidPolicyConfigClient, nullptr, CLSCTX_ALL, iidPolicyConfig, (void**) policy.put())))
        return juce::String (juce::CharPointer_UTF8 ("Windows ne permet pas de changer la sortie par défaut depuis Diligence."));

    const auto w = id.toWideCharPointer();
    const HRESULT a = policy->SetDefaultEndpoint (w, eConsole);       // sons système, la plupart des applis
    const HRESULT b = policy->SetDefaultEndpoint (w, eMultimedia);
    return SUCCEEDED (a) && SUCCEEDED (b) ? juce::String()
                                          : juce::String (juce::CharPointer_UTF8 ("Windows a refus\xc3\xa9 le changement (code 0x")) + juce::String::toHexString ((int) (FAILED (a) ? a : b)) + ")";
}

juce::String AppRouting::getDefaultOutput()
{
    ComPtr<IMMDeviceEnumerator> enumerator;
    ComPtr<IMMDevice> device;
    LPWSTR id = nullptr;
    if (FAILED (CoCreateInstance (__uuidof (MMDeviceEnumerator), nullptr, CLSCTX_ALL, __uuidof (IMMDeviceEnumerator), (void**) enumerator.put()))
        || FAILED (enumerator->GetDefaultAudioEndpoint (eRender, eConsole, device.put()))
        || FAILED (device->GetId (&id)))
        return {};
    const auto name = listRenderIds()[juce::String (id)];
    CoTaskMemFree (id);
    return name;
}

//==============================================================================
juce::String AppRouting::checkAudioService()
{
    struct ComScope
    {
        bool owned = SUCCEEDED (CoInitializeEx (nullptr, COINIT_APARTMENTTHREADED));
        ~ComScope() { if (owned) CoUninitialize(); }
    } com;

    ComPtr<IMMDeviceEnumerator> enumerator;
    ComPtr<IMMDevice> device;
    ComPtr<IAudioClient> client;
    HRESULT hr = CoCreateInstance (__uuidof (MMDeviceEnumerator), nullptr, CLSCTX_ALL, __uuidof (IMMDeviceEnumerator), (void**) enumerator.put());
    if (SUCCEEDED (hr)) hr = enumerator->GetDefaultAudioEndpoint (eRender, eConsole, device.put());
    if (hr == (HRESULT) 0x80070490)   // aucune sortie par défaut : rien à conclure
        return {};
    if (SUCCEEDED (hr)) hr = device->Activate (__uuidof (IAudioClient), CLSCTX_ALL, nullptr, (void**) client.put());
    if (SUCCEEDED (hr))
    {
        WAVEFORMATEX* mix = nullptr;
        hr = client->GetMixFormat (&mix);
        if (SUCCEEDED (hr))
        {
            hr = client->Initialize (AUDCLNT_SHAREMODE_SHARED, 0, 1000000 /* 100 ms */, 0, mix, nullptr);
            CoTaskMemFree (mix);
        }
    }

    const auto code = (juce::uint32) hr;
    // 0x800706CC (RPC_S_DUPLICATE_ENDPOINT) : le service Audiosrv a planté et n'accepte plus de flux ;
    // 0x88890010 AUDCLNT_E_SERVICE_NOT_RUNNING ; 0x800706BA / 0x800706BE : service injoignable.
    if (code == 0x800706CCu || code == 0x88890010u || code == 0x800706BAu || code == 0x800706BEu)
        return juce::String (juce::CharPointer_UTF8 ("Service audio Windows en panne (code 0x"))
               + juce::String::toHexString ((int) code).toUpperCase()
               + juce::String (juce::CharPointer_UTF8 (") : aucune appli ne peut plus ouvrir de son. Red\xc3\xa9marrez le PC."));
    return {};
}

juce::String AppRouting::restartAudioService()
{
    SHELLEXECUTEINFOW sei {};
    sei.cbSize = sizeof (sei);
    sei.fMask = SEE_MASK_NOCLOSEPROCESS;
    sei.lpVerb = L"runas";
    sei.lpFile = L"powershell.exe";
    sei.lpParameters = L"-NoProfile -WindowStyle Hidden -Command \"Restart-Service -Name AudioEndpointBuilder,Audiosrv -Force\"";
    sei.nShow = SW_HIDE;
    if (! ShellExecuteExW (&sei))
    {
        const auto err = GetLastError();
        return err == ERROR_CANCELLED
            ? juce::String (juce::CharPointer_UTF8 ("Autorisation administrateur annul\xc3\xa9" "e."))
            : juce::String (juce::CharPointer_UTF8 ("Impossible de red\xc3\xa9marrer le service audio (code ")) + juce::String ((int) err) + ").";
    }
    if (sei.hProcess != nullptr)
    {
        WaitForSingleObject (sei.hProcess, 15000);
        CloseHandle (sei.hProcess);
    }
    Sleep (1200);
    return {};
}

//==============================================================================
AppRouting::AlignReport AppRouting::alignEndpoints (int sampleRate, const juce::StringArray& formatFilters, const juce::StringArray& volumeFilters)
{
    struct ComScope
    {
        bool owned = SUCCEEDED (CoInitializeEx (nullptr, COINIT_APARTMENTTHREADED));
        ~ComScope() { if (owned) CoUninitialize(); }
    } com;

    AlignReport report;
    auto matches = [] (const juce::String& name, const juce::StringArray& filters)
    {
        for (auto& f : filters)
            if (f.isNotEmpty() && name.containsIgnoreCase (f))
                return true;
        return false;
    };

    ComPtr<IMMDeviceEnumerator> enumerator;
    ComPtr<IMMDeviceCollection> devices;
    if (FAILED (CoCreateInstance (__uuidof (MMDeviceEnumerator), nullptr, CLSCTX_ALL, __uuidof (IMMDeviceEnumerator), (void**) enumerator.put()))
        || FAILED (enumerator->EnumAudioEndpoints (eAll, DEVICE_STATE_ACTIVE, devices.put())))
        return report;

    ComPtr<IPolicyConfigWin> policy;
    CoCreateInstance (clsidPolicyConfigClient, nullptr, CLSCTX_ALL, iidPolicyConfig, (void**) policy.put());

    UINT count = 0;
    devices->GetCount (&count);
    for (UINT d = 0; d < count; ++d)
    {
        ComPtr<IMMDevice> device;
        ComPtr<IPropertyStore> props;
        LPWSTR rawId = nullptr;
        if (FAILED (devices->Item (d, device.put())) || FAILED (device->GetId (&rawId)))
            continue;
        const juce::String id (rawId);
        CoTaskMemFree (rawId);

        juce::String name;
        if (SUCCEEDED (device->OpenPropertyStore (STGM_READ, props.put())))
        {
            PROPVARIANT pv;
            PropVariantInit (&pv);
            const PROPERTYKEY friendlyName { { 0xa45c254e, 0xdf1c, 0x4efd, { 0x80, 0x20, 0x67, 0xd1, 0x46, 0xa8, 0x50, 0xe0 } }, 14 };
            if (SUCCEEDED (props->GetValue (friendlyName, &pv)) && pv.vt == VT_LPWSTR)
                name = juce::String (pv.pwszVal);
            PropVariantClear (&pv);
        }

        // 1) fréquence du « Format par défaut » (mode partagé) = celle de Diligence
        if (sampleRate > 0 && policy && matches (name, formatFilters))
        {
            WAVEFORMATEX* current = nullptr;
            WAVEFORMATEX* mix = nullptr;
            const auto w = id.toWideCharPointer();
            if (SUCCEEDED (policy->GetDeviceFormat (w, FALSE, (void**) &current)) && current != nullptr
                && (int) current->nSamplesPerSec != sampleRate)
            {
                const auto before = (int) current->nSamplesPerSec;
                auto retime = [sampleRate] (const WAVEFORMATEX* src, std::vector<BYTE>& out)
                {
                    const size_t size = sizeof (WAVEFORMATEX) + (src->wFormatTag == WAVE_FORMAT_EXTENSIBLE ? src->cbSize : 0);
                    out.assign ((const BYTE*) src, (const BYTE*) src + size);
                    auto* f = reinterpret_cast<WAVEFORMATEX*> (out.data());
                    f->nSamplesPerSec = (DWORD) sampleRate;
                    f->nAvgBytesPerSec = (DWORD) sampleRate * f->nBlockAlign;
                };
                std::vector<BYTE> newDevice, newMix;
                retime (current, newDevice);
                if (SUCCEEDED (policy->GetMixFormat (w, (void**) &mix)) && mix != nullptr)
                    retime (mix, newMix);
                else
                    newMix = newDevice;

                const HRESULT hr = policy->SetDeviceFormat (w, newDevice.data(), newMix.data());
                const auto text = name + " : " + juce::String (before / 1000.0, 1) + " -> " + juce::String (sampleRate / 1000.0, 1) + " kHz";
                if (SUCCEEDED (hr)) report.changed.add (text);
                else                report.failed.add (text + " (code 0x" + juce::String::toHexString ((int) hr).toUpperCase() + ")");
            }
            if (current != nullptr) CoTaskMemFree (current);
            if (mix != nullptr)     CoTaskMemFree (mix);
        }

        // 2) volume Windows à 100 % et non coupé
        if (matches (name, volumeFilters))
        {
            ComPtr<IAudioEndpointVolume> volume;
            if (SUCCEEDED (device->Activate (__uuidof (IAudioEndpointVolume), CLSCTX_ALL, nullptr, (void**) volume.put())))
            {
                float level = 1.0f;
                BOOL muted = FALSE;
                volume->GetMasterVolumeLevelScalar (&level);
                volume->GetMute (&muted);
                if (level < 0.999f || muted)
                {
                    volume->SetMasterVolumeLevelScalar (1.0f, nullptr);
                    volume->SetMute (FALSE, nullptr);
                    report.changed.add (name + juce::String (juce::CharPointer_UTF8 (" : volume Windows ")) + juce::String (juce::roundToInt (level * 100.0f))
                                        + juce::String (juce::CharPointer_UTF8 (" % -> 100 %")) + (muted ? juce::String (juce::CharPointer_UTF8 (", son r\xc3\xa9tabli")) : juce::String()));
                }
            }
        }
    }
    return report;
}


juce::Array<juce::uint32> AppRouting::rootProcesses (const juce::Array<juce::uint32>& pids)
{
    struct Proc { DWORD parent; juce::String exe; };
    std::map<DWORD, Proc> procs;
    if (HANDLE snap = CreateToolhelp32Snapshot (TH32CS_SNAPPROCESS, 0); snap != INVALID_HANDLE_VALUE)
    {
        PROCESSENTRY32W e {};
        e.dwSize = sizeof (e);
        for (BOOL ok = Process32FirstW (snap, &e); ok; ok = Process32NextW (snap, &e))
            procs[e.th32ProcessID] = { e.th32ParentProcessID, juce::String (e.szExeFile) };
        CloseHandle (snap);
    }

    juce::Array<juce::uint32> roots;
    for (auto pid : pids)
    {
        DWORD cur = (DWORD) pid;
        for (int depth = 0; depth < 32; ++depth)   // garde-fou : un PID parent peut avoir été réutilisé
        {
            const auto it = procs.find (cur);
            if (it == procs.end()) break;
            const auto parent = procs.find (it->second.parent);
            if (parent == procs.end() || parent->first == cur || ! parent->second.exe.equalsIgnoreCase (it->second.exe))
                break;
            cur = parent->first;
        }
        roots.add ((juce::uint32) cur);
    }
    return roots;
}


//==============================================================================
namespace
{
    juce::String propString (IPropertyStore* props, const PROPERTYKEY& key)
    {
        PROPVARIANT pv;
        PropVariantInit (&pv);
        juce::String v;
        if (SUCCEEDED (props->GetValue (key, &pv)) && pv.vt == VT_LPWSTR && pv.pwszVal != nullptr)
            v = juce::String (pv.pwszVal);
        PropVariantClear (&pv);
        return v;
    }

    // PKEY_Device_FriendlyName, PKEY_Device_DeviceDesc (nom de l'endpoint), PKEY_DeviceInterface_FriendlyName (pilote)
    const PROPERTYKEY keyFriendly { { 0xa45c254e, 0xdf1c, 0x4efd, { 0x80, 0x20, 0x67, 0xd1, 0x46, 0xa8, 0x50, 0xe0 } }, 14 };
    const PROPERTYKEY keyDesc     { { 0xa45c254e, 0xdf1c, 0x4efd, { 0x80, 0x20, 0x67, 0xd1, 0x46, 0xa8, 0x50, 0xe0 } }, 2 };
    const PROPERTYKEY keyIface    { { 0xb3f8fa53, 0x0004, 0x438e, { 0x90, 0x03, 0x51, 0xa4, 0x6e, 0x13, 0x9b, 0xfc } }, 6 };
    // Référence du filtre KS et de sa broche ({233164c8-…},1, « {2}.\\?\root#media#0000#{…}\…/0001… ») :
    // propre à chaque VAIO et stable, même quand le nom a disparu.
    const PROPERTYKEY keyKsPin    { { 0x233164c8, 0x1b2c, 0x4c7d, { 0xbc, 0x68, 0xb6, 0x71, 0x68, 0x7a, 0x25, 0x67 } }, 1 };
}

juce::Array<AppRouting::VaioEndpoint> AppRouting::listVaioEndpoints (bool render)
{
    struct ComScope { bool owned = SUCCEEDED (CoInitializeEx (nullptr, COINIT_APARTMENTTHREADED)); ~ComScope() { if (owned) CoUninitialize(); } } com;
    juce::Array<VaioEndpoint> list;

    // noms « à la JUCE » (doublons numérotés), dans le même ordre que la liste de Diligence
    juce::StringPairArray juceNames;
    if (render)
        juceNames = listRenderIds();

    ComPtr<IMMDeviceEnumerator> enumerator;
    ComPtr<IMMDeviceCollection> devices;
    if (FAILED (CoCreateInstance (__uuidof (MMDeviceEnumerator), nullptr, CLSCTX_ALL, __uuidof (IMMDeviceEnumerator), (void**) enumerator.put()))
        || FAILED (enumerator->EnumAudioEndpoints (render ? eRender : eCapture, DEVICE_STATE_ACTIVE, devices.put())))
        return list;

    UINT count = 0;
    devices->GetCount (&count);
    for (UINT d = 0; d < count; ++d)
    {
        ComPtr<IMMDevice> device;
        ComPtr<IPropertyStore> props;
        LPWSTR id = nullptr;
        if (FAILED (devices->Item (d, device.put())) || FAILED (device->GetId (&id)))
            continue;
        const juce::String sid (id);
        CoTaskMemFree (id);
        if (FAILED (device->OpenPropertyStore (STGM_READ, props.put())))
            continue;
        VaioEndpoint e;
        e.id = sid;
        e.friendlyName = propString (props.p, keyFriendly);
        const auto iface = propString (props.p, keyIface);
        const auto prefix = juce::String (render ? "VBMatrix In " : "VBMatrix Out ");
        if (! (iface.containsIgnoreCase ("Matrix VAIO") || e.friendlyName.containsIgnoreCase ("Matrix VAIO") || e.friendlyName.startsWithIgnoreCase (prefix)))
            continue;
        e.key = propString (props.p, keyKsPin);
        if (e.friendlyName.startsWithIgnoreCase (prefix))
            e.number = e.friendlyName.substring (prefix.length()).getIntValue();
        e.name = juceNames.containsKey (sid) ? juceNames[sid] : e.friendlyName;
        list.add (e);
    }
    return list;
}

juce::String AppRouting::renameEndpoint (const juce::String& endpointId, const juce::String& newDescription)
{
    struct ComScope { bool owned = SUCCEEDED (CoInitializeEx (nullptr, COINIT_APARTMENTTHREADED)); ~ComScope() { if (owned) CoUninitialize(); } } com;
    ComPtr<IMMDeviceEnumerator> enumerator;
    ComPtr<IMMDevice> device;
    ComPtr<IPropertyStore> props;
    HRESULT hr = CoCreateInstance (__uuidof (MMDeviceEnumerator), nullptr, CLSCTX_ALL, __uuidof (IMMDeviceEnumerator), (void**) enumerator.put());
    if (SUCCEEDED (hr)) hr = enumerator->GetDevice (endpointId.toWideCharPointer(), device.put());
    if (SUCCEEDED (hr)) hr = device->OpenPropertyStore (STGM_READWRITE, props.put());
    if (SUCCEEDED (hr))
    {
        PROPVARIANT pv;
        PropVariantInit (&pv);
        const auto w = newDescription.toWideCharPointer();
        const size_t bytes = (wcslen (w) + 1) * sizeof (wchar_t);
        pv.vt = VT_LPWSTR;
        pv.pwszVal = (LPWSTR) CoTaskMemAlloc (bytes);
        memcpy (pv.pwszVal, w, bytes);
        hr = props->SetValue (keyDesc, pv);
        if (SUCCEEDED (hr)) hr = props->Commit();
        PropVariantClear (&pv);
    }
    return SUCCEEDED (hr) ? juce::String() : hrText ("Renommage refusé par Windows", hr);
}

bool AppRouting::isElevated()
{
    HANDLE token = nullptr;
    if (! OpenProcessToken (GetCurrentProcess(), TOKEN_QUERY, &token))
        return false;
    TOKEN_ELEVATION el {};
    DWORD size = 0;
    const bool ok = GetTokenInformation (token, TokenElevation, &el, sizeof (el), &size) && el.TokenIsElevated != 0;
    CloseHandle (token);
    return ok;
}

juce::String AppRouting::renameEndpointsElevated (const juce::StringArray& idEqualsName)
{
    const auto exe = juce::File::getSpecialLocation (juce::File::currentExecutableFile);
    const auto args = "--rename-endpoints \"" + idEqualsName.joinIntoString ("|").replace ("\"", "") + "\"";
    SHELLEXECUTEINFOW sei {};
    sei.cbSize = sizeof (sei);
    sei.fMask = SEE_MASK_NOCLOSEPROCESS;
    sei.lpVerb = L"runas";
    const auto wexe = exe.getFullPathName().toWideCharPointer();
    const auto wargs = args.toWideCharPointer();
    sei.lpFile = wexe;
    sei.lpParameters = wargs;
    sei.nShow = SW_HIDE;
    if (! ShellExecuteExW (&sei))
        return GetLastError() == ERROR_CANCELLED ? juce::String (juce::CharPointer_UTF8 ("refus\xc3\xa9 \xc3\xa0 la demande d'autorisation de Windows"))
                                                 : juce::String ("ShellExecuteEx ") + juce::String ((int) GetLastError());
    if (sei.hProcess != nullptr)
    {
        WaitForSingleObject (sei.hProcess, 20000);
        DWORD code = 1;
        GetExitCodeProcess (sei.hProcess, &code);
        CloseHandle (sei.hProcess);
        if (code != 0)
            return juce::String (juce::CharPointer_UTF8 ("le renommage a \xc3\xa9" "chou\xc3\xa9 (code ")) + juce::String ((int) code) + ")";
    }
    return {};
}

} // namespace diligence
