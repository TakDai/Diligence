#pragma once

#include "Controls.h"
#include "FxView.h"
#include "../Core/AppCore.h"

namespace diligence
{

/** Configurations nommées : petites boîtes de dialogue et menu rapide (barre du haut), partagés avec Paramètres → Session. */
namespace Configs
{
    /** Demande un texte (nom d'une configuration) ; onOk reçoit le texte saisi. */
    inline void askText (const juce::String& title, const juce::String& message, const juce::String& initial,
                         const juce::String& okLabel, std::function<void (const juce::String&)> onOk)
    {
        auto* w = new juce::AlertWindow (title, message, juce::MessageBoxIconType::NoIcon);
        w->addTextEditor ("name", initial);
        w->addButton (okLabel, 1, juce::KeyPress (juce::KeyPress::returnKey));
        w->addButton ("Annuler", 0, juce::KeyPress (juce::KeyPress::escapeKey));
        if (auto* ed = w->getTextEditor ("name"))
            ed->setSelectAllWhenFocused (true);
        w->enterModalState (true, juce::ModalCallbackFunction::create ([w, onOk] (int result)
        {
            if (result == 1 && onOk)
                if (auto* ed = w->getTextEditor ("name"); ed != nullptr && ed->getText().trim().isNotEmpty())
                    onOk (ed->getText().trim());
        }), true);
        // le champ prend le clavier une fois la boîte affichée : on tape le nom directement
        juce::Component::SafePointer<juce::AlertWindow> safe (w);
        juce::Timer::callAfterDelay (60, [safe]
        {
            if (safe != nullptr)
                if (auto* ed = safe->getTextEditor ("name"))
                    ed->grabKeyboardFocus();
        });
    }

    inline void confirm (const juce::String& title, const juce::String& message, const juce::String& okLabel,
                         std::function<void()> onOk)
    {
        juce::AlertWindow::showAsync (juce::MessageBoxOptions()
                                          .withIconType (juce::MessageBoxIconType::QuestionIcon)
                                          .withTitle (title)
                                          .withMessage (message)
                                          .withButton (okLabel)
                                          .withButton ("Annuler"),
                                      [onOk] (int r) { if (r == 1 && onOk) onOk(); });
    }

    inline void showError (const juce::String& err)
    {
        if (err.isNotEmpty())
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Configuration", err);
    }

    inline void load (AppCore& core, const juce::File& f)
    {
        FxWindow::closeAll();   // les fenêtres d'effets visent les plugins qui vont être remplacés
        showError (core.loadConfig (f));
    }

    /** Enregistre sous un nouveau nom (demande le nom, confirme avant de remplacer). */
    inline void saveAs (AppCore& core, std::function<void()> done = {})
    {
        askText ("Nouvelle configuration",
                 fr ("Nom de la configuration (console, effets, grille, VB-Matrix, applis, liens MIDI) :"),
                 core.getCurrentConfigName().isNotEmpty() ? core.getCurrentConfigName() + " 2" : fr ("Ma config"),
                 "Enregistrer", [&core, done] (const juce::String& name)
        {
            auto doSave = [&core, name, done] { showError (core.saveConfig (name)); if (done) done(); };
            if (core.configFileFor (name).existsAsFile())
                confirm ("Configuration", fr ("« ") + name + fr (" » existe déjà. La remplacer par l'état actuel ?"), "Remplacer", doSave);
            else
                doSave();
        });
    }

    /** Menu rapide : rappeler une configuration, enregistrer, gérer. */
    inline void showMenu (AppCore& core, juce::Rectangle<int> screenArea, std::function<void()> openManager)
    {
        juce::PopupMenu m;
        const auto files = core.listConfigs();
        const auto current = core.getCurrentConfigName();
        m.addSectionHeader (files.isEmpty() ? fr ("Aucune configuration enregistrée") : juce::String ("Charger une configuration"));
        for (int i = 0; i < files.size(); ++i)
            m.addItem (100 + i, AppCore::configNameOf (files[i]), true, AppCore::configNameOf (files[i]) == current);
        m.addSeparator();
        if (current.isNotEmpty() && core.configFileFor (current).existsAsFile())
            m.addItem (1, fr ("Enregistrer « ") + current + fr (" » (remplacer par l'état actuel)"));
        m.addItem (2, fr ("Enregistrer comme nouvelle configuration…"));
        m.addSeparator();
        m.addItem (3, fr ("Gérer les configurations…"));
        m.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (screenArea),
                         [&core, files, current, openManager] (int r)
        {
            if (r >= 100 && r - 100 < files.size())   load (core, files[r - 100]);
            else if (r == 1)                          showError (core.saveConfig (current));
            else if (r == 2)                          saveAs (core);
            else if (r == 3 && openManager)           openManager();
        });
    }
}

} // namespace diligence
