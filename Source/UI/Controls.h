#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "../Core/Parameter.h"
#include "../Midi/MidiMapper.h"

namespace diligence
{

struct ThemePreset
{
    const char* id;
    const char* name;
    bool isLight;
    juce::uint32 background, panel, panelLight, raised, bloc, border, dashedBorder;
    juce::uint32 text, textDim, lcd, lcdBack;
    juce::uint32 accent, accentInk, mute, solo, on, learn;
    juce::uint32 mic, line, bus, ext, master, output;
};

namespace Colours
{
    // Palette active (mise à jour par applyTheme)
    inline juce::Colour background   { 0xff121417 };
    inline juce::Colour panel        { 0xff1a1d22 };
    inline juce::Colour panelLight   { 0xff22262d };
    inline juce::Colour raised       { 0xff2c313a };
    inline juce::Colour bloc         { 0xff323946 };
    inline juce::Colour border       { 0xff363c47 };
    inline juce::Colour dashedBorder { 0xff5a6375 };
    inline juce::Colour text         { 0xffedf0f5 };
    inline juce::Colour textDim      { 0xff939cad };

    inline juce::Colour lcd          { 0xffffa94d };
    inline juce::Colour lcdBack      { 0xff0d0f12 };

    inline juce::Colour accent       { 0xff5aa9e6 };
    inline juce::Colour accentInk    { 0xff7cc6fe };
    inline juce::Colour mute         { 0xffff5c6c };
    inline juce::Colour solo         { 0xffffc857 };
    inline juce::Colour on           { 0xff4cd98b };
    inline juce::Colour learn        { 0xffc77dff };

    inline juce::Colour mic          { 0xff5aa9e6 };
    inline juce::Colour line         { 0xff38d9a9 };
    inline juce::Colour bus          { 0xffffa94d };
    inline juce::Colour ext          { 0xffb197fc };
    inline juce::Colour master       { 0xffff6b6b };
    inline juce::Colour output       { 0xff69db7c };

    /** Liste des 12 thèmes intégrés. */
    const std::vector<ThemePreset>& themes();
    const ThemePreset& findTheme (const juce::String& id);
    /** Applique un thème par son identifiant (ex. "anthracite", "sunset-pastel", "seeworld-nuit"…). */
    void applyTheme (const juce::String& themeId);
    /** Alias compatibilité (false = thème sombre par défaut, true = thème clair). */
    inline void applyTheme (bool light) { applyTheme (light ? "studio-clair" : "anthracite"); }
}

/** Fond uni pour les panneaux. */
void paintTexture (juce::Graphics& g, juce::Rectangle<int> area, juce::Colour base = Colours::background);

/** Cadre de section moderne : coins arrondis 10 px, bordure fine nette et filet d'accent sous le titre. */
void paintSectionFrame (juce::Graphics& g, juce::Rectangle<int> area, const juce::String& title);

/** Logo géométrique officiel de Diligence (3 faders dans un carré arrondi). */
void drawDiligenceLogo (juce::Graphics& g, juce::Rectangle<float> bounds, juce::Colour strokeColour, juce::Colour accentColour);

class DiligenceLookAndFeel : public juce::LookAndFeel_V4
{
public:
    DiligenceLookAndFeel();
    void refreshColours();

    juce::Typeface::Ptr getTypefaceForFont (const juce::Font&) override;
    void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float pos, float minPos, float maxPos,
                           juce::Slider::SliderStyle, juce::Slider&) override;
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float startAngle, float endAngle,
                           juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour& bg, bool over, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool over, bool down) override;
    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    juce::Label* createSliderTextBox (juce::Slider&) override;
    juce::Slider::SliderLayout getSliderLayout (juce::Slider&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool over, bool down) override;
    void drawPopupMenuBackground (juce::Graphics&, int w, int h) override;
    juce::Font getPopupMenuFont() override;
    void getIdealPopupMenuItemSize (const juce::String& text, bool isSeparator, int standardMenuItemHeight,
                                    int& idealWidth, int& idealHeight) override;
    void drawScrollbar (juce::Graphics&, juce::ScrollBar&, int x, int y, int w, int h, bool vertical,
                        int thumbStart, int thumbSize, bool over, bool down) override;
    int getDefaultScrollbarWidth() override { return 10; }

private:
    juce::Typeface::Ptr regularTypeface, boldTypeface;
};

/** Marque un slider rotatif comme bipolaire (arc depuis le centre : pan, gain d'EQ). */
inline void setBipolar (juce::Slider& s, bool b = true) { s.getProperties().set ("bipolar", b); }

/** Couleur du capuchon d'un fader (rouge pour le Master, comme sur une console). */
inline void setCapColour (juce::Slider& s, juce::Colour c) { s.getProperties().set ("cap", (juce::int64) c.getARGB()); }

/** Couleur de groupe d'un composant (barre de couleur, arc des potards). */
inline void setGroupColour (juce::Slider& s, juce::Colour c) { s.setColour (juce::Slider::rotarySliderFillColourId, c); s.setColour (juce::Slider::trackColourId, c); }

/** Menu clic droit commun : MIDI Learn / Oublier / Valeur par défaut. */
void showParameterMenu (juce::Component& target, Parameter& p, MidiMapper& midi);

/** Une seule horloge à 30 Hz pour tous les contrôles liés à un paramètre, au lieu d'un Timer chacun
    (des centaines sur la console) ; les contrôles cachés (autre onglet) ne font rien. */
class UiTicker : private juce::Timer
{
public:
    struct Client
    {
        Client();
        virtual ~Client();
        virtual void tick() = 0;
    };

private:
    UiTicker() = default;
    void timerCallback() override;
    juce::Array<Client*> clients;
    bool ticking = false;
};

/** Préférences de l'interface propres à ce PC (taille d'affichage, thème, fenêtre, animations), à part de la session :
    %APPDATA%\Diligence\interface.settings */
namespace UiPrefs
{
    juce::PropertiesFile& props();
    /** Taille d'affichage choisie : 0 = automatique (d'après l'écran), sinon 0.75 à 1.5. */
    double getScaleChoice();
    void setScaleChoice (double choice);
    /** Échelle réellement appliquée à la fenêtre principale. */
    double getScale();
    /** Échelle automatique pour l'écran principal. */
    double getAutoScale();
    /** Tailles proposées (menu et Ctrl + / Ctrl -). */
    const juce::Array<double>& scaleSteps();
    bool animationsEnabled();
    void setAnimationsEnabled (bool);
    /** Identifiant du thème actif (parmi Colours::themes()). */
    juce::String themeId();
    void setThemeId (const juce::String& id);
    bool isLightTheme();
    void setLightTheme (bool light);
    /** Langue de l'interface : "auto" (celle de Windows), "fr" ou "en". Appliquée au prochain démarrage. */
    juce::String languageChoice();
    void setLanguageChoice (const juce::String& code);
    /** Prévenu quand l'échelle, le thème ou les animations changent. */
    juce::ChangeBroadcaster& changes();
}

/** Une valeur qui glisse vers sa cible (sortie douce), cadencée par l'écran et seulement pendant le mouvement :
    rien ne tourne au repos, et le thread audio n'est jamais concerné. Sans animations : saut direct. */
class Tween
{
public:
    Tween (juce::Component& owner, std::function<void()> onFrame, double durationMs = 180.0);
    void animateTo (float target);
    void jumpTo (float v);
    float value() const noexcept   { return current; }
    float target() const noexcept  { return to; }
    bool isMoving() const noexcept { return moving; }

private:
    void frame();
    juce::Component& owner;
    std::function<void()> onFrame;
    double duration, startMs = 0.0;
    float from = 0.0f, to = 0.0f, current = 0.0f;
    bool moving = false;
    std::unique_ptr<juce::VBlankAttachment> vblank;
};

/** Filet de l'onglet actif qui glisse d'un onglet à l'autre (barres d'onglets « nav » et menus « sidenav »).
    Le propriétaire appelle update() quand l'onglet change ou dans resized(), et paint() dans paintOverChildren(). */
class NavIndicator
{
public:
    NavIndicator (juce::Component& owner, bool sideMenu);
    void setButtons (juce::Array<juce::Button*> buttons);
    void update (bool animate = true);
    void paint (juce::Graphics& g);

private:
    juce::Rectangle<float> targetFor (juce::Button& b) const;
    juce::Component& owner;
    bool side;
    juce::Array<juce::Component::SafePointer<juce::Button>> buttons;
    juce::Rectangle<float> fromRect, toRect, shown;
    Tween tween;
};

/** Slider lié à un Parameter (rafraîchi à 30 Hz pour refléter le MIDI). */
class ParamSlider : public juce::Slider, private UiTicker::Client
{
public:
    ParamSlider (MidiMapper& midiIn, juce::Slider::SliderStyle style);

    void setParameter (Parameter* p);
    Parameter* getParameter() const noexcept { return param; }

    void mouseDown (const juce::MouseEvent& e) override;
    juce::String getTextFromValue (double v) override;
    void paint (juce::Graphics& g) override;

private:
    void tick() override;

    MidiMapper& midi;
    Parameter* param = nullptr;
};

/** Bouton on/off lié à un Parameter. */
class ParamButton : public juce::TextButton, private UiTicker::Client
{
public:
    ParamButton (MidiMapper& midiIn, const juce::String& label, juce::Colour onColour);

    void setParameter (Parameter* p);
    void mouseDown (const juce::MouseEvent& e) override;
    void paintOverChildren (juce::Graphics& g) override;

private:
    using juce::TextButton::clicked;
    void clicked (const juce::ModifierKeys& mods) override;
    void tick() override;

    MidiMapper& midi;
    Parameter* param = nullptr;
};

/** Vu-mètre vertical avec retombée et maintien de crête. */
class LevelMeter : public juce::Component, public juce::SettableTooltipClient
{
public:
    LevelMeter()  { setOpaque (true); }   // peint tout son rectangle : le parent n'est pas repeint à chaque image
    /** Appeler à intervalle régulier avec la crête linéaire mesurée (ne repeint que si l'affichage change). */
    void pushPeak (float linearPeak);
    void setMuted (bool m) { if (muted != m) { muted = m; repaint(); } }
    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent&) override { clip = false; repaint(); }   // clic = effacer le témoin de saturation

    /** Mode réduction de gain (barre qui descend depuis le haut). */
    bool gainReductionMode = false;
    void setGainReductionDb (float db)
    {
        const auto l = juce::jlimit (0.0f, 1.0f, -db / 24.0f);
        if (std::abs (l - level) * (float) getHeight() >= 1.0f) { level = l; repaint(); }
    }

private:
    float level = 0.0f, hold = 0.0f;
    int holdFrames = 0;
    bool clip = false, muted = false;
    int shownLit = -1, shownHold = -1;
    bool shownClip = false;
    int segments() const;
};

} // namespace diligence
