#pragma once

#include <juce_gui_extra/juce_gui_extra.h>
#include "../Core/AppCore.h"

namespace diligence
{

/**
    Icône de Diligence dans la zone de notification de Windows (en bas à droite, près de l'horloge).
    Clic gauche = ouvrir / cacher la fenêtre ; clic droit = menu (Ouvrir, Démarrer avec Windows, Quitter).
    Le son continue quand la fenêtre est cachée.
*/
class TrayIcon : public juce::SystemTrayIconComponent
{
public:
    TrayIcon (std::function<void()> showWindow, std::function<void()> hideWindow, std::function<bool()> isWindowShown);

    void mouseDown (const juce::MouseEvent& e) override;

    static juce::Image createIconImage (int size);

private:
    std::function<void()> show, hide;
    std::function<bool()> isShown;
};

/** Ce que font les boutons « réduire » et « fermer » de la barre du haut (réglé par Main). */
namespace Tray
{
    /** Bouton « réduire » : vers la zone de notification si l'option est active, sinon dans la barre des tâches. */
    void minimiseRequested (juce::Component& anyComponentOfWindow);
    /** Bouton « fermer » : vers la zone de notification si l'option est active, sinon quitter. */
    void closeRequested();

    /** Branché par Main : cacher la fenêtre (icône seule) et lire les options. */
    void install (std::function<void()> hideWindow, AppCore* core);

    /** Démarrage avec Windows (clé Run de l'utilisateur, lance « Diligence.exe --tray »). */
    bool isStartWithWindows();
    void setStartWithWindows (bool on);
    /** Si le démarrage avec Windows est activé, met à jour le chemin vers l'exécutable actuel et réactive StartupApproved. */
    void refreshStartWithWindows();

    /** Argument de ligne de commande pour démarrer caché. */
    inline const char* startHiddenArg = "--tray";
}

} // namespace diligence
