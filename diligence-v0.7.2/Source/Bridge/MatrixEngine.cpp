// Moteur VB-Matrix lancé et piloté par Diligence.
// Commandes : manuel VB-Matrix (VBAN-TEXT, port UDP 6980, flux « Command1 ») — « Point(VAIO1.IN[1], VAIO1.OUT[1]).dBGain = 0.0; ».

#include "MatrixEngine.h"
#include "../Core/Text.h"
#include <juce_events/juce_events.h>
#include <functional>
#include <atomic>
#include <thread>

#if JUCE_WINDOWS
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #include <windows.h>
 #include <tlhelp32.h>
#endif

namespace diligence
{
namespace MatrixEngine
{

namespace
{
    std::atomic<bool> owned { false };          // lancé par Diligence
    std::atomic<unsigned long> ownedPid { 0 };
    juce::String lastError;

   #if JUCE_WINDOWS
    bool isMatrixProcessName (const juce::String& exe)
    {
        return exe.startsWithIgnoreCase ("vbaudiomatrix") && exe.endsWithIgnoreCase (".exe");
    }

    std::vector<DWORD> findMatrixProcesses()
    {
        std::vector<DWORD> pids;
        HANDLE snap = CreateToolhelp32Snapshot (TH32CS_SNAPPROCESS, 0);
        if (snap == INVALID_HANDLE_VALUE)
            return pids;
        PROCESSENTRY32W pe {};
        pe.dwSize = sizeof (pe);
        for (BOOL ok = Process32FirstW (snap, &pe); ok; ok = Process32NextW (snap, &pe))
            if (isMatrixProcessName (juce::String (pe.szExeFile)))
                pids.push_back (pe.th32ProcessID);
        CloseHandle (snap);
        return pids;
    }

    struct WindowSearch { DWORD pid; std::vector<HWND> found; };

    std::vector<HWND> topWindowsOf (DWORD pid)
    {
        WindowSearch ws { pid, {} };
        EnumWindows ([] (HWND h, LPARAM lp) -> BOOL
                     {
                         auto& s = *reinterpret_cast<WindowSearch*> (lp);
                         DWORD p = 0;
                         GetWindowThreadProcessId (h, &p);
                         if (p == s.pid && GetWindow (h, GW_OWNER) == nullptr)
                             s.found.push_back (h);
                         return TRUE;
                     }, reinterpret_cast<LPARAM> (&ws));
        return ws.found;
    }
   #endif
}

juce::File findExecutable()
{
   #if JUCE_WINDOWS
    juce::Array<juce::File> dirs;
    for (auto base : { juce::File::globalApplicationsDirectoryX86, juce::File::globalApplicationsDirectory })
    {
        const auto root = juce::File::getSpecialLocation (base).getChildFile ("VB");
        dirs.addIfNotAlreadyThere (root.getChildFile ("VBAudioMatrix"));
        dirs.addIfNotAlreadyThere (root.getChildFile ("Matrix"));
    }

    juce::File best;
    for (auto& d : dirs)
        for (auto& f : d.findChildFiles (juce::File::findFiles, false, "*.exe"))
            if (isMatrixProcessName (f.getFileName()) && ! f.getFileName().containsIgnoreCase ("setup"))
            {
                // version 64 bits de préférence (vbaudiomatrix_x64.exe), sinon la première trouvée
                if (best == juce::File() || f.getFileName().containsIgnoreCase ("x64"))
                    best = f;
            }
    return best;
   #else
    return {};
   #endif
}

bool isInstalled()   { return findExecutable().existsAsFile(); }

bool isRunning()
{
   #if JUCE_WINDOWS
    return ! findMatrixProcesses().empty();
   #else
    return false;
   #endif
}

bool sendCommand (const juce::String& text)
{
    // Paquet VBAN : en-tête de 28 octets puis le texte UTF-8.
    const auto utf8 = text.toUTF8();
    const auto len = (size_t) text.getNumBytesAsUTF8();
    juce::HeapBlock<juce::uint8> packet (28 + len, true);
    packet[0] = 'V'; packet[1] = 'B'; packet[2] = 'A'; packet[3] = 'N';
    packet[4] = 0x40;    // sous-protocole TEXT, débit indicatif 0
    packet[5] = 0;
    packet[6] = 0;
    packet[7] = 0x10;    // texte UTF-8
    const char stream[] = "Command1";
    std::memcpy (packet + 8, stream, sizeof (stream) - 1);   // nom du flux sur 16 octets (reste à zéro)
    static std::atomic<juce::uint32> frame { 0 };
    const auto n = frame.fetch_add (1);
    packet[24] = (juce::uint8) (n & 0xff);
    packet[25] = (juce::uint8) ((n >> 8) & 0xff);
    packet[26] = (juce::uint8) ((n >> 16) & 0xff);
    packet[27] = (juce::uint8) ((n >> 24) & 0xff);
    std::memcpy (packet + 28, utf8.getAddress(), len);

    juce::DatagramSocket socket;
    return socket.write ("127.0.0.1", 6980, packet, (int) (28 + len)) == (int) (28 + len);
}

namespace { std::function<juce::StringArray()> patchProvider; }

void setPatchProvider (std::function<juce::StringArray()> p)   { patchProvider = std::move (p); }

void sendPatch()
{
    if (patchProvider == nullptr)
        return;
    for (auto& cmd : patchProvider())   // un paquet VBAN-TEXT par commande (bien sous les 1 400 octets)
        sendCommand (cmd);
}

#if JUCE_WINDOWS
namespace
{
    // la liste de commandes vient de l'état de Diligence : on la lit sur le fil message
    void sendPatchOnMessageThread()
    {
        juce::MessageManager::callAsync ([] { sendPatch(); });
    }
}
#endif

juce::String start (bool patch)
{
   #if JUCE_WINDOWS
    lastError.clear();
    if (! isRunning())
    {
        const auto exe = findExecutable();
        if (! exe.existsAsFile())
        {
            lastError = fr ("VB-Matrix n'est pas installé (dossier VB\\VBAudioMatrix introuvable dans Program Files).");
            return lastError;
        }

        STARTUPINFOW si {};
        si.cb = sizeof (si);
        si.dwFlags = STARTF_USESHOWWINDOW;
        si.wShowWindow = SW_HIDE;
        PROCESS_INFORMATION pi {};
        auto cmdLine = ("\"" + exe.getFullPathName() + "\"").toWideCharPointer();
        std::wstring buffer (cmdLine);
        if (! CreateProcessW (nullptr, buffer.data(), nullptr, nullptr, FALSE, 0, nullptr,
                              exe.getParentDirectory().getFullPathName().toWideCharPointer(), &si, &pi))
        {
            lastError = fr ("Impossible de lancer VB-Matrix (erreur Windows ") + juce::String ((int) GetLastError()) + ").";
            return lastError;
        }
        CloseHandle (pi.hThread);
        CloseHandle (pi.hProcess);
        ownedPid = pi.dwProcessId;
        owned = true;
    }

    // En arrière-plan : cacher la fenêtre dès qu'elle apparaît, puis envoyer le patch quand le moteur écoute.
    const DWORD pid = owned ? (DWORD) ownedPid.load() : 0;
    std::thread ([pid, patch]
    {
        for (int i = 0; i < 40; ++i)   // 8 s
        {
            if (pid != 0)
                for (auto h : topWindowsOf (pid))
                    if (IsWindowVisible (h))
                        ShowWindow (h, SW_HIDE);
            juce::Thread::sleep (200);
            if (patch && (i == 10 || i == 25 || i == 39))   // 2 s, 5 s, 8 s : le moteur met un peu de temps à démarrer
                sendPatchOnMessageThread();
        }
    }).detach();
    return {};
   #else
    juce::ignoreUnused (patch);
    return {};
   #endif
}

void stopIfOwned()
{
   #if JUCE_WINDOWS
    if (! owned.exchange (false))
        return;
    const auto pid = (DWORD) ownedPid.load();
    for (auto h : topWindowsOf (pid))
        PostMessageW (h, WM_CLOSE, 0, 0);

    if (HANDLE p = OpenProcess (SYNCHRONIZE | PROCESS_TERMINATE, FALSE, pid))
    {
        // VB-Matrix enregistre sa configuration en continu : s'il ne se ferme pas seul, on l'arrête.
        if (WaitForSingleObject (p, 3000) == WAIT_TIMEOUT)
            TerminateProcess (p, 0);
        CloseHandle (p);
    }
   #endif
}

juce::String describe()
{
   #if JUCE_WINDOWS
    if (lastError.isNotEmpty())   return lastError;
    if (! isInstalled())          return fr ("VB-Matrix non installé");
    if (! isRunning())            return fr ("VB-Matrix arrêté : les sorties VBMatrix sont muettes");
    return owned ? fr ("VB-Matrix lancé par Diligence (caché)") : fr ("VB-Matrix déjà ouvert");
   #else
    return fr ("VB-Matrix : Windows uniquement");
   #endif
}

} // namespace MatrixEngine
} // namespace diligence
