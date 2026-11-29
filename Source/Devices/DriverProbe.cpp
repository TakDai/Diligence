#include "DriverProbe.h"
#include "../Core/Text.h"

namespace diligence
{

namespace
{
    template <typename T>
    bool readAt (const juce::MemoryBlock& data, size_t offset, T& out)
    {
        if (offset + sizeof (T) > data.getSize())
            return false;
        std::memcpy (&out, static_cast<const char*> (data.getData()) + offset, sizeof (T));
        return true;
    }

    juce::String readCString (const juce::MemoryBlock& data, size_t offset)
    {
        juce::String s;
        const auto* p = static_cast<const char*> (data.getData());
        for (size_t i = offset; i < data.getSize() && p[i] != 0 && i < offset + 256; ++i)
            s += (juce::juce_wchar) (unsigned char) p[i];
        return s;
    }
}

namespace
{
    /** Lecture minimale d'un fichier PE (sans le charger) : en-têtes, répertoires et conversion RVA -> position. */
    struct PeImage
    {
        juce::MemoryBlock data;
        bool ok = false, pe32plus = false;
        size_t sections = 0, dirs = 0;
        uint16_t numSections = 0;

        explicit PeImage (const juce::File& f)
        {
            if (f.getSize() > 64 * 1024 * 1024 || ! f.loadFileAsData (data))
                return;
            uint16_t mz = 0, optSize = 0, magic = 0;
            uint32_t peOffset = 0, peSig = 0;
            if (! readAt (data, 0, mz) || mz != 0x5A4D || ! readAt (data, 0x3C, peOffset)
                || ! readAt (data, peOffset, peSig) || peSig != 0x00004550)
                return;
            const size_t coff = peOffset + 4;
            readAt (data, coff + 2, numSections);
            readAt (data, coff + 16, optSize);
            const size_t opt = coff + 20;
            readAt (data, opt, magic);
            pe32plus = magic == 0x20b;
            dirs = opt + (pe32plus ? 112 : 96);
            sections = opt + optSize;
            ok = true;
        }

        bool directory (int index, uint32_t& rva, uint32_t& size) const
        {
            return ok && readAt (data, dirs + (size_t) index * 8, rva) && readAt (data, dirs + (size_t) index * 8 + 4, size) && rva != 0;
        }

        size_t offsetOf (uint32_t rva) const
        {
            for (uint16_t i = 0; i < numSections; ++i)
            {
                uint32_t vsize = 0, vaddr = 0, rawSize = 0, rawPtr = 0;
                const size_t s = sections + (size_t) i * 40;
                readAt (data, s + 8, vsize); readAt (data, s + 12, vaddr);
                readAt (data, s + 16, rawSize); readAt (data, s + 20, rawPtr);
                if (rva >= vaddr && rva < vaddr + juce::jmax (vsize, rawSize))
                    return rva - vaddr + rawPtr;
            }
            return 0;
        }
    };
}

juce::StringArray DriverProbe::readPeExports (const juce::File& dll)
{
    juce::StringArray names;
    PeImage pe (dll);
    uint32_t exportRva = 0, exportSize = 0;
    if (! pe.directory (0, exportRva, exportSize))
        return names;

    const size_t exp = pe.offsetOf (exportRva);
    uint32_t numNames = 0, namesRva = 0;
    if (exp == 0 || ! readAt (pe.data, exp + 24, numNames) || ! readAt (pe.data, exp + 32, namesRva))
        return names;

    const size_t table = pe.offsetOf (namesRva);
    for (uint32_t i = 0; i < juce::jmin (numNames, (uint32_t) 2000); ++i)
    {
        uint32_t nameRva = 0;
        if (! readAt (pe.data, table + (size_t) i * 4, nameRva))
            break;
        if (const auto off = pe.offsetOf (nameRva); off != 0)
            names.add (readCString (pe.data, off));
    }
    return names;
}

juce::StringArray DriverProbe::readPeImports (const juce::File& file)
{
    juce::StringArray out;
    PeImage pe (file);
    uint32_t impRva = 0, impSize = 0;
    if (! pe.directory (1, impRva, impSize))
        return out;

    const size_t desc = pe.offsetOf (impRva);
    if (desc == 0)
        return out;

    for (int d = 0; d < 256; ++d)
    {
        const size_t e = desc + (size_t) d * 20;
        uint32_t lookupRva = 0, nameRva = 0, iatRva = 0;
        if (! readAt (pe.data, e, lookupRva) || ! readAt (pe.data, e + 12, nameRva) || ! readAt (pe.data, e + 16, iatRva))
            break;
        if (nameRva == 0)
            break;
        const auto dllName = readCString (pe.data, pe.offsetOf (nameRva)).toLowerCase();
        const size_t thunks = pe.offsetOf (lookupRva != 0 ? lookupRva : iatRva);
        if (thunks == 0)
            continue;

        for (int t = 0; t < 4000 && out.size() < 8000; ++t)
        {
            uint64_t v = 0;
            if (pe.pe32plus) { if (! readAt (pe.data, thunks + (size_t) t * 8, v)) break; }
            else { uint32_t v32 = 0; if (! readAt (pe.data, thunks + (size_t) t * 4, v32)) break; v = v32 | (v32 & 0x80000000u ? 0x8000000000000000ull : 0); }
            if (v == 0)
                break;
            if (v & 0x8000000000000000ull)
                out.add (dllName + "!#" + juce::String ((int) (v & 0xffff)));
            else if (const auto off = pe.offsetOf ((uint32_t) (v & 0x7fffffff)); off != 0)
                out.add (dllName + "!" + readCString (pe.data, off + 2));
        }
    }
    return out;
}

juce::StringArray DriverProbe::describeDriverChannels (const juce::StringArray& imports)
{
    auto has = [&] (const char* fn) { for (auto& i : imports) if (i.fromFirstOccurrenceOf ("!", false, false) == fn) return true; return false; };
    auto fromDll = [&] (const char* dll) { for (auto& i : imports) if (i.startsWithIgnoreCase (juce::String (dll) + "!")) return true; return false; };

    juce::StringArray r;
    if (has ("DeviceIoControl"))
        r.add (fr ("DeviceIoControl : commandes directes au pilote (IOCTL) → cas B, rejouable après capture"));
    if (fromDll ("winusb.dll"))
        r.add (fr ("WinUSB : requêtes USB directes → le protocole Linux pourrait s'appliquer tel quel"));
    if (fromDll ("ksuser.dll") || has ("KsCreatePin"))
        r.add (fr ("Kernel Streaming (ksuser) : propriétés audio Windows → réglages accessibles via les propriétés KS"));
    if (has ("SetupDiGetClassDevsW") || has ("SetupDiGetClassDevsA") || has ("SetupDiEnumDeviceInterfaces")
        || has ("CM_Get_Device_Interface_ListW"))
        r.add (fr ("SetupDi / CM : recherche de l'interface du pilote (ouverte ensuite par CreateFile)"));
    if (fromDll ("hid.dll"))
        r.add (fr ("HID : échanges par rapports HID"));
    if (fromDll ("us_asio.dll") || has ("CoCreateInstance"))
        r.add (fr ("COM (CoCreateInstance) : passe peut-être par l'objet ASIO du pilote"));
    return r;
}

bool DriverProbe::looksLikeVendorRequest (const juce::String& n)
{
    if (n.isEmpty() || n.startsWithChar ('?') || n.startsWith ("_Z") || n.startsWithChar ('@'))
        return false;   // nom C++ décoré : méthode de classe d'une bibliothèque (Qt…), pas une API de pilote

    // Les fonctions des pilotes USB audio (TUSBAUDIO_ClassVendorRequestOut…) sont des noms C en PascalCase :
    // on découpe en mots (majuscule initiale, ou séparateur _) et on cherche des mots clés entiers.
    juce::StringArray words;
    juce::String cur;
    auto flush = [&] { if (cur.isNotEmpty()) words.add (cur); cur.clear(); };
    for (int i = 0; i < n.length(); ++i)
    {
        const auto c = n[i];
        if (c == '_' || c == '-' || juce::CharacterFunctions::isDigit (c)) { flush(); continue; }
        const bool upper = juce::CharacterFunctions::isUpperCase (c);
        const bool prevLower = i > 0 && juce::CharacterFunctions::isLowerCase (n[i - 1]);
        const bool nextLower = i + 1 < n.length() && juce::CharacterFunctions::isLowerCase (n[i + 1]);
        const bool prevUpper = i > 0 && juce::CharacterFunctions::isUpperCase (n[i - 1]);
        if (upper && (prevLower || (prevUpper && nextLower)))
            flush();
        cur += juce::String::charToString (c);
    }
    flush();

    auto has = [&] (const char* w) { for (auto& x : words) if (x.equalsIgnoreCase (w)) return true; return false; };
    auto pair = [&] (const char* a, const char* b)
    {
        for (int i = 0; i + 1 < words.size(); ++i)
            if (words[i].equalsIgnoreCase (a) && words[i + 1].equalsIgnoreCase (b))
                return true;
        return false;
    };

    return (has ("Vendor") && (has ("Request") || has ("Req") || has ("Cmd") || has ("Command")))
        || pair ("Class", "Request") || pair ("Control", "Request") || pair ("Usb", "Request")
        || pair ("Usb", "Control") || pair ("Send", "Request") || pair ("Io", "Control")
        || has ("DSP") || pair ("Mixer", "Set") || pair ("Set", "Mixer") || pair ("Get", "Mixer")
        || n.startsWith ("TUSBAUDIO_") || n.startsWith ("TUSBAPI_");
}

bool DriverProbe::isThirdPartyLibrary (const juce::File& file)
{
    const auto name = file.getFileName().toLowerCase();
    for (auto* prefix : { "qt5", "qt6", "qt4", "libssl", "libcrypto", "libeay", "ssleay", "libgcc", "libstdc++",
                          "libwinpthread", "msvcp", "msvcr", "vcruntime", "concrt", "vccorlib", "api-ms-", "ucrtbase",
                          "d3dcompiler", "opengl32sw", "libegl", "libglesv2", "icu", "zlib", "libpng", "libjpeg",
                          "qwindows", "qminimal", "qoffscreen", "qdirect2d", "qwebgl", "qjpeg", "qico", "qgif", "qsvg",
                          "qtiff", "qwbmp", "qwebp", "qicns", "qtga", "qxdgdesktopportal", "qwindowsvistastyle",
                          "vc_redist", "vcredist" })
        if (name.startsWith (prefix))
            return true;

    // tout ce qui vit sous un dossier « plugins\platforms », « imageformats », « styles »… de Qt
    for (auto* dir : { "\\platforms\\", "\\imageformats\\", "\\styles\\", "\\iconengines\\", "/platforms/", "/imageformats/" })
        if (file.getFullPathName().toLowerCase().contains (dir))
            return true;
    return false;
}

bool DriverProbe::exportsOnlyCom (const juce::StringArray& exports)
{
    if (exports.isEmpty())
        return false;
    for (auto& e : exports)
        if (! juce::StringArray { "DllCanUnloadNow", "DllGetClassObject", "DllMain", "DllRegisterServer",
                                  "DllUnregisterServer", "DllInstall" }.contains (e))
            return false;
    return true;
}

juce::Array<juce::File> DriverProbe::findDriverFiles (const juce::StringArray& hints)
{
    juce::Array<juce::File> found;
    juce::Array<juce::File> roots;
   #if JUCE_WINDOWS
    roots.add (juce::File::getSpecialLocation (juce::File::globalApplicationsDirectory));        // Program Files
    roots.add (juce::File::getSpecialLocation (juce::File::globalApplicationsDirectoryX86));     // Program Files (x86)
    roots.add (juce::File::getSpecialLocation (juce::File::windowsSystemDirectory));             // System32
    roots.add (juce::File::getSpecialLocation (juce::File::windowsSystemDirectory).getChildFile ("drivers"));
    roots.add (juce::File::getSpecialLocation (juce::File::windowsSystemDirectory).getSiblingFile ("SysWOW64"));
   #endif

    for (auto& root : roots)
    {
        if (! root.isDirectory())
            continue;
        for (const auto& entry : juce::RangedDirectoryIterator (root, false, "*", juce::File::findFilesAndDirectories))
        {
            const auto f = entry.getFile();
            bool match = false;
            for (auto& h : hints)
                match = match || f.getFileName().containsIgnoreCase (h);
            if (! match)
                continue;
            if (f.isDirectory())
            {
                for (const auto& sub : juce::RangedDirectoryIterator (f, true, "*.dll;*.sys;*.exe;*.inf", juce::File::findFiles))
                    if (found.size() < 300)
                        found.addIfNotAlreadyThere (sub.getFile());
            }
            else if (found.size() < 300)
                found.addIfNotAlreadyThere (f);
        }
    }
    return found;
}

juce::String DriverProbe::buildReport (juce::AudioIODevice* dev, const juce::String& type, const juce::StringArray& hints)
{
    juce::String r;
    r << "=== Diagnostic Diligence : pilote de l'interface ===\n"
      << juce::Time::getCurrentTime().toString (true, true) << "  |  " << juce::SystemStats::getOperatingSystemName() << "\n\n";

    if (dev == nullptr)
        r << fr ("Aucun périphérique audio ouvert.\n");
    else
    {
        r << fr ("Périphérique : ") << type << " / " << dev->getName() << "\n"
          << fr ("Fréquence : ") << dev->getCurrentSampleRate() << fr (" Hz ; proposées : ");
        for (auto sr : dev->getAvailableSampleRates()) r << sr << " ";
        r << "\nBuffer : " << dev->getCurrentBufferSizeSamples() << fr (" ; proposés par le pilote : ");
        for (auto bs : dev->getAvailableBufferSizes()) r << bs << " ";
        r << fr ("\nLatences pilote : entrée ") << dev->getInputLatencyInSamples() << ", sortie " << dev->getOutputLatencyInSamples()
          << fr (" éch. ; panneau de contrôle : ") << (dev->hasControlPanel() ? "oui" : "non") << "\n"
          << fr ("Entrées : ") << dev->getInputChannelNames().joinIntoString (", ") << "\n"
          << "Sorties : " << dev->getOutputChannelNames().joinIntoString (", ") << "\n";
    }

    r << fr ("\n--- Fichiers du pilote (recherche : ") << hints.joinIntoString (", ") << ") ---\n";
    const auto files = findDriverFiles (hints);
    if (files.isEmpty())
        r << fr ("Aucun fichier trouvé.\n");

    int vendorHits = 0, skipped = 0;
    juce::StringArray hitFiles, comOnly, panelChannels;
    for (auto& f : files)
    {
        r << f.getFullPathName() << "  (" << juce::File::descriptionOfSizeInBytes (f.getSize()) << ")";
        if (f.hasFileExtension ("exe") && ! f.getFileName().startsWithIgnoreCase ("unins") && ! f.getFileName().startsWithIgnoreCase ("dpinst"))
        {
            const auto imports = readPeImports (f);
            const auto channels = describeDriverChannels (imports);
            r << "\n    imports : " << imports.size() << fr (" fonctions");
            for (auto& c : channels)
                r << "\n    -> " << c;
            if (! channels.isEmpty())
                panelChannels.add (f.getFileName() + " : " + channels.joinIntoString (" ; "));
            r << "\n";
            continue;
        }
        if (! f.hasFileExtension ("dll"))
        {
            r << "\n";
            continue;
        }
        if (isThirdPartyLibrary (f))
        {
            r << fr ("  [bibliothèque tierce, ignorée]\n");
            ++skipped;
            continue;
        }
        r << "\n";
        const auto exports = readPeExports (f);
        if (exports.isEmpty())
            continue;
        if (exportsOnlyCom (exports))
            comOnly.add (f.getFileName());
        r << "    exports (" << exports.size() << ") : ";
        int hitsHere = 0;
        for (int i = 0; i < juce::jmin (exports.size(), 120); ++i)
        {
            const bool hit = looksLikeVendorRequest (exports[i]);
            hitsHere += hit ? 1 : 0;
            r << (hit ? "[" + exports[i] + "]" : exports[i]) << (i + 1 < exports.size() ? ", " : "");
        }
        for (int i = 120; i < exports.size(); ++i)
            hitsHere += looksLikeVendorRequest (exports[i]) ? 1 : 0;
        if (hitsHere > 0)
            hitFiles.add (f.getFileName() + " (" + juce::String (hitsHere) + ")");
        vendorHits += hitsHere;
        r << "\n";
    }

    r << fr ("\n--- Conclusion automatique ---\n");
    if (skipped > 0)
        r << skipped << fr (" DLL de bibliothèques tierces (Qt, OpenSSL, runtimes…) ignorées : elles ne disent rien du pilote.\n");
    if (! comOnly.isEmpty())
        r << fr ("N'exportent que les points d'entrée COM (pilote ASIO pur, aucune commande DSP accessible) : ")
          << comOnly.joinIntoString (", ") << "\n";
    if (! panelChannels.isEmpty())
        r << fr ("Comment le panneau de réglages parle au pilote : ") << panelChannels.joinIntoString ("\n  ") << "\n";
    if (vendorHits > 0)
        r << fr ("Fonctions qui ressemblent à des requêtes USB / DSP (entre crochets) dans : ") << hitFiles.joinIntoString (", ")
          << fr ("\n=> Piste à vérifier : le pilotage du DSP depuis Diligence pourrait passer par ces fonctions "
                 "(cas A de docs/TASCAM-US16x08.md). À confirmer : un nom ne garantit pas l'usage.\n");
    else
        r << fr ("Aucune fonction de requête USB exportée par le pilote (cas B/C de docs/TASCAM-US16x08.md) : "
                 "le pilotage du DSP demandera d'observer les échanges du Settings Panel avec le pilote, "
                 "ou restera hors de portée. Le DSP logiciel de Diligence couvre l'EQ et le compresseur en attendant.\n");
    return r;
}

} // namespace diligence
