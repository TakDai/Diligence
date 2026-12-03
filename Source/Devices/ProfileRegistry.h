#pragma once

#include "DeviceProfile.h"

namespace diligence
{

/**
    Profils d'interfaces audio : ceux intégrés à Diligence, puis les fichiers JSON de `profiles/`
    (installés avec l'application) et de `%APPDATA%\Diligence\profiles` (profils personnels).

    Un fichier qui reprend l'identifiant d'un profil existant le remplace : la communauté peut
    corriger un profil sans recompiler. Format : voir profiles/README.md.
*/
class ProfileRegistry
{
public:
    /** Registre de l'application (profils intégrés + dossiers par défaut chargés au premier appel). */
    static ProfileRegistry& get();

    /** Lit un profil depuis son JSON. Renvoie faux et explique l'erreur en français si le profil est invalide. */
    static bool parse (const juce::var& json, DeviceProfile& out, juce::String& error);

    /** JSON d'un profil, au format des fichiers de profiles/ (pour exporter celui de son interface). */
    static juce::var toJson (const DeviceProfile& profile);

    /** Ajoute un profil ; un profil de même identifiant est remplacé. */
    void add (const DeviceProfile& profile);

    /** Charge tous les *.json d'un dossier et de ses sous-dossiers (sauf ceux qui commencent par « _ »).
        Renvoie le nombre de profils chargés ; les erreurs (fichier : raison) sont ajoutées à `errors`. */
    int loadFolder (const juce::File& folder, juce::StringArray& errors);

    /** Profil dont un des noms de pilote correspond à `deviceName`, ou nullptr. Le dernier ajouté gagne. */
    const DeviceProfile* findForDevice (const juce::String& deviceName) const;

    const DeviceProfile* findById (const juce::String& id) const;
    const juce::Array<DeviceProfile>& getAll() const noexcept { return profiles; }

    /** Dossiers lus au démarrage : <dossier de l'exe>/profiles puis %APPDATA%/Diligence/profiles. */
    static juce::Array<juce::File> defaultFolders();

private:
    juce::Array<DeviceProfile> profiles;
};

} // namespace diligence
