#include "AppsView.h"
#include "../Bridge/AppCapture.h"
#include "../Bridge/MatrixEngine.h"

namespace diligence
{

namespace
{
    constexpr int rowH = 34, headerH = 132;
}

//==============================================================================
VbGrid::VbGrid (AppCore& c) : core (c)
{
    for (int i = 0; i < AppCore::numVb; ++i)
    {
        for (int side = 0; side < 2; ++side)
        {
            auto* l = (side == 0 ? inLabels : outLabels).add (new juce::Label());
            l->setEditable (false, true, false);
            l->setFont (juce::FontOptions (13.0f, juce::Font::bold));
            l->setColour (juce::Label::textColourId, Colours::text);
            l->setJustificationType (side == 0 ? juce::Justification::centredLeft : juce::Justification::centred);
            l->setTooltip (fr ("Double-clic pour renommer (vide = nom d'origine)"));
            l->onTextChange = [this, l, i, side]
            {
                const auto t = l->getText().trim();
                const auto base = (side == 0 ? "VBMatrix In " : "VBMatrix Out ") + juce::String (i + 1);
                const auto name = (t == base || t.startsWith (base)) ? juce::String() : t;
                if (side == 0) core.setVbInName (i, name); else core.setVbOutName (i, name);
                refreshNames();
            };
            addAndMakeVisible (l);
        }
    }
    refreshNames();
}

void VbGrid::refreshNames()
{
    for (int i = 0; i < AppCore::numVb; ++i)
    {
        const auto inN = core.getVbInName (i), outN = core.getVbOutName (i);
        inLabels[i]->setText (inN.isEmpty() ? "VBMatrix In " + juce::String (i + 1) : inN, juce::dontSendNotification);
        outLabels[i]->setText (outN.isEmpty() ? "Out " + juce::String (i + 1) : outN, juce::dontSendNotification);
    }
    repaint();
}

void VbGrid::resized()
{
    for (int i = 0; i < AppCore::numVb; ++i)
    {
        inLabels[i]->setBounds (12, headH + i * cellH + 1, nameW - 20, 18);
        outLabels[i]->setBounds (nameW + i * cellW + 2, 6, cellW - 4, 22);
    }
}

juce::Point<int> VbGrid::cellAt (juce::Point<int> p) const
{
    if (p.x < nameW || p.y < headH) return { -1, -1 };
    const int o = (p.x - nameW) / cellW, i = (p.y - headH) / cellH;
    if (o >= AppCore::numVb || i >= AppCore::numVb) return { -1, -1 };
    return { o, i };
}

void VbGrid::paint (juce::Graphics& g)
{
    g.setColour (Colours::panel);
    g.fillRect (getLocalBounds());

    // en-têtes
    g.setColour (Colours::textDim);
    g.setFont (juce::FontOptions (11.0f));
    g.drawText (fr ("IN (applis) ↓      OUT (micros) →"), 12, 32, nameW - 14, 20, juce::Justification::centredLeft);
    for (int o = 0; o < AppCore::numVb; ++o)
        if (core.getVbOutName (o).isNotEmpty())
            g.drawText ("Out " + juce::String (o + 1), nameW + o * cellW, 30, cellW, 18, juce::Justification::centred);

    for (int i = 0; i < AppCore::numVb; ++i)
    {
        const int y = headH + i * cellH;
        g.setColour (i % 2 == 0 ? Colours::panelLight : Colours::panel.brighter (0.04f));
        g.fillRect (0, y, getWidth(), cellH - 1);
        g.setColour (Colours::ext);
        g.fillRect (0, y, 4, cellH - 1);

        // applis envoyées sur ce In
        auto apps = core.appsOnOutput (core.getExtOutDevice (i));
        g.setColour (Colours::textDim);
        g.setFont (juce::FontOptions (10.5f));
        const auto sub = core.getVbInName (i).isNotEmpty() ? "In " + juce::String (i + 1) + (apps.isEmpty() ? juce::String() : "  ·  ")
                                                           : juce::String();
        g.drawText (sub + apps.joinIntoString (", "), 12, y + 18, nameW - 20, 14, juce::Justification::centredLeft, true);

        for (int o = 0; o < AppCore::numVb; ++o)
        {
            auto cell = juce::Rectangle<int> (nameW + o * cellW, y, cellW, cellH - 1);
            const bool on = core.isVbPatched (i, o);
            const bool hov = hover == juce::Point<int> (o, i);
            g.setColour (Colours::border.withAlpha (0.6f));
            g.drawRect (cell);
            auto dot = cell.withSizeKeepingCentre (22, 22).toFloat();
            if (on)
            {
                g.setColour (Colours::lcd);
                g.fillRoundedRectangle (dot, 4.0f);
                g.setColour (Colours::lcdBack);
                g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
                g.drawText ("0", dot, juce::Justification::centred);
            }
            else
            {
                g.setColour (hov ? Colours::lcd.withAlpha (0.5f) : Colours::raised);
                g.drawRoundedRectangle (dot.reduced (4.0f), 3.0f, 1.0f);
            }
            if (hov)
            {
                g.setColour (Colours::text.withAlpha (0.08f));
                g.fillRect (cell);
            }
        }
    }
}

void VbGrid::mouseMove (const juce::MouseEvent& e)
{
    const auto c = cellAt (e.getPosition());
    if (c != hover) { hover = c; repaint(); }
}

void VbGrid::mouseUp (const juce::MouseEvent& e)
{
    const auto c = cellAt (e.getPosition());
    if (c.x < 0) return;
    core.setVbPatched (c.y, c.x, ! core.isVbPatched (c.y, c.x));
    repaint();
}

juce::String VbGrid::getTooltip()
{
    if (hover.x < 0)
        return fr ("Clique une case : ce In va dans cette Out (dans VB-Matrix). Double-clic sur un nom pour le renommer.");
    const bool on = core.isVbPatched (hover.y, hover.x);
    return core.vbInLabel (hover.y) + (on ? fr ("  →  ") : fr ("  ✕  ")) + core.vbOutLabel (hover.x)
           + (on ? fr ("   (clic : couper)") : fr ("   (clic : relier)"));
}

//==============================================================================
AppsView::AppsView (AppCore& c) : core (c), grid (c)
{
    addChildComponent (grid);
    refreshButton.setTooltip (fr ("Relire la liste des applis qui jouent du son et des sorties Windows"));
    refreshButton.onClick = [this] { refresh (true); };
    addAndMakeVisible (refreshButton);

    matrixToggle.setToggleState (core.isMatrixAutoEnabled(), juce::dontSendNotification);
    matrixToggle.setTooltip (fr ("Sans son moteur, les sorties VBMatrix In / Out existent mais restent muettes. "
                                 "Diligence le lance sans fenêtre au démarrage et relie chaque VBMatrix In n à VBMatrix Out n."));
    matrixToggle.onClick = [this] { core.setMatrixAutoEnabled (matrixToggle.getToggleState()); repaint(); };
    addAndMakeVisible (matrixToggle);
    matrixButton.setTooltip (fr ("Lance VB-Matrix s'il est fermé et renvoie le patch VBMatrix In n → VBMatrix Out n"));
    matrixButton.onClick = [this]
    {
        const auto err = MatrixEngine::start (true);
        if (err.isNotEmpty())
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "VB-Matrix", err);
        repaint();
    };
    addAndMakeVisible (matrixButton);
    refresh (true);
    startTimer (2000);
}

int AppsView::getIdealHeight() const
{
    return headerH + (core.isVbFixed() ? grid.getIdealHeight() + 16 : 0) + 30 + juce::jmax (1, (int) rows.size()) * rowH + 20;
}

void AppsView::fillBox (juce::ComboBox& box, const juce::String& current)
{
    box.clear (juce::dontSendNotification);
    box.addItem (fr ("Sortie par défaut de Windows"), 1);

    juce::StringArray virtuals, others;
    for (auto& d : outputs)
        (AppCore::isVirtualDevice (d) ? virtuals : others).add (d);

    int selected = 1;
    box.addSectionHeading (core.isVbFixed() ? fr ("VB-MATRIX IN (voir la grille au-dessus)")
                                            : fr ("HAUT-PARLEURS VIRTUELS (le son ressort par le micro indiqué)"));
    for (auto& d : virtuals)
    {
        const int id = 100 + outputs.indexOf (d);
        const int v = core.isVbFixed() ? core.extOutSlotFor (d) : -1;
        const auto mic = AppCore::micForVirtualOutput (d);
        if (juce::isPositiveAndBelow (v, AppCore::numVb))
            box.addItem (core.vbInLabel (v), id);
        else
            box.addItem (AppCore::shortName (d) + (mic.isNotEmpty() ? fr ("   → micro ") + mic : juce::String()), id);
        if (d == current) selected = id;
    }
    box.addSectionHeading (fr ("AUTRES SORTIES"));
    for (auto& d : others)
    {
        const int id = 100 + outputs.indexOf (d);
        box.addItem (AppCore::shortName (d), id);
        if (d == current) selected = id;
    }
    if (current.isNotEmpty() && selected == 1)   // sortie absente (débranchée, VB-Matrix désinstallé…)
    {
        box.addItem (AppCore::shortName (current) + "  (absente)", 2);
        selected = 2;
    }
    box.setSelectedId (selected, juce::dontSendNotification);
}

void AppsView::refresh (bool force)
{
    const auto sessions = AppRouting::listSessions();
    auto outs = core.listOutputDevices();

    // une ligne par nom d'appli : celles qui jouent du son + celles réglées dans Diligence (même fermées)
    struct Entry { juce::String name; bool running; bool system; juce::uint32 pid; };
    std::vector<Entry> entries;
    for (auto& s : sessions)
    {
        bool known = false;
        for (auto& e : entries) known = known || e.name.equalsIgnoreCase (s.name);
        if (! known) entries.push_back ({ s.name, true, s.isSystemSounds, s.pid });
    }
    if (entries.empty() || ! entries.front().system)   // les sons système toujours en premier
        entries.insert (entries.begin(), { AppRouting::systemSoundsName(), false, true, 0 });

    juce::String sig = outs.joinIntoString ("|");
    for (auto& e : entries) sig << ";" << e.name << (e.running ? "+" : "-");
    if (! force && sig == signature)
        return;
    signature = sig;
    outputs = outs;

    rows.clear();
    for (auto& e : entries)
    {
        Row r;
        r.name = e.name;
        r.running = e.running;
        r.system = e.system;
        r.pid = e.pid;
        r.box = std::make_unique<juce::ComboBox>();
        auto current = core.getAppOutput (e.name);
        if (current.isEmpty() && (e.running || e.system))
            current = AppRouting::getOutput (e.pid);   // réglage déjà fait dans Windows
        fillBox (*r.box, current);
        r.box->setTooltip (fr ("Sortie sur laquelle « ") + e.name + fr (" » joue. Choisir un haut-parleur virtuel (VBMatrix In n) "
                                                                         "puis ajouter son micro (VBMatrix Out n) comme source d'un groupe."));
        auto* box = r.box.get();
        const auto name = e.name;
        box->onChange = [this, box, name]
        {
            const int id = box->getSelectedId();
            if (id == 2) return;
            const auto device = id >= 100 ? outputs[id - 100] : juce::String();
            const auto err = core.setAppOutput (name, device);
            if (err.isNotEmpty())
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, fr ("Sortie de l'appli"), err);
            repaint();
        };
        addAndMakeVisible (*box);
        rows.push_back (std::move (r));
    }
    setSize (getWidth(), getIdealHeight());
    resized();
    repaint();
}

void AppsView::paint (juce::Graphics& g)
{
    paintTexture (g, getLocalBounds(), Colours::background);

    auto h = header;
    g.setColour (Colours::text);
    g.setFont (juce::FontOptions (16.0f, juce::Font::bold));
    g.drawText (fr ("VB-MATRIX  ET  APPLIS"), h.removeFromTop (24), juce::Justification::centredLeft);
    g.setColour (Colours::textDim);
    g.setFont (juce::FontOptions (12.0f));
    g.drawFittedText (fr ("En bas : sur quel In joue chaque appli (comme le mélangeur de volume de Windows). "
                          "Au milieu : quel In va dans quelle Out (la matrice de VB-Matrix). Les Out arrivent dans Diligence (GROUPES) et dans Discord, OBS…"),
                      h.removeFromTop (34), juce::Justification::topLeft, 2);
    if (! AppRouting::isSupported())
    {
        g.setColour (Colours::mute);
        g.drawText (fr ("Cette version de Windows ne permet pas de changer la sortie d'une appli depuis Diligence."),
                    h, juce::Justification::centredLeft);
    }

    {
        auto m = matrixArea;
        g.setColour (Colours::panelLight);
        g.fillRect (m);
        const bool running = MatrixEngine::isRunning();
        g.setColour (running ? Colours::on : Colours::mute);
        g.fillEllipse (m.removeFromLeft (24).withSizeKeepingCentre (10, 10).toFloat());
        g.setColour (Colours::text);
        g.setFont (juce::FontOptions (12.5f, juce::Font::bold));
        g.drawText (MatrixEngine::describe(), m.withTrimmedLeft (420).withTrimmedRight (180), juce::Justification::centredLeft, true);
    }

    g.setColour (Colours::text);
    g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    g.drawText (fr ("APPLIS  →  SORTIE"), appsTitle, juce::Justification::centredLeft);

    for (auto& r : rows)
    {
        auto a = r.area;
        g.setColour (Colours::panelLight);
        g.fillRect (a);
        g.setColour (r.system ? Colours::master : Colours::ext);
        g.fillRect (a.removeFromLeft (4));
        a.removeFromLeft (10);

        auto dot = a.removeFromLeft (14).withSizeKeepingCentre (8, 8).toFloat();
        g.setColour (r.running ? Colours::on : Colours::raised);
        g.fillEllipse (dot);

        g.setColour (Colours::text);
        g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
        g.drawText (r.name, a.removeFromLeft (260), juce::Justification::centredLeft, true);

        g.setColour (Colours::textDim);
        g.setFont (juce::FontOptions (11.0f));
        g.drawText (r.system ? fr ("notifications, alertes")
                             : r.running ? fr ("joue du son") : fr ("fermée : le choix s'appliquera au lancement"),
                    a.removeFromLeft (230), juce::Justification::centredLeft, true);
    }
}

void AppsView::resized()
{
    auto r = getLocalBounds().reduced (16, 12);
    header = r.removeFromTop (headerH - 12);
    refreshButton.setBounds (header.getRight() - 120, header.getY(), 120, 26);
    header.setRight (header.getRight() - 130);
    header.removeFromBottom (8);
    matrixArea = header.removeFromBottom (32).withWidth (juce::jmin (r.getWidth(), 1000));
    matrixToggle.setBounds (matrixArea.withTrimmedLeft (24).withWidth (390).reduced (0, 3));
    matrixButton.setBounds (matrixArea.removeFromRight (170).reduced (4, 3));
    matrixArea = matrixArea.withRight (matrixArea.getRight() + 170);

    grid.setVisible (core.isVbFixed());
    if (core.isVbFixed())
    {
        r.removeFromTop (8);
        grid.setBounds (r.removeFromTop (grid.getIdealHeight()).withWidth (grid.getIdealWidth()));
        r.removeFromTop (8);
    }
    appsTitle = r.removeFromTop (30);

    const int w = juce::jmin (r.getWidth(), 1000);
    for (auto& row : rows)
    {
        row.area = r.removeFromTop (rowH).withWidth (w).withTrimmedBottom (4);
        row.box->setBounds (row.area.withTrimmedLeft (530).reduced (6, 4));
    }
}

} // namespace diligence
