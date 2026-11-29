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

juce::StringArray DriverProbe::readPeExports (const juce::File& dll)
{
    juce::StringArray names;
    juce::MemoryBlock data;
    if (dll.getSize() > 64 * 1024 * 1024 || ! dll.loadFileAsData (data))
        return names;

    uint16_t mz = 0;
    uint32_t peOffset = 0, peSig = 0;
    if (! readAt (data, 0, mz) || mz != 0x5A4D || ! readAt (data, 0x3C, peOffset)
        || ! readAt (data, peOffset, peSig) || peSig != 0x00004550)
        return names;

    const size_t coff = peOffset + 4;
    uint16_t numSections = 0, optSize = 0, magic = 0;
    readAt (data, coff + 2, numSections);
    readAt (data, coff + 16, optSize);
    const size_t opt = coff + 20;
    readAt (data, opt, magic);
    const size_t dirOffset = opt + (magic == 0x20b ? 112 : 96);   // PE32+ ou PE32
    uint32_t exportRva = 0, exportSize = 0;
    if (! readAt (data, dirOffset, exportRva) || ! readAt (data, dirOffset + 4, exportSize) || exportRva == 0)
        return names;

    // conversion adresse virtuelle -> position dans le fichier, via la table des sections
    const size_t sections = opt + optSize;
    auto rvaToOffset = [&] (uint32_t rva) -> size_t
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
    };

    const size_t exp = rvaToOffset (exportRva);
    uint32_t numNames = 0, namesRva = 0;
    if (exp == 0 || ! readAt (data, exp + 24, numNames) || ! readAt (data, exp + 32, namesRva))
        return names;

    const size_t table = rvaToOffset (namesRva);
    for (uint32_t i = 0; i < juce::jmin (numNames, (uint32_t) 2000); ++i)
    {
        uint32_t nameRva = 0;
        if (! readAt (data, table + (size_t) i * 4, nameRva))
            break;
        if (const auto off = rvaToOffset (nameRva); off != 0)
            names.add (readCString (data, off));
    }
    return names;
}

bool DriverProbe::looksLikeVendorRequest (const juce::String& n)
{
    for (auto* k : { "Vendor", "ClassRequest", "ControlRequest", "UsbRequest", "SendRequest", "Dsp", "DSP", "Mixer", "IoControl" })
        if (n.containsIgnoreCase (k))
            return true;
    return false;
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

    int vendorHits = 0;
    for (auto& f : files)
    {
        r << f.getFullPathName() << "  (" << juce::File::descriptionOfSizeInBytes (f.getSize()) << ")\n";
        if (! f.hasFileExtension ("dll"))
            continue;
        const auto exports = readPeExports (f);
        if (exports.isEmpty())
            continue;
        r << "    exports (" << exports.size() << ") : ";
        for (int i = 0; i < juce::jmin (exports.size(), 120); ++i)
        {
            const bool hit = looksLikeVendorRequest (exports[i]);
            vendorHits += hit ? 1 : 0;
            r << (hit ? "[" + exports[i] + "]" : exports[i]) << (i + 1 < exports.size() ? ", " : "");
        }
        r << "\n";
    }

    r << fr ("\n--- Conclusion automatique ---\n")
      << (vendorHits > 0 ? fr ("Des fonctions qui ressemblent à des requêtes USB / DSP sont exportées (entre crochets) : "
                               "le pilotage du DSP depuis Diligence est probablement faisable.\n")
                         : fr ("Aucune fonction de requête USB exportée trouvée : le pilotage du DSP demandera de capturer "
                               "le trafic du Settings Panel (voir docs/TASCAM-US16x08.md).\n"));
    return r;
}

} // namespace diligence
