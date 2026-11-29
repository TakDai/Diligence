#pragma once

#include <juce_core/juce_core.h>
#include <functional>
#include "MatrixModel.h"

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

    /** Fichier de config de l'édition installée (%APPDATA%\VBAudioMatrixCoconut_Default.xml), vide si introuvable. */
    juce::File configFile();
    /** Corrections que Diligence apporte à cette config : commandes VBAN-TEXT actives sur 127.0.0.1,
        interface audio physique retirée (elle appartient à Diligence), horloge interne maître. */
    juce::String fixConfigForDiligence (const juce::String& xmlText);
    /** Fréquence que l'horloge interne de VB-Matrix doit prendre (celle de Diligence). */
    void setClockRate (int sampleRate);
    /** Sortie Windows (nom WASAPI, ex. « Haut-parleurs (US-16x08) ») qui sert de maître d'horloge à VB-Matrix, en WDM
        partagé. Vide = horloge interne (qui, constaté, ne fait rien transiter). */
    void setClockMaster (const juce::String& wdmOutputName);
    /** Vrai si la config écrite sur le disque diffère de ce que Diligence attend (fréquence, commandes, maître). */
    bool configNeedsFix();
    /** Ferme VB-Matrix (proprement s'il est à Diligence) pour qu'un start(true) puisse corriger sa config. Lent : hors fil de l'interface. */
    void closeForRestart();

    /** Écrit dans le texte de la config la grille de Diligence : tous les <Point> remplacés, slots en ligne / hors ligne. */
    juce::String withPatch (const juce::String& xmlText, const MatrixModel& model);
    /** Fournie par Diligence : appliquée à la config avant chaque lancement du moteur (s'il n'est pas déjà ouvert). */
    void setConfigEditor (std::function<juce::String (const juce::String&)> editor);

    /** Ferme le moteur si c'est Diligence qui l'a lancé. */
    void stopIfOwned();

    /** Texte d'état pour l'interface (« lancé par Diligence », « déjà ouvert », « non installé »…). */
    juce::String describe();
}

} // namespace diligence
