#include "AppsView.h"
#include "../Core/Activity.h"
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
    rebuild();
}

juce::String VbGrid::slotLabel (const MatrixModel::Slot& s, bool input) const
{
    if (s.suid.startsWithIgnoreCase ("VAIO"))
    {
        const int n = s.suid.substring (4).getIntValue() - 1;
        if (juce::isPositiveAndBelow (n, AppCore::numVb))
            return input ? core.vbInLabel (n) : core.vbOutLabel (n);
    }
    return s.label;
}

std::vector<VbGrid::Item> VbGrid::buildItems (bool inputs) const
{
    std::vector<Item> items;
    for (auto& s : core.getMatrixModel().getSlots())
    {
        const int n = inputs ? s.numIns : s.numOuts;
        if (n <= 0)
            continue;
        Item h;
        h.suid = s.suid;
        h.label = slotLabel (s, inputs);
        h.header = true;
        h.first = 1;
        h.count = n;
        h.slotChannels = n;
        h.online = s.online;
        h.expanded = (inputs ? expandedIn : expandedOut).contains (s.suid);
        items.push_back (h);
        if (h.expanded)
            for (int ch = 1; ch <= n; ch += 2)
            {
                Item p = h;
                p.header = false;
                p.first = ch;
                p.count = juce::jmin (2, n - ch + 1);
                p.label = p.count == 2 ? juce::String (ch) + "-" + juce::String (ch + 1) : juce::String (ch);
                items.push_back (p);
            }
    }
    return items;
}

bool VbGrid::rebuild()
{
    const auto w = getIdealWidth(), h = getIdealHeight();
    rows = buildItems (true);
    cols = buildItems (false);
    repaint();
    return w != getIdealWidth() || h != getIdealHeight();
}

int VbGrid::rowAt (int y) const
{
    const int i = (y - headH) / cell;
    return y >= headH && i < (int) rows.size() ? i : -1;
}

int VbGrid::colAt (int x) const
{
    const int i = (x - nameW) / cell;
    return x >= nameW && i < (int) cols.size() ? i : -1;
}

int VbGrid::cellState (const Item& r, const Item& c) const
{
    const auto& m = core.getMatrixModel();
    if (r.header != c.header)
        return m.countPoints (r.suid, r.first, r.first + r.count - 1, c.suid, c.first, c.first + c.count - 1) > 0 ? 1 : 0;

    const int n = r.header ? juce::jmin (r.slotChannels, c.slotChannels) : juce::jmin (r.count, c.count);
    int diag = 0;
    for (int k = 0; k < n; ++k)
        diag += m.hasPoint (r.suid, r.first + k, c.suid, c.first + k) ? 1 : 0;
    if (diag == n && n > 0)
        return 2;
    if (diag > 0)
        return 1;
    return m.countPoints (r.suid, r.first, r.first + r.count - 1, c.suid, c.first, c.first + c.count - 1) > 0 ? 1 : 0;
}

void VbGrid::toggleCell (const Item& r, const Item& c)
{
    if (r.header != c.header)
    {
        // case mixte : on déplie le slot replié pour voir le détail
        auto& list = r.header ? expandedIn : expandedOut;
        list.addIfNotAlreadyThere (r.header ? r.suid : c.suid);
        if (rebuild())
            if (onSizeChanged) onSizeChanged();
        return;
    }
    const int n = r.header ? juce::jmin (r.slotChannels, c.slotChannels) : juce::jmin (r.count, c.count);
    core.setMatrixPoints (r.suid, r.first, c.suid, c.first, n, cellState (r, c) != 2);
    repaint();
}

void VbGrid::renameVaio (const juce::String& suid, bool input)
{
    const int n = suid.substring (4).getIntValue() - 1;
    if (! juce::isPositiveAndBelow (n, AppCore::numVb))
        return;
    auto* w = new juce::AlertWindow (fr ("Renommer"), (input ? "VBMatrix In " : "VBMatrix Out ") + juce::String (n + 1)
                                     + fr ("  (vide = nom d'origine)"), juce::MessageBoxIconType::NoIcon);
    w->addTextEditor ("name", input ? core.getVbInName (n) : core.getVbOutName (n));
    w->addButton ("OK", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Annuler", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<VbGrid> safe (this);
    w->enterModalState (true, juce::ModalCallbackFunction::create ([safe, w, n, input] (int res)
    {
        if (res == 1 && safe != nullptr)
        {
            const auto t = w->getTextEditorContents ("name");
            if (input) safe->core.setVbInName (n, t); else safe->core.setVbOutName (n, t);
            safe->rebuild();
        }
    }), true);
}

void VbGrid::paint (juce::Graphics& g)
{
    g.setColour (Colours::panel);
    g.fillRect (getLocalBounds());

    const int gridW = (int) cols.size() * cell, gridH = (int) rows.size() * cell;

    // bandes : un slot sur deux un peu plus clair, en lignes et en colonnes
    auto bandColour = [] (int index) { return index % 2 == 0 ? Colours::panelLight : Colours::panel.brighter (0.05f); };
    int slotIndex = -1;
    for (size_t i = 0; i < rows.size(); ++i)
    {
        if (rows[i].header) ++slotIndex;
        g.setColour (bandColour (slotIndex));
        g.fillRect (0, headH + (int) i * cell, nameW + gridW, cell);
    }
    slotIndex = -1;
    for (size_t i = 0; i < cols.size(); ++i)
    {
        if (cols[i].header) ++slotIndex;
        g.setColour (bandColour (slotIndex).withAlpha (0.45f));
        g.fillRect (nameW + (int) i * cell, 0, cell, headH + gridH);
    }

    // survol : ligne et colonne en surbrillance
    if (hoverRow >= 0) { g.setColour (Colours::lcd.withAlpha (0.07f)); g.fillRect (0, headH + hoverRow * cell, nameW + gridW, cell); }
    if (hoverCol >= 0) { g.setColour (Colours::lcd.withAlpha (0.07f)); g.fillRect (nameW + hoverCol * cell, 0, cell, headH + gridH); }

    g.setColour (Colours::textDim);
    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    g.drawText (fr ("IN  ↓      OUT  →"), 10, headH - 22, nameW - 14, 18, juce::Justification::centredLeft);

    auto drawName = [&g] (const Item& it, juce::Rectangle<int> area)
    {
        g.setColour (it.header ? (it.online ? Colours::text : Colours::textDim) : Colours::textDim);
        g.setFont (juce::FontOptions (it.header ? 12.5f : 11.0f, it.header ? juce::Font::bold : juce::Font::plain));
        const auto prefix = it.header ? juce::String (it.expanded ? juce::CharPointer_UTF8 ("\xe2\x96\xbe ") : juce::CharPointer_UTF8 ("\xe2\x96\xb8 "))
                                      : juce::String ("    ");
        g.drawText (prefix + it.label, area, juce::Justification::centredLeft, true);
    };

    // noms des entrées
    for (size_t i = 0; i < rows.size(); ++i)
    {
        auto area = juce::Rectangle<int> (8, headH + (int) i * cell, nameW - 12, cell);
        if (rows[i].header && ! rows[i].online)
        {
            g.setColour (Colours::textDim.withAlpha (0.7f));
            g.setFont (juce::FontOptions (9.5f));
            g.drawText (fr ("hors ligne"), area, juce::Justification::centredRight);
        }
        drawName (rows[i], area);
    }

    // noms des sorties, à la verticale
    for (size_t i = 0; i < cols.size(); ++i)
    {
        juce::Graphics::ScopedSaveState st (g);
        const float x = (float) (nameW + (int) i * cell);
        g.addTransform (juce::AffineTransform::rotation (-juce::MathConstants<float>::halfPi).translated (x, (float) headH - 4.0f));
        drawName (cols[i], { 0, 0, headH - 10, cell });
    }

    // cases
    for (size_t r = 0; r < rows.size(); ++r)
        for (size_t c = 0; c < cols.size(); ++c)
        {
            auto box = juce::Rectangle<int> (nameW + (int) c * cell, headH + (int) r * cell, cell, cell);
            g.setColour (Colours::border.withAlpha (rows[r].header || cols[c].header ? 0.7f : 0.35f));
            g.drawRect (box);
            const int st = cellState (rows[r], cols[c]);
            auto dot = box.toFloat().reduced (rows[r].header && cols[c].header ? 6.0f : 7.0f);
            if (st == 2)
            {
                g.setColour (Colours::lcd);
                g.fillRoundedRectangle (dot, 3.0f);
            }
            else if (st == 1)
            {
                g.setColour (Colours::lcd.withAlpha (0.55f));
                g.drawRoundedRectangle (dot, 3.0f, 1.5f);
            }
            else if ((int) r == hoverRow && (int) c == hoverCol)
            {
                g.setColour (Colours::lcd.withAlpha (0.4f));
                g.drawRoundedRectangle (dot, 3.0f, 1.0f);
            }
        }
}

void VbGrid::mouseMove (const juce::MouseEvent& e)
{
    const int r = rowAt (e.y), c = colAt (e.x);
    if (r != hoverRow || c != hoverCol) { hoverRow = r; hoverCol = c; repaint(); }
}

void VbGrid::mouseUp (const juce::MouseEvent& e)
{
    const int r = rowAt (e.y), c = colAt (e.x);

    // clic sur un nom de slot : déplier / replier ; clic droit sur un VAIO : renommer
    if (r >= 0 && e.x < nameW && rows[(size_t) r].header)
    {
        const auto suid = rows[(size_t) r].suid;
        if (e.mods.isPopupMenu()) { renameVaio (suid, true); return; }
        if (expandedIn.contains (suid)) expandedIn.removeString (suid); else expandedIn.add (suid);
    }
    else if (c >= 0 && e.y < headH && cols[(size_t) c].header)
    {
        const auto suid = cols[(size_t) c].suid;
        if (e.mods.isPopupMenu()) { renameVaio (suid, false); return; }
        if (expandedOut.contains (suid)) expandedOut.removeString (suid); else expandedOut.add (suid);
    }
    else if (r >= 0 && c >= 0)
    {
        toggleCell (rows[(size_t) r], cols[(size_t) c]);
        return;
    }
    else
        return;

    if (rebuild())
        if (onSizeChanged) onSizeChanged();
}

juce::String VbGrid::getTooltip()
{
    if (hoverRow < 0 || hoverCol < 0)
        return fr ("Clic sur un nom = déplier / replier ses canaux. Clic droit sur un VBMatrix = le renommer. "
                   "Clic sur une case = relier ce IN à ce OUT (dans VB-Matrix).");
    const auto& r = rows[(size_t) hoverRow];
    const auto& c = cols[(size_t) hoverCol];
    auto name = [] (const Item& it)
    {
        return it.header ? it.label : it.suid + " " + it.label;
    };
    const int st = cellState (r, c);
    if (r.header != c.header)
        return name (r) + fr ("  →  ") + name (c) + fr ("   (clic : déplier pour voir le détail)");
    return name (r) + (st == 2 ? fr ("  →  ") : fr ("  ✕  ")) + name (c)
           + (r.header ? fr ("   (canal par canal)") : juce::String())
           + (st == 2 ? fr ("   (clic : couper)") : fr ("   (clic : relier)"));
}

//==============================================================================
AppsView::AppsView (AppCore& c) : core (c), grid (c)
{
    addChildComponent (grid);
    grid.onSizeChanged = [this] { if (onIdealSizeChanged) onIdealSizeChanged(); else resized(); };
    refreshButton.setTooltip (fr ("Relire la liste des applis qui jouent du son et des sorties Windows"));
    refreshButton.onClick = [this] { core.rescanSystem(); refresh (true); };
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
    return headerH + (core.isVbFixed() && showVbGrid ? grid.getIdealHeight() + 16 : 0) + 30 + juce::jmax (1, (int) rows.size()) * rowH + 20;
}

int AppsView::getIdealWidth() const
{
    return juce::jmax (1000, core.isVbFixed() && showVbGrid ? grid.getIdealWidth() : 0) + 32;
}

void AppsView::fillBox (juce::ComboBox& box, const juce::String& current)
{
    box.clear (juce::dontSendNotification);
    box.addItem (fr ("Sortie par défaut de Windows"), 1);

    juce::StringArray virtuals, others;
    for (auto& d : outputs)
        (AppCore::isVirtualDevice (d) ? virtuals : others).add (d);

    int selected = 1;
    box.addSectionHeading (core.isVbFixed() ? fr ("VB-MATRIX IN (lignes de la grille)")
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
    Activity::Scope act ("liste des applis (VB-MATRIX / APPLIS)");
    const auto sessions = core.getAudioSessions();   // lues en arrière-plan : pas d'à-coup toutes les 2 s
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
    if (onIdealSizeChanged) onIdealSizeChanged();
    else setSize (getWidth(), getIdealHeight());
    resized();
    repaint();
}

void AppsView::paint (juce::Graphics& g)
{
    paintTexture (g, getLocalBounds(), Colours::background);

    auto h = header;
    g.setColour (Colours::text);
    g.setFont (juce::FontOptions (16.0f, juce::Font::bold));
    g.drawText (fr ("APPLIS  WINDOWS"), h.removeFromTop (24), juce::Justification::centredLeft);
    g.setColour (Colours::textDim);
    g.setFont (juce::FontOptions (12.0f));
    g.drawFittedText (showVbGrid ? fr ("En bas : sur quel In joue chaque appli (comme le mélangeur de volume de Windows). "
                                       "Au milieu : quel In va dans quelle Out (la matrice de VB-Matrix). Les Out arrivent dans Diligence (GROUPES) et dans Discord, OBS…")
                                 : fr ("Sur quel VBMatrix In joue chaque appli (comme le mélangeur de volume de Windows). Ces VBMatrix In sont "
                                       "les lignes « VB-MATRIX IN » de la grille au-dessus : branche-les où tu veux, Diligence s'occupe de VB-Matrix."),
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
        g.drawText (r.system ? fr ("= sortie par défaut de Windows")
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

    grid.setVisible (core.isVbFixed() && showVbGrid);
    if (core.isVbFixed() && showVbGrid)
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
