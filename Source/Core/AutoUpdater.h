#pragma once

#include <juce_core/juce_core.h>
#include <functional>

namespace diligence
{

/**
    Vérification et installation des mises à jour depuis les GitHub Releases de Diligence.
    - Requête HTTPS asynchrone (jamais bloquante pour l'audio ni le démarrage).
    - Propose la mise à jour à l'ouverture si une version plus récente est disponible.
    - Télécharge l'installateur Windows avec barre de progression, le lance et ferme Diligence proprement.
*/
namespace AutoUpdater
{
    struct ReleaseInfo
    {
        juce::String version;        // ex. "0.20.3"
        juce::String tagName;        // ex. "v0.20.3"
        juce::String notes;          // corps Markdown de la release
        juce::String releaseUrl;     // page GitHub de la release
        juce::String installerName;  // ex. "Diligence-Setup-0.20.3.exe"
        juce::String installerUrl;   // lien direct de téléchargement de l'installateur
        juce::int64  installerSize = 0;
        juce::String checksumsUrl;   // fichier SHA256SUMS de la release (obligatoire pour installer)
    };

    /** Vrai seulement pour un fichier publié dans les releases du dépôt officiel (HTTPS, github.com). */
    bool isTrustedDownloadUrl (const juce::String& url);

    /** Empreinte SHA-256 (hexadécimal minuscule) de `fileName` dans un fichier SHA256SUMS, ou vide. */
    juce::String findChecksum (const juce::String& sha256sums, const juce::String& fileName);

    /**
        Compare deux versions sémantiques (accepte un préfixe 'v', ex. "v0.20.3" > "0.20.2").
        Une version stable passe avant ses pré-versions : "1.0.0" > "1.0.0-beta.3" > "1.0.0-beta.2".
    */
    bool isNewerVersion (const juce::String& candidate, const juce::String& current);

    /** Extrait les informations d'une release depuis le JSON de l'API GitHub Releases. */
    bool parseReleaseJson (const juce::String& jsonText, ReleaseInfo& out);

    /** Canal de mise à jour : Stable (versions publiées) ou Bêta (pré-versions comprises, tags « vX.Y.Z-beta.N »). */
    enum class Channel { stable = 0, beta = 1 };
    juce::String channelName (Channel);

    /**
        Choisit dans le JSON de l'API GitHub « liste des releases » la version la plus récente
        (brouillons ignorés, pré-versions seulement si includePrereleases).
    */
    bool parseReleaseListJson (const juce::String& jsonText, bool includePrereleases, ReleaseInfo& out);

    /** Interroge GitHub Releases en arrière-plan et appelle `callback` sur le fil message. */
    void checkAsync (const juce::String& currentVersion, Channel channel,
                     std::function<void (bool ok, bool hasUpdate, const ReleaseInfo& info, const juce::String& error)> callback);

    /** Canal stable. */
    void checkAsync (const juce::String& currentVersion,
                     std::function<void (bool ok, bool hasUpdate, const ReleaseInfo& info, const juce::String& error)> callback);

   #if JUCE_MODULE_AVAILABLE_juce_gui_basics
    /** Affiche la boîte de dialogue proposant d'installer la mise à jour, de reporter ou d'ignorer cette version. */
    void promptUpdate (const ReleaseInfo& info,
                       const juce::String& currentVersion,
                       std::function<void (const juce::String&)> onSkipVersion = {});

    /** Télécharge l'installateur avec une fenêtre de progression, le lance et demande la fermeture de Diligence. */
    void downloadAndInstall (const ReleaseInfo& info);
   #endif
}

} // namespace diligence
