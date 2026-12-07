#include "Tray.h"
#include "Controls.h"

namespace diligence
{

namespace
{
    std::function<void()> hideHook;
    AppCore* trayCore = nullptr;

   #if JUCE_WINDOWS
    const char* runKey = "HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Run\\Diligence";
   #endif
}

//==============================================================================
TrayIcon::TrayIcon (std::function<void()> s, std::function<void()> h, std::function<bool()> shown)
    : show (std::move (s)), hide (std::move (h)), isShown (std::move (shown))
{
    const auto img = createIconImage (32);
    setIconImage (img, img);
    setIconTooltip ("Diligence");
}

juce::Image TrayIcon::createIconImage (int size)
{
    // même marque que le logo de la barre du haut : carré ambre et trois barres
    juce::Image img (juce::Image::ARGB, size, size, true);
    juce::Graphics g (img);
    const auto s = (float) size;
    g.setColour (Colours::lcd);
    g.fillRoundedRectangle (0.0f, 0.0f, s, s, s * 0.12f);
    g.setColour (juce::Colours::black.withAlpha (0.75f));
    for (int i = 0; i < 3; ++i)
    {
        const float hgt = s * (0.35f + 0.2f * (float) ((i + 1) % 3));
        g.fillRect (s * 0.22f + (float) i * s * 0.22f, s * 0.5f - hgt * 0.5f, s * 0.12f, hgt);
    }
    return img;
}

void TrayIcon::mouseDown (const juce::MouseEvent& e)
{
    if (! e.mods.isPopupMenu())
    {
        if (isShown()) hide(); else show();
        return;
    }

    juce::PopupMenu m;
    m.addSectionHeader (fr ("Diligence"));
    m.addItem (fr ("Ouvrir Diligence"), [this] { show(); });
    m.addItem (fr ("Cacher la fenêtre (le son continue)"), isShown(), false, [this] { hide(); });
    m.addSeparator();
    const bool autoStart = Tray::isStartWithWindows();
    m.addItem (fr ("Démarrer avec Windows"), true, autoStart, [autoStart] { Tray::setStartWithWindows (! autoStart); });
    m.addSeparator();
    m.addItem (fr ("Quitter Diligence"), [] { juce::JUCEApplication::getInstance()->systemRequestedQuit(); });

    // sous Windows, le menu d'une icône de notification ne se ferme correctement que si l'appli est au premier plan
    juce::Process::makeForegroundProcess();
    m.showMenuAsync (juce::PopupMenu::Options().withMousePosition());
}

//==============================================================================
namespace Tray
{

void install (std::function<void()> h, AppCore* c)
{
    hideHook = std::move (h);
    trayCore = c;
}

void minimiseRequested (juce::Component& comp)
{
    if (hideHook && trayCore != nullptr && trayCore->isTrayOnMinimise())
    {
        hideHook();
        return;
    }
    if (auto* w = comp.getTopLevelComponent())
        if (auto* peer = w->getPeer())
            peer->setMinimised (true);
}

void closeRequested()
{
    if (hideHook && trayCore != nullptr && trayCore->isTrayOnClose())
        hideHook();
    else
        juce::JUCEApplication::getInstance()->systemRequestedQuit();
}

bool isStartWithWindows()
{
   #if JUCE_WINDOWS
    return juce::WindowsRegistry::valueExists (runKey);
   #else
    return false;
   #endif
}

void setStartWithWindows (bool on)
{
   #if JUCE_WINDOWS
    const char* approvedKey = "HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StartupApproved\\Run\\Diligence";
    if (on)
    {
        const auto exe = juce::File::getSpecialLocation (juce::File::currentExecutableFile).getFullPathName();
        juce::WindowsRegistry::setValue (runKey, "\"" + exe + "\" " + startHiddenArg);
        // Supprime un éventuel drapeau « désactivé » hérité dans le Gestionnaire des tâches Windows
        if (juce::WindowsRegistry::valueExists (approvedKey))
            juce::WindowsRegistry::deleteValue (approvedKey);
    }
    else
    {
        juce::WindowsRegistry::deleteValue (runKey);
    }
   #else
    juce::ignoreUnused (on);
   #endif
}

void refreshStartWithWindows()
{
   #if JUCE_WINDOWS
    if (isStartWithWindows())
        setStartWithWindows (true);
   #endif
}

} // namespace Tray
} // namespace diligence
