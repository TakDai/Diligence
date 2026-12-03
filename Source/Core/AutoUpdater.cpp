#include "AutoUpdater.h"
#include "Text.h"
#include "AppInfo.h"
#include <juce_events/juce_events.h>
#include <juce_cryptography/juce_cryptography.h>
#include <thread>

#if JUCE_MODULE_AVAILABLE_juce_gui_basics
 #include <juce_gui_basics/juce_gui_basics.h>
#endif

namespace diligence::AutoUpdater
{

namespace
{
    constexpr const char* latestReleaseApiUrl = "https://api.github.com/repos/TakDai/Diligence/releases/latest";
    constexpr const char* releaseListApiUrl   = "https://api.github.com/repos/TakDai/Diligence/releases?per_page=20";
    constexpr const char* releasesFallbackUrl = "https://github.com/TakDai/Diligence/releases/latest";
    constexpr const char* trustedDownloadPrefix = "https://github.com/TakDai/Diligence/releases/download/";

    juce::Array<int> parseVersionParts (juce::String v)
    {
        v = v.trim();
        if (v.startsWithIgnoreCase ("v"))
            v = v.substring (1);
        v = v.upToFirstOccurrenceOf ("-", false, false).upToFirstOccurrenceOf ("+", false, false);

        juce::Array<int> parts;
        for (auto& tok : juce::StringArray::fromTokens (v, ".", ""))
            parts.add (tok.getIntValue());
        while (parts.size() < 3)
            parts.add (0);
        return parts;
    }

    /** Suffixe de pré-version (« beta.2 » pour « v1.0.0-beta.2 »), vide pour une version stable. */
    juce::String prereleaseSuffix (juce::String v)
    {
        v = v.trim().upToFirstOccurrenceOf ("+", false, false);
        return v.containsChar ('-') ? v.fromFirstOccurrenceOf ("-", false, false) : juce::String();
    }

    juce::String summariseNotes (const juce::String& raw)
    {
        auto lines = juce::StringArray::fromLines (raw.replace ("\r\n", "\n"));
        juce::StringArray cleaned;
        for (auto& line : lines)
        {
            auto t = line.trim();
            if (t.isEmpty())
                continue;
            while (t.startsWithChar ('#'))
                t = t.substring (1).trim();
            t = t.replace ("**", "");
            if (t.isNotEmpty())
                cleaned.add (t);
            if (cleaned.size() >= 8)
                break;
        }
        auto text = cleaned.joinIntoString ("\n");
        if (text.length() > 700)
            text = text.substring (0, 697) + "...";
        return text;
    }
}

bool isNewerVersion (const juce::String& candidate, const juce::String& current)
{
    const auto a = parseVersionParts (candidate);
    const auto b = parseVersionParts (current);
    const int count = juce::jmax (a.size(), b.size());
    for (int i = 0; i < count; ++i)
    {
        const int av = i < a.size() ? a[i] : 0;
        const int bv = i < b.size() ? b[i] : 0;
        if (av != bv)
            return av > bv;
    }

    // Mêmes numéros : une version stable passe avant ses pré-versions (1.0.0 > 1.0.0-beta.3),
    // et entre deux pré-versions l'ordre naturel s'applique (beta.10 > beta.9, rc.1 > beta.4).
    const auto pa = prereleaseSuffix (candidate), pb = prereleaseSuffix (current);
    if (pa.isEmpty() || pb.isEmpty())
        return pa.isEmpty() && pb.isNotEmpty();
    return pa.compareNatural (pb) > 0;
}

bool isTrustedDownloadUrl (const juce::String& url)
{
    // Pas de « .. » ni d'autre hôte : seul un fichier attaché à une release du dépôt officiel est accepté (#6).
    return url.startsWith (trustedDownloadPrefix) && ! url.contains ("..") && ! url.containsAnyOf ("\\@\r\n");
}

juce::String findChecksum (const juce::String& sha256sums, const juce::String& fileName)
{
    for (auto line : juce::StringArray::fromLines (sha256sums))
    {
        line = line.trim();
        const auto hash = line.upToFirstOccurrenceOf (" ", false, false).toLowerCase();
        auto name = line.fromFirstOccurrenceOf (" ", false, false).trim();
        if (name.startsWithChar ('*'))
            name = name.substring (1);   // format binaire de sha256sum
        if (hash.length() == 64 && hash.containsOnly ("0123456789abcdef") && name == fileName)
            return hash;
    }
    return {};
}

bool parseReleaseJson (const juce::String& jsonText, ReleaseInfo& out)
{
    out = {};
    const auto parsed = juce::JSON::parse (jsonText);
    if (! parsed.isObject())
        return false;

    out.tagName = parsed["tag_name"].toString().trim();
    if (out.tagName.isEmpty())
        return false;

    out.version = out.tagName.startsWithIgnoreCase ("v") ? out.tagName.substring (1) : out.tagName;
    out.notes = parsed["body"].toString();
    out.releaseUrl = parsed["html_url"].toString().trim();
    if (out.releaseUrl.isEmpty())
        out.releaseUrl = releasesFallbackUrl;

    if (auto* assets = parsed["assets"].getArray())
    {
        for (auto& a : *assets)
        {
            const auto name = a["name"].toString();
            const auto url = a["browser_download_url"].toString();
            if (! isTrustedDownloadUrl (url))
                continue;
            if (name.equalsIgnoreCase ("SHA256SUMS") || name.equalsIgnoreCase ("SHA256SUMS.txt"))
            {
                out.checksumsUrl = url;
                continue;
            }
            if (! name.endsWithIgnoreCase (".exe"))
                continue;

            const bool isSetup = name.containsIgnoreCase ("Setup");
            if (out.installerUrl.isEmpty() || isSetup)
            {
                out.installerName = name;
                out.installerUrl = url;
                out.installerSize = (juce::int64) a["size"];
            }
        }
    }
    return true;
}

bool parseReleaseListJson (const juce::String& jsonText, bool includePrereleases, ReleaseInfo& out)
{
    out = {};
    const auto parsed = juce::JSON::parse (jsonText);
    auto* list = parsed.getArray();
    if (list == nullptr)
        return false;

    bool found = false;
    for (auto& r : *list)
    {
        if ((bool) r["draft"] || ((bool) r["prerelease"] && ! includePrereleases))
            continue;
        ReleaseInfo candidate;
        if (! parseReleaseJson (juce::JSON::toString (r), candidate))
            continue;
        if (! found || isNewerVersion (candidate.version, out.version))
        {
            out = candidate;
            found = true;
        }
    }
    return found;
}

juce::String channelName (Channel c)
{
    return c == Channel::beta ? fr ("Bêta") : fr ("Stable");
}

void checkAsync (const juce::String& currentVersion,
                 std::function<void (bool ok, bool hasUpdate, const ReleaseInfo& info, const juce::String& error)> callback)
{
    checkAsync (currentVersion, Channel::stable, std::move (callback));
}

void checkAsync (const juce::String& currentVersion, Channel channel,
                 std::function<void (bool ok, bool hasUpdate, const ReleaseInfo& info, const juce::String& error)> callback)
{
    std::thread ([currentVersion, channel, cb = std::move (callback)]
    {
        ReleaseInfo info;
        bool ok = false;
        bool hasUpdate = false;
        juce::String error;

        // Stable : la dernière version publiée. Bêta : la plus récente des 20 dernières, pré-versions comprises.
        const bool beta = channel == Channel::beta;
        const juce::URL url (beta ? releaseListApiUrl : latestReleaseApiUrl);
        const auto headers = "User-Agent: Diligence/" + currentVersion + "\r\nAccept: application/vnd.github+json";
        int statusCode = 0;

        auto options = juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inAddress)
                           .withExtraHeaders (headers)
                           .withConnectionTimeoutMs (5000)
                           .withNumRedirectsToFollow (5)
                           .withStatusCode (&statusCode);

        if (auto stream = url.createInputStream (options))
        {
            const auto body = stream->readEntireStreamAsString();
            if (statusCode >= 200 && statusCode < 300
                && (beta ? parseReleaseListJson (body, true, info) : parseReleaseJson (body, info)))
            {
                ok = true;
                hasUpdate = isNewerVersion (info.version, currentVersion);
                juce::Logger::writeToLog (fr ("Mise à jour : dernière version ") + info.tagName
                                          + fr (" (installée : v") + currentVersion + ")");
            }
            else
            {
                error = fr ("Réponse GitHub invalide (HTTP ") + juce::String (statusCode) + ").";
            }
        }
        else
        {
            error = fr ("Impossible de contacter GitHub (vérifiez la connexion Internet).");
        }

        if (cb != nullptr)
        {
            juce::MessageManager::callAsync ([cb, ok, hasUpdate, info, error]
            {
                cb (ok, hasUpdate, info, error);
            });
        }
    }).detach();
}

#if JUCE_MODULE_AVAILABLE_juce_gui_basics

namespace
{
    class InstallerDownloader : public juce::ThreadWithProgressWindow
    {
    public:
        explicit InstallerDownloader (ReleaseInfo release)
            : juce::ThreadWithProgressWindow (fr ("Mise à jour de Diligence ") + release.tagName, true, true, 10000, "Annuler"),
              info (std::move (release))
        {
            setStatusMessage (fr ("Connexion à GitHub…"));
        }

        void run() override
        {
            const auto fileName = info.installerName.isNotEmpty()
                                    ? info.installerName
                                    : ("Diligence-Setup-" + info.version + ".exe");
            targetFile = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile (fileName);
            const auto partFile = targetFile.withFileExtension (".exe.part");
            partFile.deleteFile();

            int statusCode = 0;
            auto options = juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inAddress)
                               .withExtraHeaders ("User-Agent: Diligence-Updater")
                               .withConnectionTimeoutMs (10000)
                               .withNumRedirectsToFollow (8)
                               .withStatusCode (&statusCode);

            auto in = juce::URL (info.installerUrl).createInputStream (options);
            if (in == nullptr || (statusCode != 0 && (statusCode < 200 || statusCode >= 300)))
            {
                errorMessage = fr ("Impossible de télécharger l'installateur (HTTP ") + juce::String (statusCode) + ").";
                return;
            }

            auto out = partFile.createOutputStream();
            if (out == nullptr)
            {
                errorMessage = fr ("Impossible d'écrire dans le dossier temporaire.");
                return;
            }

            const juce::int64 total = in->getTotalLength() > 0 ? in->getTotalLength() : info.installerSize;
            juce::int64 received = 0;
            juce::HeapBlock<char> buffer (65536);

            while (! threadShouldExit())
            {
                const int n = in->read (buffer.getData(), 65536);
                if (n <= 0)
                    break;
                if (! out->write (buffer.getData(), (size_t) n))
                {
                    errorMessage = fr ("Erreur d'écriture disque pendant le téléchargement.");
                    return;
                }
                received += n;
                if (total > 0)
                {
                    setProgress ((double) received / (double) total);
                    const double mbGot = (double) received / (1024.0 * 1024.0);
                    const double mbTot = (double) total / (1024.0 * 1024.0);
                    setStatusMessage (fr ("Téléchargement de ") + fileName + " ("
                                      + juce::String (mbGot, 1) + " / " + juce::String (mbTot, 1) + " Mo)…");
                }
                else
                {
                    setProgress (-1.0);
                    setStatusMessage (fr ("Téléchargement de ") + fileName + "…");
                }
            }

            out->flush();
            out.reset();

            if (threadShouldExit())
            {
                partFile.deleteFile();
                cancelled = true;
                return;
            }

            if (received == 0 || (total > 0 && received < total))
            {
                partFile.deleteFile();
                errorMessage = fr ("Téléchargement incomplet.");
                return;
            }

            // Vérification de l'empreinte publiée avec la release avant de lancer quoi que ce soit (#6).
            setProgress (-1.0);
            setStatusMessage (fr ("Vérification de l'installateur…"));
            if (! verifyChecksum (partFile, fileName))
            {
                partFile.deleteFile();
                return;
            }

            targetFile.deleteFile();
            if (! partFile.moveFileTo (targetFile))
            {
                partFile.deleteFile();
                errorMessage = fr ("Impossible de finaliser le fichier d'installation.");
                return;
            }

            succeeded = true;
        }

        bool verifyChecksum (const juce::File& file, const juce::String& fileName)
        {
            if (! isTrustedDownloadUrl (info.checksumsUrl))
            {
                errorMessage = fr ("Cette version ne publie pas d'empreinte SHA-256 : par sécurité, installez-la depuis la page GitHub.");
                return false;
            }

            int statusCode = 0;
            auto options = juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inAddress)
                               .withExtraHeaders ("User-Agent: Diligence-Updater")
                               .withConnectionTimeoutMs (10000)
                               .withNumRedirectsToFollow (8)
                               .withStatusCode (&statusCode);
            auto in = juce::URL (info.checksumsUrl).createInputStream (options);
            if (in == nullptr || (statusCode != 0 && (statusCode < 200 || statusCode >= 300)))
            {
                errorMessage = fr ("Impossible de télécharger l'empreinte SHA-256 de l'installateur.");
                return false;
            }

            const auto expected = findChecksum (in->readEntireStreamAsString(), fileName);
            const auto actual = juce::SHA256 (file).toHexString().toLowerCase();
            if (expected.isEmpty() || expected != actual)
            {
                juce::Logger::writeToLog ("Mise à jour : empreinte refusée pour " + fileName
                                          + " (attendue " + expected + ", obtenue " + actual + ")");
                errorMessage = fr ("L'installateur téléchargé ne correspond pas à l'empreinte publiée : il a été supprimé.");
                return false;
            }
            return true;
        }

        void threadComplete (bool userPressedCancel) override
        {
            if (userPressedCancel || cancelled)
            {
                delete this;
                return;
            }

            if (succeeded && targetFile.existsAsFile())
            {
                juce::Logger::writeToLog (fr ("Mise à jour : lancement de ") + targetFile.getFullPathName());
                if (targetFile.startAsProcess ("/SP- /CLOSEAPPLICATIONS"))
                {
                    if (auto* app = juce::JUCEApplication::getInstance())
                        app->systemRequestedQuit();
                }
                else
                {
                    juce::AlertWindow::showMessageBoxAsync (
                        juce::MessageBoxIconType::WarningIcon,
                        fr ("Mise à jour de Diligence"),
                        fr ("Le téléchargement est terminé mais l'installateur n'a pas pu être lancé automatiquement.\n\nFichier : ")
                            + targetFile.getFullPathName());
                }
            }
            else
            {
                const auto url = info.releaseUrl.isNotEmpty() ? info.releaseUrl : juce::String (releasesFallbackUrl);
                juce::AlertWindow::showOkCancelBox (
                    juce::MessageBoxIconType::WarningIcon,
                    fr ("Échec du téléchargement"),
                    (errorMessage.isNotEmpty() ? errorMessage : fr ("Le téléchargement de la mise à jour a échoué."))
                        + fr ("\n\nVoulez-vous ouvrir la page de téléchargement dans votre navigateur ?"),
                    fr ("Ouvrir dans le navigateur"),
                    "Fermer",
                    nullptr,
                    juce::ModalCallbackFunction::create ([url] (int r)
                    {
                        if (r != 0)
                            juce::URL (url).launchInDefaultBrowser();
                    }));
            }

            delete this;
        }

    private:
        ReleaseInfo info;
        juce::File targetFile;
        juce::String errorMessage;
        bool succeeded = false;
        bool cancelled = false;
    };
}

void downloadAndInstall (const ReleaseInfo& info)
{
    // Version portable : pas d'installateur à lancer, on ouvre la page de la version (archive .zip à décompresser).
    if (info.installerUrl.isEmpty() || AppInfo::isPortable())
    {
        const auto url = info.releaseUrl.isNotEmpty() ? info.releaseUrl : juce::String (releasesFallbackUrl);
        juce::URL (url).launchInDefaultBrowser();
        return;
    }

    auto* downloader = new InstallerDownloader (info);
    downloader->launchThread();
}

void promptUpdate (const ReleaseInfo& info,
                   const juce::String& currentVersion,
                   std::function<void (const juce::String&)> onSkipVersion)
{
    juce::String msg;
    msg << fr ("Une nouvelle version de Diligence est disponible !\n\n")
        << fr ("Version installée : v") << currentVersion << "\n"
        << fr ("Nouvelle version : ") << info.tagName;

    if (const auto summary = summariseNotes (info.notes); summary.isNotEmpty())
        msg << "\n\n" << summary;

    msg << fr ("\n\nDiligence va télécharger l'installateur, le lancer et se fermer automatiquement pour appliquer la mise à jour.");

    auto options = juce::MessageBoxOptions()
                       .withIconType (juce::MessageBoxIconType::InfoIcon)
                       .withTitle (fr ("Mise à jour disponible — Diligence ") + info.tagName)
                       .withMessage (msg)
                       .withButton (fr ("Installer la mise à jour"))
                       .withButton (fr ("Ignorer cette version"))
                       .withButton ("Plus tard");

    juce::AlertWindow::showAsync (options, [info, skip = std::move (onSkipVersion)] (int result)
    {
        if (result == 1)
            downloadAndInstall (info);
        else if (result == 2 && skip != nullptr)
            skip (info.version);
    });
}

#endif

} // namespace diligence::AutoUpdater
