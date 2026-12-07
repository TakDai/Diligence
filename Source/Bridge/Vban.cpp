#include "Vban.h"
#include "../Core/AppInfo.h"
#include "../Core/Text.h"
#include <chrono>
#include <thread>

namespace diligence
{
namespace Vban
{

namespace
{
    const int rates[] = { 6000, 12000, 24000, 48000, 96000, 192000, 384000, 8000, 16000, 32000, 64000, 128000, 256000, 512000,
                          11025, 22050, 44100, 88200, 176400, 352800, 705600 };
    constexpr int headerSize = 28;
    juce::CriticalSection configLock;
    juce::String configText;
    bool configLoaded = false;

    juce::File configFile()
    {
        return AppInfo::dataFolder().getChildFile ("vban.txt");
    }
}

int sampleRateIndex (int sr)
{
    for (int i = 0; i < (int) std::size (rates); ++i)
        if (rates[i] == sr)
            return i;
    return -1;
}

bool parsePacket (const void* data, int size, Packet& out)
{
    if (size < headerSize + 1)
        return false;
    auto* b = static_cast<const uint8_t*> (data);
    if (b[0] != 'V' || b[1] != 'B' || b[2] != 'A' || b[3] != 'N')
        return false;
    if ((b[4] >> 5) != 0)                       // 0 = audio ; texte, série, service : ignorés
        return false;
    const int srIndex = b[4] & 0x1f;
    if (srIndex >= (int) std::size (rates))
        return false;
    if ((b[7] & 0xf0) != 0)                     // codec : PCM uniquement
        return false;
    out.dataType = b[7] & 0x07;
    if (out.dataType > 4)
        return false;
    out.sampleRate = rates[srIndex];
    out.numSamples = b[5] + 1;
    out.numChannels = b[6] + 1;
    char name[17] {};
    std::memcpy (name, b + 8, 16);
    out.stream = juce::String (juce::CharPointer_UTF8 (name));
    out.counter = (uint32_t) b[24] | ((uint32_t) b[25] << 8) | ((uint32_t) b[26] << 16) | ((uint32_t) b[27] << 24);
    out.payload = b + headerSize;
    out.payloadBytes = size - headerSize;
    static const int bytesPer[] = { 1, 2, 3, 4, 4 };
    return out.payloadBytes >= out.numSamples * out.numChannels * bytesPer[out.dataType];
}

int decodeStereo (const Packet& p, float* left, float* right, int maxSamples)
{
    static const int bytesPer[] = { 1, 2, 3, 4, 4 };
    const int bps = bytesPer[p.dataType], stride = bps * p.numChannels;
    const int n = juce::jmin (p.numSamples, maxSamples);
    auto read = [&] (const uint8_t* s) -> float
    {
        switch (p.dataType)
        {
            case 0:  return ((int) s[0] - 128) / 128.0f;
            case 1:  return (int16_t) (s[0] | (s[1] << 8)) / 32768.0f;
            case 2:  { int v = s[0] | (s[1] << 8) | (s[2] << 16); if (v & 0x800000) v |= ~0xffffff; return (float) v / 8388608.0f; }
            case 3:  return (float) ((int32_t) ((uint32_t) s[0] | ((uint32_t) s[1] << 8) | ((uint32_t) s[2] << 16) | ((uint32_t) s[3] << 24)) / 2147483648.0);
            default: { float f; std::memcpy (&f, s, 4); return f; }
        }
    };
    for (int i = 0; i < n; ++i)
    {
        const uint8_t* frame = p.payload + i * stride;
        left[i] = read (frame);
        right[i] = p.numChannels > 1 ? read (frame + bps) : left[i];
    }
    return n;
}

bool buildPacket (juce::MemoryBlock& out, const juce::String& stream, int sampleRate, const float* left, const float* right,
                  int numSamples, uint32_t counter)
{
    const int idx = sampleRateIndex (sampleRate);
    if (idx < 0 || numSamples < 1 || numSamples > 256)
        return false;
    out.setSize ((size_t) (headerSize + numSamples * 4), true);
    auto* b = static_cast<uint8_t*> (out.getData());
    b[0] = 'V'; b[1] = 'B'; b[2] = 'A'; b[3] = 'N';
    b[4] = (uint8_t) idx;
    b[5] = (uint8_t) (numSamples - 1);
    b[6] = 1;          // 2 canaux
    b[7] = 1;          // int16 PCM
    const auto name = stream.toUTF8();
    std::strncpy (reinterpret_cast<char*> (b + 8), name.getAddress(), 15);
    for (int k = 0; k < 4; ++k)
        b[24 + k] = (uint8_t) (counter >> (8 * k));
    auto* s = reinterpret_cast<int16_t*> (b + headerSize);   // petit-boutiste : x86 / ARM Windows
    for (int i = 0; i < numSamples; ++i)
    {
        s[2 * i]     = (int16_t) juce::roundToInt (juce::jlimit (-1.0f, 1.0f, left[i]) * 32767.0f);
        s[2 * i + 1] = (int16_t) juce::roundToInt (juce::jlimit (-1.0f, 1.0f, (right != nullptr ? right : left)[i]) * 32767.0f);
    }
    return true;
}

juce::String Endpoint::name() const
{
    return input ? "VBAN IN  :" + juce::String (port) + "/" + stream
                 : "VBAN OUT " + host + ":" + juce::String (port) + "/" + stream;
}

bool Endpoint::parse (const juce::String& n, Endpoint& out)
{
    juce::String rest;
    if (n.startsWith ("VBAN IN "))        { out.input = true;  rest = n.substring (8).trim(); }
    else if (n.startsWith ("VBAN OUT ")) { out.input = false; rest = n.substring (9).trim(); }
    else return false;
    const auto slash = rest.indexOfChar ('/');
    out.stream = slash >= 0 ? rest.substring (slash + 1).trim() : juce::String ("Stream1");
    const auto addr = slash >= 0 ? rest.substring (0, slash) : rest;
    const auto colon = addr.lastIndexOfChar (':');
    if (colon < 0)
        return false;
    out.host = addr.substring (0, colon).trim();
    out.port = addr.substring (colon + 1).getIntValue();
    return out.port > 0 && out.port < 65536 && (out.input || out.host.isNotEmpty());
}

juce::String defaultConfigText()
{
    return "# Un point d'accès VBAN par ligne :\n"
           "#   in  <port> <nom du flux ou *>\n"
           "#   out <adresse IP> <port> <nom du flux>\n"
           "in 6980 *\n"
           "out 127.0.0.1 6980 Diligence\n";
}

juce::String getConfigText()
{
    const juce::ScopedLock sl (configLock);
    if (! configLoaded)
    {
        configLoaded = true;
        configText = configFile().existsAsFile() ? configFile().loadFileAsString() : defaultConfigText();
    }
    return configText;
}

void setConfigText (const juce::String& text)
{
    const juce::ScopedLock sl (configLock);
    configLoaded = true;
    configText = text;
    configFile().getParentDirectory().createDirectory();
    configFile().replaceWithText (text);
}

juce::StringArray listDevices (bool inputs)
{
    juce::StringArray out;
    for (auto line : juce::StringArray::fromLines (getConfigText()))
    {
        line = line.trim();
        if (line.isEmpty() || line.startsWithChar ('#'))
            continue;
        auto t = juce::StringArray::fromTokens (line, " \t", "");
        t.removeEmptyStrings();
        Endpoint e;
        if (t[0].equalsIgnoreCase ("in") && t.size() >= 2)
        {
            e.input = true;
            e.port = t[1].getIntValue();
            e.stream = t.size() >= 3 ? t[2] : "*";
        }
        else if (t[0].equalsIgnoreCase ("out") && t.size() >= 3)
        {
            e.input = false;
            e.host = t[1];
            e.port = t[2].getIntValue();
            e.stream = t.size() >= 4 ? t[3] : "Stream1";
        }
        else continue;
        if (e.port > 0 && e.port < 65536 && e.input == inputs)
            out.addIfNotAlreadyThere (e.name());
    }
    return out;
}


std::vector<Endpoint> getEntries()
{
    std::vector<Endpoint> out;
    for (auto line : juce::StringArray::fromLines (getConfigText()))
    {
        line = line.trim();
        if (line.isEmpty() || line.startsWithChar ('#'))
            continue;
        auto t = juce::StringArray::fromTokens (line, " \t", "");
        t.removeEmptyStrings();
        Endpoint e;
        if (t[0].equalsIgnoreCase ("in") && t.size() >= 2)
        {
            e.input = true;
            e.port = t[1].getIntValue();
            e.stream = t.size() >= 3 ? t[2] : "*";
        }
        else if (t[0].equalsIgnoreCase ("out") && t.size() >= 3)
        {
            e.input = false;
            e.host = t[1];
            e.port = t[2].getIntValue();
            e.stream = t.size() >= 4 ? t[3] : "Stream1";
        }
        else continue;
        if (e.port > 0 && e.port < 65536)
            out.push_back (e);
    }
    return out;
}

void setEntries (const std::vector<Endpoint>& entries)
{
    const auto wl = getWhitelist();
    const auto bl = getBlacklist();
    juce::String txt = "# Flux VBAN configurés dans Diligence\n";
    for (auto& e : entries)
    {
        if (e.input)
            txt << "in " << e.port << " " << (e.stream.isEmpty() ? juce::String ("*") : e.stream) << "\n";
        else
            txt << "out " << (e.host.isEmpty() ? juce::String ("127.0.0.1") : e.host) << " " << e.port << " "
                << (e.stream.isEmpty() ? juce::String ("Stream1") : e.stream) << "\n";
    }
    for (auto& rule : wl)
        if (rule.trim().isNotEmpty())
            txt << "allow " << rule.trim() << "\n";
    for (auto& rule : bl)
        if (rule.trim().isNotEmpty())
            txt << "deny " << rule.trim() << "\n";
    setConfigText (txt);
}

static juce::StringArray readRules (const juce::String& keyword)
{
    juce::StringArray out;
    for (auto& raw : juce::StringArray::fromLines (getConfigText()))
    {
        const auto line = raw.upToFirstOccurrenceOf ("#", false, false).trim();
        if (line.startsWithIgnoreCase (keyword + " "))
        {
            const auto val = line.substring (keyword.length() + 1).trim();
            if (val.isNotEmpty())
                out.addIfNotAlreadyThere (val);
        }
    }
    return out;
}

juce::StringArray getWhitelist() { return readRules ("allow"); }
juce::StringArray getBlacklist() { return readRules ("deny"); }

void setFilterLists (const juce::StringArray& whitelist, const juce::StringArray& blacklist)
{
    const auto entries = getEntries();
    juce::String txt = "# Flux VBAN configurés dans Diligence\n";
    for (auto& e : entries)
    {
        if (e.input)
            txt << "in " << e.port << " " << (e.stream.isEmpty() ? juce::String ("*") : e.stream) << "\n";
        else
            txt << "out " << (e.host.isEmpty() ? juce::String ("127.0.0.1") : e.host) << " " << e.port << " "
                << (e.stream.isEmpty() ? juce::String ("Stream1") : e.stream) << "\n";
    }
    for (auto& rule : whitelist)
        if (rule.trim().isNotEmpty())
            txt << "allow " << rule.trim() << "\n";
    for (auto& rule : blacklist)
        if (rule.trim().isNotEmpty())
            txt << "deny " << rule.trim() << "\n";
    setConfigText (txt);
}

static bool matchesRule (const juce::String& rule, const juce::String& senderIp, const juce::String& stream)
{
    const auto r = rule.trim();
    if (r.isEmpty())
        return false;
    if (r.endsWithChar ('*'))
    {
        const auto prefix = r.dropLastCharacters (1);
        return senderIp.startsWithIgnoreCase (prefix) || stream.startsWithIgnoreCase (prefix);
    }
    return senderIp.equalsIgnoreCase (r) || stream.equalsIgnoreCase (r);
}

bool isPacketAllowed (const juce::String& senderIp, const juce::String& stream,
                      const juce::StringArray& whitelist, const juce::StringArray& blacklist)
{
    // La blacklist a toujours priorité sur la whitelist.
    for (auto& b : blacklist)
        if (matchesRule (b, senderIp, stream))
            return false;
    if (whitelist.isEmpty())
        return true;
    for (auto& w : whitelist)
        if (matchesRule (w, senderIp, stream))
            return true;
    return false;
}

juce::StringArray localIpAddresses()
{
    juce::StringArray ips;
    for (auto& a : juce::IPAddress::getAllAddresses (false))
    {
        const auto s = a.toString();
        if (s != "127.0.0.1" && ! s.startsWith ("169.254.") && ! s.contains (":"))
            ips.addIfNotAlreadyThere (s);
    }
    return ips;
}

//==============================================================================
Session::Session (ClockBridge& b, const Endpoint& e, double rate, int block)
    : juce::Thread ("VBAN"), bridge (b), ep (e), engineRate (rate), engineBlock (block) {}

Session::~Session() { stop(); }

bool Session::start()
{
    socket = std::make_unique<juce::DatagramSocket> (false);
    const int maxBlock = juce::jmax (2048, engineBlock);
    const int target = engineBlock * 2 + 1024;   // marge contre la gigue du réseau
    if (ep.input)
    {
        if (! socket->bindToPort (ep.port))
        {
            bindFailed = true;
            socket.reset();
            return false;
        }
        bridge.prepare (engineRate, engineRate, maxBlock, target);   // fréquence du flux : réglée au 1er paquet
    }
    else
    {
        bridge.prepare (engineRate, engineRate, maxBlock, target);
    }
    startThread (juce::Thread::Priority::high);
    return true;
}

void Session::stop()
{
    signalThreadShouldExit();
    if (socket != nullptr)
        socket->shutdown();
    stopThread (1500);
    socket.reset();
}

juce::String Session::getStatus() const
{
    if (bindFailed)
        return fr ("port ") + juce::String (ep.port) + fr (" déjà utilisé");
    if (! isRunning())
        return "Libre";
    if (ep.input)
    {
        const int blk = blocked.load();
        const auto blkText = blk > 0 ? " (" + juce::String (blk) + fr (" bloqués)") : juce::String();
        return packets.load() == 0 ? fr ("en attente sur le port ") + juce::String (ep.port) + blkText
                                   : juce::String (streamRate.load() / 1000.0, 1) + " kHz, " + juce::String (packets.load()) + " paquets" + blkText;
    }
    return fr ("envoi vers ") + ep.host + ":" + juce::String (ep.port) + ", " + juce::String (packets.load()) + " paquets";
}

void Session::run() { ep.input ? runReceive() : runSend(); }

void Session::runReceive()
{
    std::vector<uint8_t> buf (2048);
    std::array<float, 512> l {}, r {};
    int currentRate = 0;
    juce::String senderIp;
    int senderPort = 0;
    while (! threadShouldExit())
    {
        if (socket->waitUntilReady (true, 100) != 1)
            continue;
        const int n = socket->read (buf.data(), (int) buf.size(), false, senderIp, senderPort);
        Packet p;
        if (n <= 0 || ! parsePacket (buf.data(), n, p))
            continue;
        if (ep.stream.isNotEmpty() && ep.stream != "*" && p.stream != ep.stream)
            continue;
        if (! isPacketAllowed (senderIp, p.stream, getWhitelist(), getBlacklist()))
        {
            blocked.fetch_add (1, std::memory_order_relaxed);
            continue;
        }
        if (p.sampleRate != currentRate)
        {
            // Le moteur audio lit le pont en ce moment : on change seulement le ratio, sans réallouer (#3).
            currentRate = p.sampleRate;
            streamRate = currentRate;
            bridge.setWriterRate (currentRate);
        }
        const int got = decodeStereo (p, l.data(), r.data(), (int) l.size());
        bridge.push (l.data(), r.data(), got);
        packets.fetch_add (1, std::memory_order_relaxed);
    }
}

void Session::runSend()
{
    constexpr int chunk = 128;
    std::array<float, chunk> l {}, r {};
    juce::MemoryBlock pkt;
    uint32_t counter = 0;
    const int rate = juce::roundToInt (engineRate);
    auto next = std::chrono::steady_clock::now();
    const auto period = std::chrono::duration<double> (chunk / engineRate);
    while (! threadShouldExit())
    {
        next += std::chrono::duration_cast<std::chrono::steady_clock::duration> (period);
        std::this_thread::sleep_until (next);
        bridge.pull (l.data(), r.data(), chunk);
        if (buildPacket (pkt, ep.stream, rate, l.data(), r.data(), chunk, counter++))
            if (socket->write (ep.host, ep.port, pkt.getData(), (int) pkt.getSize()) > 0)
                packets.fetch_add (1, std::memory_order_relaxed);
    }
}

} // namespace Vban
} // namespace diligence
