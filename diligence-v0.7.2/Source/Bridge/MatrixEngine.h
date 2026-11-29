#pragma once

#include <juce_core/juce_core.h>
#include <functional>

namespace diligence
{

/**
    Moteur VB-Matrix (Coconut) piloté par Diligence, pour ne jamais avoir à l'ouvrir soi-même :
      - au démarrage, lance vbaudiomatrix.exe sans fenêtre s'il ne tourne pas (sans lui, les VAIO sont muets) ;
      - relie chaque « VBMatrix In n » à « VBMatrix Out n » par VBAN-TEXT (127.0.0.1:6980, flux « Command1 ») ;
      - à la fermeture de Diligence, ferme le moteur s'il l'a lancé lui-même.
    Ailleurs que sous Windows, tout est sans effet.
*/
namespace MatrixEngine
{
    /** Chemin de vbaudiomatrix.exe (dossier VB\VBAudioMatrix de Program Files), vide si VB-Matrix n'est pas installé. */
    juce::File findExecutable();
    bool isInstalled();
    bool isRunning();

    /** Lance le moteur caché s'il ne tourne pas, puis (en arrière-plan) cache sa fenêtre et envoie le patch In n → Out n.
        Renvoie un message d'erreur, vide si tout va bien. */
    juce::String start (bool sendLoopbackPatch);

    /** Commandes du patch (une par paquet VBAN-TEXT), fournies par Diligence ; envoyées après chaque lancement. */
    void setPatchProvider (std::function<juce::StringArray()> provider);
    void sendPatch();

    /** Commande VBAN-TEXT brute vers le moteur local (ex. « Slot(VAIO1).Online = 1; »). */
    bool sendCommand (const juce::String& text);

    /** Ferme le moteur si c'est Diligence qui l'a lancé. */
    void stopIfOwned();

    /** Texte d'état pour l'interface (« lancé par Diligence », « déjà ouvert », « non installé »…). */
    juce::String describe();
}

} // namespace diligence
