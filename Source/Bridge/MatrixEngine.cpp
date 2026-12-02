// Moteur VB-Matrix lancé et piloté par Diligence.
// Commandes : manuel VB-Matrix (VBAN-TEXT, port UDP 6980, flux « Command1 ») — « Point(VAIO1.IN[1], VAIO1.OUT[1]).dBGain = 0.0; ».

#include "MatrixEngine.h"
#include "MatrixModel.h"
#include "../Core/Text.h"
#include "../Core/Activity.h"
#include <juce_events/juce_events.h>
#include <functional>
#include <atomic>
#include <cstring>
#include <utility>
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
    std::atomic<juce::uint32> runningCheckedAt { 0 };   // isRunning() : relu au plus une fois par seconde
    std::atomic<bool> runningCached { false };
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
    // l'installation ne change pas en cours de route : on ne parcourt les dossiers qu'une fois
    static const juce::File cached = []
    {
    juce::Array<juce::File> dirs;
    for (auto base : { juce::File::globalApplicationsDirectoryX86, juce::File::globalApplicationsDirectory })
    {
        const auto root = juce::File::getSpecialLocation (base).getChildFile ("VB");
        dirs.addIfNotAlreadyThere (root.getChildFile ("VBAudioMatrix"));
        dirs.addIfNotAlreadyThere (root.getChildFile ("Matrix"));
    }

    // Coconut (VBAudioMatrixCoconut_x64.exe, 8 VAIO) avant la version standard, et 64 bits de préférence
    juce::File best;
    int bestScore = -1;
    for (auto& d : dirs)
        for (auto& f : d.findChildFiles (juce::File::findFiles, false, "*.exe"))
        {
            const auto n = f.getFileName();
            if (! isMatrixProcessName (n) || n.containsIgnoreCase ("setup"))
                continue;
            const int score = (n.containsIgnoreCase ("coconut") ? 4 : 0) + (n.containsIgnoreCase ("x64") ? 2 : 0);
            if (score > bestScore) { best = f; bestScore = score; }
        }
    return best;
    }();
    return cached;
   #else
    return {};
   #endif
}

bool isInstalled()   { return findExecutable().existsAsFile(); }

bool isRunning()
{
   #if JUCE_WINDOWS
    // appelé depuis l'interface : la liste des processus n'est relue qu'une fois par seconde
    const auto now = juce::Time::getMillisecondCounter();
    if (runningCheckedAt.load() == 0 || now - runningCheckedAt.load() > 1000)
    {
        runningCached = ! findMatrixProcesses().empty();
        runningCheckedAt = now;
    }
    return runningCached.load();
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
    const auto cmds = patchProvider();
    int ok = 0, chars = 0;
    for (auto& cmd : cmds)   // un paquet VBAN-TEXT par commande (bien sous les 1 400 octets)
    {
        ok += sendCommand (cmd) ? 1 : 0;
        chars += cmd.length();
    }
    juce::Logger::writeToLog (fr ("VB-Matrix : grille envoyée en VBAN-TEXT (") + juce::String (ok) + "/" + juce::String (cmds.size())
                              + " paquets, " + juce::String (chars) + fr (" caractères, 127.0.0.1:6980)"));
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

#if JUCE_WINDOWS
namespace
{
    void closeAllMatrix()
    {
        for (auto pid : findMatrixProcesses())
        {
            for (auto h : topWindowsOf (pid))
                PostMessageW (h, WM_CLOSE, 0, 0);
            if (HANDLE p = OpenProcess (SYNCHRONIZE | PROCESS_TERMINATE, FALSE, pid))
            {
                if (WaitForSingleObject (p, 4000) == WAIT_TIMEOUT)
                    TerminateProcess (p, 0);
                CloseHandle (p);
            }
        }
    }
}
#endif

juce::File configFile()
{
    // VBAudioMatrixCoconut_x64.exe → %APPDATA%\VBAudioMatrixCoconut_Default.xml, et lui seul
    // (les autres .xml du dossier peuvent être des sauvegardes de l'utilisateur : on n'y touche pas).
    const auto exe = findExecutable();
    if (! exe.existsAsFile())
        return {};
    auto base = exe.getFileNameWithoutExtension();
    for (auto suffix : { "_x64", "_X64", "64" })
        if (base.endsWith (suffix)) { base = base.dropLastCharacters ((int) std::strlen (suffix)); break; }
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile (base + "_Default.xml");
}

namespace
{
    juce::String setAttribute (juce::String tag, const juce::String& name, const juce::String& value)
    {
        // name='x' ou name="x" ; ajouté avant la fin de la balise s'il manque
        for (auto quote : { juce::String ("'"), juce::String ("\"") })
        {
            const auto key = " " + name + "=" + quote;
            const int s = tag.indexOfIgnoreCase (key);
            if (s >= 0)
            {
                const int vs = s + key.length();
                const int ve = tag.indexOf (vs, quote);
                if (ve >= 0)
                    return tag.substring (0, vs) + value + tag.substring (ve);
            }
        }
        const int end = tag.endsWith ("/>") ? tag.length() - 2 : tag.length() - 1;
        return tag.substring (0, end) + " " + name + "='" + value + "'" + tag.substring (end);
    }

    juce::String getAttribute (const juce::String& tag, const juce::String& name)
    {
        for (auto quote : { juce::String ("'"), juce::String ("\"") })
        {
            const auto key = " " + name + "=" + quote;
            const int s = tag.indexOfIgnoreCase (key);
            if (s >= 0)
                return tag.substring (s + key.length(), tag.indexOf (s + key.length(), quote));
        }
        return {};
    }

    /** Applique `fix` à chaque balise ouvrante <name …> ; fix renvoie la balise modifiée, ou vide pour supprimer l'élément entier. */
    juce::String editTags (juce::String text, const juce::String& name, const std::function<juce::String (const juce::String&)>& fix)
    {
        int pos = 0;
        while ((pos = text.indexOfIgnoreCase (pos, "<" + name)) >= 0)
        {
            const int after = pos + 1 + name.length();
            if (after < text.length() && ! juce::CharacterFunctions::isWhitespace (text[after]) && text[after] != '>' && text[after] != '/')
            {
                pos = after;   // autre balise qui commence pareil (<AMDeviceX…)
                continue;
            }
            const int end = text.indexOf (pos, ">");
            if (end < 0) break;
            const auto tag = text.substring (pos, end + 1);
            const auto fixed = fix (tag);
            if (fixed.isEmpty())
            {
                int stop = end + 1;
                if (! tag.endsWith ("/>"))
                {
                    const int close = text.indexOfIgnoreCase (end, "</" + name + ">");
                    if (close >= 0) stop = close + name.length() + 3;
                }
                // la ligne entière (indentation et retour à la ligne compris)
                int lineStart = pos;
                while (lineStart > 0 && (text[lineStart - 1] == ' ' || text[lineStart - 1] == '\t')) --lineStart;
                while (stop < text.length() && (text[stop] == '\r' || text[stop] == '\n')) ++stop;
                text = text.substring (0, lineStart) + text.substring (stop);
                pos = lineStart;
            }
            else
            {
                text = text.substring (0, pos) + fixed + text.substring (end + 1);
                pos += fixed.length();
            }
        }
        return text;
    }
}

namespace
{
    std::atomic<int> clockRate { 0 };
    juce::CriticalSection masterLock;
    juce::String clockMasterName;
    juce::String clockMaster()   { const juce::ScopedLock sl (masterLock); return clockMasterName; }

    /** Texte de la première balise <name …>texte</name> (vide si balise auto-fermante ou absente). */
    juce::String elementText (const juce::String& text, const juce::String& name)
    {
        const int pos = text.indexOfIgnoreCase ("<" + name);
        if (pos < 0) return {};
        const int end = text.indexOf (pos, ">");
        if (end < 0 || text[end - 1] == '/') return {};
        const int close = text.indexOfIgnoreCase (end, "</" + name + ">");
        return close < 0 ? juce::String() : text.substring (end + 1, close).trim();
    }

    /** Remplace le texte de la première balise <name …>…</name> (une balise auto-fermante est ouverte). */
    juce::String setElementText (const juce::String& text, const juce::String& name, const juce::String& value)
    {
        const int pos = text.indexOfIgnoreCase ("<" + name);
        if (pos < 0) return text;
        const int end = text.indexOf (pos, ">");
        if (end < 0) return text;
        if (text[end - 1] == '/')
            return text.substring (0, end - 1).trimEnd() + ">" + value + "</" + name + ">" + text.substring (end + 1);
        const int close = text.indexOfIgnoreCase (end, "</" + name + ">");
        if (close < 0) return text;
        return text.substring (0, end + 1) + value + text.substring (close);
    }
}

juce::String fixConfigForDiligence (const juce::String& original)
{
    auto text = original;

    // 1) Entrée de commandes VBAN-TEXT (Command1) active sur 127.0.0.1 : sinon la grille de Diligence est ignorée
    bool firstCommand = true;
    text = editTags (text, "VBANCommandIn", [&] (const juce::String& tag)
    {
        if (! std::exchange (firstCommand, false))
            return tag;
        auto t = tag;
        if (getAttribute (t, "status") != "1")        t = setAttribute (t, "status", "1");
        if (getAttribute (t, "ip").isEmpty())         t = setAttribute (t, "ip", "127.0.0.1");
        if (getAttribute (t, "port") != "6980")       t = setAttribute (t, "port", "6980");
        if (getAttribute (t, "name").isEmpty())       t = setAttribute (t, "name", "Command1");
        return t;
    });

    // 1b) Activer VBAN globalement dans VB-Matrix si un noeud de config globale existe et est éteint
    for (auto* vbanTag : { "VBANConfiguration", "VBAN" })
        text = editTags (text, vbanTag, [] (const juce::String& tag)
        {
            auto t = tag;
            if (getAttribute (t, "status") == "0") t = setAttribute (t, "status", "1");
            if (getAttribute (t, "enable") == "0") t = setAttribute (t, "enable", "1");
            return t;
        });

    // 2) L'interface audio physique (ASIO de la TASCAM…) appartient à Diligence : VB-Matrix ne doit pas la charger,
    //    sinon les deux se disputent le pilote ASIO et plus rien ne sort. VB-Matrix reste un simple pont (VAIO, VASIO).
    int removedRate = 0;
    {
        // fréquence du maître retiré (son texte), reprise par l'horloge interne
        int pos = 0;
        while ((pos = text.indexOfIgnoreCase (pos, "<AMDevice ")) >= 0)
        {
            const int end = text.indexOf (pos, ">");
            if (end < 0) break;
            if (getAttribute (text.substring (pos, end + 1), "master") == "1" && removedRate <= 0)
                removedRate = text.substring (end + 1, text.indexOf (end, "<")).trim().getIntValue();
            pos = end;
        }
    }
    text = editTags (text, "AMDevice", [&] (const juce::String& tag)
    {
        const auto name = getAttribute (tag, "name");
        const bool isVirtual = name.containsIgnoreCase ("VB-Audio") || name.containsIgnoreCase ("Virtual")
                            || name.containsIgnoreCase ("VASIO") || name.containsIgnoreCase ("Voicemeeter");
        if (isVirtual)
            return tag;
        // le maître Windows (WDM) choisi par Diligence est gardé ; tout autre périphérique physique est retiré
        const auto master = clockMaster();
        if (master.isNotEmpty() && name == master && getAttribute (tag, "type") == "4")
            return setAttribute (tag, "master", "1");
        return juce::String();
    });

    // 2b) Horloge : le moteur de VB-Matrix ne fait rien transiter sans vrai périphérique maître (constaté sur le PC
    //     de Tom : avec la seule horloge interne, aucun VBMatrix Out ne reçoit de son). Diligence lui donne la sortie
    //     Windows (WDM, mode partagé) d'un vrai périphérique ; l'ASIO reste à Diligence.
    if (const auto master = clockMaster(); master.isNotEmpty())
    {
        bool present = false;
        editTags (text, "AMDevice", [&] (const juce::String& tag) { present = present || getAttribute (tag, "name") == master; return tag; });
        if (! present)
        {
            const auto xmlName = master.replace ("&", "&amp;").replace ("\"", "&quot;").replace ("<", "&lt;");
            const auto tag = "<AMDevice uniq='WIN1.OUT' master='1' type='4' color='0' name=\"" + xmlName
                           + "\" ODelayOn='0' ODelayMs='0.00' OResetResync='0' ></AMDevice>\n";
            int at = text.indexOfIgnoreCase ("<CLOCKSlot");
            if (at < 0) at = text.lastIndexOf ("</");
            while (at > 0 && (text[at - 1] == ' ' || text[at - 1] == '\t')) --at;
            if (at >= 0)
                text = text.substring (0, at) + tag + text.substring (at);
        }
        text = editTags (text, "CLOCKSlot", [] (const juce::String& tag) { return setAttribute (tag, "master", "0"); });
        int rate = clockRate.load();
        if (rate <= 0) rate = removedRate > 0 ? removedRate : 48000;
        // texte du maître = fréquence du moteur
        int pos = 0;
        while ((pos = text.indexOfIgnoreCase (pos, "<AMDevice ")) >= 0)
        {
            const int end = text.indexOf (pos, ">");
            const int close = text.indexOfIgnoreCase (end, "</AMDevice>");
            if (end < 0 || close < 0) break;
            if (getAttribute (text.substring (pos, end + 1), "master") == "1")
                text = text.substring (0, end + 1) + juce::String (rate) + text.substring (close);
            pos = end;
        }
        return text;
    }

    // 3) …et c'est son horloge interne qui devient maître (si plus rien d'autre ne l'est). Le texte de l'élément
    //    maître donne la fréquence du moteur (<AMDevice …>44100</AMDevice>) : une horloge interne sans texte ne
    //    cadence rien, et plus aucun son ne passe. On y met la fréquence de Diligence.
    bool otherMaster = false;
    editTags (text, "AMDevice", [&] (const juce::String& tag) { otherMaster = otherMaster || getAttribute (tag, "master") == "1"; return tag; });
    if (! otherMaster && text.containsIgnoreCase ("<CLOCKSlot"))
    {
        text = editTags (text, "CLOCKSlot", [] (const juce::String& tag) { return setAttribute (tag, "master", "1"); });
        int rate = clockRate.load();
        if (rate <= 0) rate = elementText (text, "CLOCKSlot").getIntValue();
        if (rate <= 0) rate = removedRate;
        if (rate <= 0) rate = 48000;
        text = setElementText (text, "CLOCKSlot", juce::String (rate));
    }

    return text;
}

void setClockRate (int sampleRate)   { clockRate = sampleRate; }
void setClockMaster (const juce::String& wdmOutputName)   { const juce::ScopedLock sl (masterLock); clockMasterName = wdmOutputName; }

bool configNeedsFix()
{
    const auto cfg = configFile();
    if (! cfg.existsAsFile())
        return false;
    const auto text = cfg.loadFileAsString();
    return fixConfigForDiligence (text) != text;
}

void closeForRestart()
{
    Activity::Scope act ("fermeture de VB-Matrix pour corriger sa config");
   #if JUCE_WINDOWS
    stopIfOwned();
    closeAllMatrix();
    runningCheckedAt = 0;
   #endif
}

juce::String withPatch (const juce::String& original, const MatrixModel& model)
{
    auto text = editTags (original, "Point", [] (const juce::String&) { return juce::String(); });

    for (auto* slotTag : { "VAIOSlot", "VASIOSlot", "VBANSlot", "VBANAUDIOIn", "VBANAUDIOOut" })
        text = editTags (text, slotTag, [&] (const juce::String& tag)
        {
            const auto* slot = model.findSlot (getAttribute (tag, "uniq"));
            return slot == nullptr ? tag : setAttribute (tag, "online", slot->online ? "1" : "0");
        });

    juce::String pts;
    for (auto& p : model.getPoints())
        pts << "  <Point slotin='" << p.slotIn << "' in='" << p.in << "' slotout='" << p.slotOut << "' out='" << p.out
            << "' dBGain='" << juce::String (p.dBGain, 2) << "' mute='0' phase='0'/>\n";

    const int close = text.lastIndexOf ("</");
    return close < 0 ? text : text.substring (0, close) + pts + text.substring (close);
}

namespace { std::function<juce::String (const juce::String&)> configEditor; }

void setConfigEditor (std::function<juce::String (const juce::String&)> editor)   { configEditor = std::move (editor); }

juce::String start (bool patch)
{
    Activity::Scope act ("lancement de VB-Matrix");
   #if JUCE_WINDOWS
    lastError.clear();
    runningCheckedAt = 0;

    // Diligence impose sa configuration (VBAN-TEXT, horloge, slots en ligne/hors ligne et grille) à VB-Matrix :
    // si le fichier XML diffère de l'état voulu par Diligence, on ferme VB-Matrix (même s'il tournait déjà),
    // on écrit la configuration complète, puis on le relance caché.
    const auto cfg = configFile();
    if (patch && cfg.existsAsFile())
    {
        const auto before = cfg.loadFileAsString();
        const auto fixedBefore = fixConfigForDiligence (before);
        const auto desired = configEditor ? configEditor (fixedBefore) : fixedBefore;
        if (desired != before)
        {
            if (isRunning())
                closeAllMatrix();
            runningCheckedAt = 0;
            const auto text = cfg.loadFileAsString();   // relue : VB-Matrix vient peut-être de l'écrire en fermant
            const auto backup = cfg.withFileExtension ("xml.avant-diligence");
            if (! backup.existsAsFile())
                cfg.copyFileTo (backup);
            const auto finalFixed = fixConfigForDiligence (text);
            const auto finalText = configEditor ? configEditor (finalFixed) : finalFixed;
            cfg.replaceWithText (finalText, false, false, nullptr);
            juce::Logger::writeToLog (fr ("VB-Matrix : configuration et grille de Diligence écrites dans ") + cfg.getFullPathName());
        }
    }

    if (! isRunning())
    {
        const auto exe = findExecutable();
        if (! exe.existsAsFile())
        {
            lastError = fr ("VB-Matrix n'est pas installé (dossier VB\\VBAudioMatrix introuvable dans Program Files).");
            juce::Logger::writeToLog (lastError);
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
            juce::Logger::writeToLog (lastError);
            return lastError;
        }
        CloseHandle (pi.hThread);
        CloseHandle (pi.hProcess);
        ownedPid = pi.dwProcessId;
        owned = true;
        runningCheckedAt = 0;
        juce::Logger::writeToLog (fr ("VB-Matrix : lancé caché par Diligence (") + exe.getFileName() + ", pid " + juce::String ((int) pi.dwProcessId) + ")");
    }
    else
    {
        juce::Logger::writeToLog (fr ("VB-Matrix : déjà ouvert, Diligence ne le fermera pas en quittant"));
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
    Activity::Scope act ("fermeture de VB-Matrix");
   #if JUCE_WINDOWS
    if (! owned.exchange (false))
        return;
    const auto pid = (DWORD) ownedPid.load();
    // Fermeture propre pour qu'il enregistre sa config : commande VBAN d'arrêt [hypothèse : comme Voicemeeter],
    // puis fin de session Windows et WM_CLOSE sur ses fenêtres (cachées comprises). Le kill n'est qu'un dernier recours.
    sendCommand ("Command.Shutdown = 1;");
    for (auto h : topWindowsOf (pid))
    {
        SendMessageTimeoutW (h, WM_QUERYENDSESSION, 0, ENDSESSION_CLOSEAPP, SMTO_ABORTIFHUNG, 1500, nullptr);
        SendMessageTimeoutW (h, WM_ENDSESSION, TRUE, ENDSESSION_CLOSEAPP, SMTO_ABORTIFHUNG, 1500, nullptr);
        PostMessageW (h, WM_CLOSE, 0, 0);
    }

    if (HANDLE p = OpenProcess (SYNCHRONIZE | PROCESS_TERMINATE, FALSE, pid))
    {
        const auto t0 = juce::Time::getMillisecondCounter();
        if (WaitForSingleObject (p, 6000) != WAIT_TIMEOUT)
            juce::Logger::writeToLog (fr ("VB-Matrix : fermé proprement en ") + juce::String ((int) (juce::Time::getMillisecondCounter() - t0)) + " ms");
        else
        {
            juce::Logger::writeToLog (fr ("VB-Matrix ne s'est pas fermé seul : arrêt forcé (la grille sera réécrite au prochain lancement)"));
            TerminateProcess (p, 0);
        }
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
