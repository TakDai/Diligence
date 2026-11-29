// Capture audio par processus (WASAPI process loopback) — Windows 10 build 19041+.
// Référence : exemple Microsoft "ApplicationLoopback" (Windows-classic-samples).

#include "AppCapture.h"

#ifndef NOMINMAX
 #define NOMINMAX
#endif
#include <windows.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <audiopolicy.h>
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

//==============================================================================
struct AppCapture::Impl
{
    explicit Impl (ClockBridge& b) : bridge (b) {}
    ~Impl() { stop(); }

    bool start (DWORD pid, double sampleRate, bool exclude = false)
    {
        stop();
        shouldRun = true;
        startedOk = false;
        error.clear();

        HANDLE ready = CreateEventW (nullptr, TRUE, FALSE, nullptr);
        worker = std::thread ([this, pid, sampleRate, ready, exclude] { run (pid, sampleRate, ready, exclude); });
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

    void run (DWORD pid, double sampleRate, HANDLE ready, bool exclude)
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
            HRESULT hr = ActivateAudioInterfaceAsync (VIRTUAL_AUDIO_DEVICE_PROCESS_LOOPBACK, __uuidof (IAudioClient),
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

            startedOk = SUCCEEDED (hr) && capture;
            running = startedOk.load();
            SetEvent (ready);

            // 3) Boucle de capture
            std::vector<float> left (8192), right (8192);
            while (shouldRun && running)
            {
                WaitForSingleObject (packetEvent, 100);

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
                        for (int i = 0; i < n; ++i)
                        {
                            left[(size_t) i]  = src[i * 2];
                            right[(size_t) i] = src[i * 2 + 1];
                        }
                    }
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

void AppCapture::stop()
{
    impl->stop();
    pid = 0;
    appName.clear();
}

bool AppCapture::isRunning() const          { return impl->running.load(); }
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

    /** id MMDevice (« {0.0.0.00000000}.{guid} ») <-> nom Windows, pour les sorties actives. */
    juce::StringPairArray listRenderIds()
    {
        juce::StringPairArray idToName;
        ComPtr<IMMDeviceEnumerator> enumerator;
        ComPtr<IMMDeviceCollection> devices;
        if (FAILED (CoCreateInstance (__uuidof (MMDeviceEnumerator), nullptr, CLSCTX_ALL, __uuidof (IMMDeviceEnumerator), (void**) enumerator.put()))
            || FAILED (enumerator->EnumAudioEndpoints (eRender, DEVICE_STATE_ACTIVE, devices.put())))
            return idToName;

        UINT count = 0;
        devices->GetCount (&count);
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
            idToName.set (juce::String (id), name);
            CoTaskMemFree (id);
        }
        return idToName;
    }
}

bool AppRouting::isSupported()
{
    return PolicyConfig::get().factory != nullptr;
}

juce::Array<AudioSessionInfo> AppRouting::listSessions()
{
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
                                          : "Windows a refusé le changement (code 0x" + juce::String::toHexString ((int) (FAILED (a) ? a : b)) + ")";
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

} // namespace diligence
