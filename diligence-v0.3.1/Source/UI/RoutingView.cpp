#include "RoutingView.h"

namespace diligence
{

namespace
{
    constexpr float minDb = -60.0f, maxDb = 12.0f;

    juce::String dbText (float gain)
    {
        const float db = juce::Decibels::gainToDecibels (gain, -100.0f);
        if (db <= -99.0f) return "-inf";
        return (db > 0.05f ? "+" : "") + juce::String (db, 1) + " dB";
    }

    /** "→ Casque L" -> "Casque L" (la flèche de préfixe ne sert qu'aux en-têtes de colonnes). */
    juce::String plainName (const juce::String& n)
    {
        return n.isNotEmpty() && n[0] > 127 ? n.substring (1).trimStart() : n;
    }
}

//==============================================================================
RoutingGrid::RoutingGrid (AppCore& c) : core (c)
{
    // par défaut : les tranches (après traitement) sont dépliées, les entrées directes repliées
    srcCollapsed[3] = true;
    rebuildLayout();
}

bool RoutingGrid::needsRebuild() const
{
    return layoutSources != core.engine.getNumSources() || layoutDests != core.engine.getNumDestinations();
}

void RoutingGrid::setAllCollapsed (bool collapsed)
{
    srcCollapsed.fill (collapsed);
    dstCollapsed.fill (collapsed);
    rebuildLayout();
}

void RoutingGrid::rebuildLayout()
{
    auto& e = core.engine;
    const int n = e.getNumChannels();

    srcGroups = {
        { "MASTER",                         Colours::master, e.sourceForMaster (0),   2 },
        { "BUS",                            Colours::bus,    e.sourceForBus (0, 0),   AudioEngine::numBuses * 2 },
        { fr ("ENTRÉES EXTERNES"),          Colours::ext,    e.sourceForExtIn (0, 0), AudioEngine::numExtIns * 2 },
        { fr ("ENTRÉES DIRECTES (brutes)"), Colours::mic,    e.sourceForInput (0),    n },
        { fr ("TRANCHES (traitées)"),       Colours::line,   e.sourceForStrip (0),    n },
    };
    dstGroups = {
        { "BUS",                     Colours::bus,    e.destForBus (0, 0),    AudioEngine::numBuses * 2 },
        { "SORTIES EXTERNES",        Colours::ext,    e.destForExtOut (0, 0), AudioEngine::numExtOuts * 2 },
        { "SORTIES INTERFACE",       Colours::output, e.destForOutput (0),    e.getNumOutputs() },
    };

    rows.clear();
    int y = colHeader;
    for (int gi = 0; gi < (int) srcGroups.size(); ++gi)
    {
        auto& grp = srcGroups[(size_t) gi];
        if (grp.count <= 0) continue;
        rows.push_back ({ -1, gi, y, groupBand, true });
        y += groupBand;
        if (! srcCollapsed[(size_t) gi])
            for (int i = 0; i < grp.count; ++i)
            {
                rows.push_back ({ grp.first + i, gi, y, cell, false });
                y += cell;
            }
    }

    cols.clear();
    int x = rowHeader;
    for (int gi = 0; gi < (int) dstGroups.size(); ++gi)
    {
        auto& grp = dstGroups[(size_t) gi];
        if (grp.count <= 0) continue;
        if (dstCollapsed[(size_t) gi])
        {
            cols.push_back ({ -1, gi, x, groupBand + 4, true });
            x += groupBand + 4;
        }
        else
            for (int i = 0; i < grp.count; ++i)
            {
                cols.push_back ({ grp.first + i, gi, x, cell, false });
                x += cell;
            }
        x += 4;   // respiration entre groupes
    }

    layoutSources = e.getNumSources();
    layoutDests = e.getNumDestinations();
    setSize (x + 1, y + 1);
    repaint();
}

juce::Colour RoutingGrid::sourceColour (int src) const
{
    auto& e = core.engine;
    if (src < e.sourceForBus (0, 0))   return Colours::master;
    if (e.isBusSource (src))           return Colours::bus;
    if (e.isExtInSource (src))         return Colours::ext;
    const int ch = src < e.sourceForStrip (0) ? src - e.sourceForInput (0) : src - e.sourceForStrip (0);
    if (juce::isPositiveAndBelow (ch, core.profile.numInputs()))
        return core.profile.inputs[ch].name.startsWithIgnoreCase ("Mic") ? Colours::mic : Colours::line;
    return Colours::line;
}

juce::Colour RoutingGrid::destColour (int dst) const
{
    auto& e = core.engine;
    if (e.isBusDestination (dst))    return Colours::bus;
    if (e.isExtOutDestination (dst)) return Colours::ext;
    return Colours::output;
}

const RoutingGrid::Slot* RoutingGrid::rowAt (int y) const
{
    for (auto& r : rows)
        if (y >= r.pos && y < r.pos + r.size)
            return &r;
    return nullptr;
}

const RoutingGrid::Slot* RoutingGrid::colAt (int x) const
{
    for (auto& c : cols)
        if (x >= c.pos && x < c.pos + c.size)
            return &c;
    return nullptr;
}

bool RoutingGrid::cellAt (juce::Point<int> p, int& src, int& dst) const
{
    auto* r = rowAt (p.y);
    auto* c = colAt (p.x);
    if (r == nullptr || c == nullptr || r->header || c->header || p.x < rowHeader)
        return false;
    src = r->index;
    dst = c->index;
    return core.engine.isRoutable (src, dst);
}

void RoutingGrid::paint (juce::Graphics& g)
{
    g.fillAll (Colours::background);
    const int w = getWidth(), h = getHeight();

    auto groupHasConnection = [this] (const Group& sg, int dst, const Group* dg, int src)
    {
        for (int s = sg.first; s < sg.first + sg.count; ++s)
        {
            if (src >= 0 && s != src) continue;
            if (dg != nullptr)
            {
                for (int d = dg->first; d < dg->first + dg->count; ++d)
                    if (core.matrix.isConnected (s, d)) return true;
            }
            else if (core.matrix.isConnected (s, dst)) return true;
        }
        return false;
    };

    // ---- lignes (fonds, en-têtes de groupe, noms) ----
    for (size_t ri = 0; ri < rows.size(); ++ri)
    {
        auto& r = rows[ri];
        auto& grp = srcGroups[(size_t) r.group];
        if (r.header)
        {
            g.setColour (grp.colour.withAlpha (0.16f));
            g.fillRect (0, r.pos, w, r.size);
            g.setColour (grp.colour);
            g.fillRect (0, r.pos, 4, r.size);
            g.setFont (juce::FontOptions (11.5f, juce::Font::bold));
            const auto arrow = juce::String (juce::CharPointer_UTF8 (srcCollapsed[(size_t) r.group] ? "\xe2\x96\xb8  " : "\xe2\x96\xbe  "));
            g.drawText (arrow + grp.name + "  (" + juce::String (grp.count) + ")", 10, r.pos, rowHeader - 12, r.size,
                        juce::Justification::centredLeft, true);
        }
        else
        {
            const bool odd = ((r.index - grp.first) / 2) % 2 == 1;
            g.setColour (odd ? Colours::panel : Colours::panel.darker (0.15f));
            g.fillRect (0, r.pos, w, r.size);
            g.setColour (sourceColour (r.index));
            g.fillRect (0, r.pos + 2, 3, r.size - 4);
            g.setColour (r.index == hoverSrc ? Colours::text : Colours::text.withAlpha (0.85f));
            g.setFont (juce::FontOptions (12.0f));
            g.drawText (core.engine.getSourceName (r.index), 12, r.pos, rowHeader - 16, r.size, juce::Justification::centredLeft, true);
        }
    }

    // ---- croix de survol ----
    for (auto& r : rows)
        if (! r.header && r.index == hoverSrc)
        {
            g.setColour (Colours::accent.withAlpha (0.10f));
            g.fillRect (0, r.pos, w, r.size);
        }
    for (auto& c : cols)
        if (! c.header && c.index == hoverDst)
        {
            g.setColour (Colours::accent.withAlpha (0.10f));
            g.fillRect (c.pos, 0, c.size, h);
        }

    // ---- en-têtes de colonnes ----
    g.setColour (Colours::panel);
    g.fillRect (rowHeader, 0, w - rowHeader, colHeader - 2);
    for (size_t gi = 0; gi < dstGroups.size(); ++gi)
    {
        auto& grp = dstGroups[gi];
        int x0 = -1, x1 = -1;
        for (auto& c : cols)
            if (c.group == (int) gi) { if (x0 < 0) x0 = c.pos; x1 = c.pos + c.size; }
        if (x0 < 0) continue;

        if (dstCollapsed[gi])
        {
            // groupe replié : colonne étroite avec le nom vertical
            g.setColour (grp.colour.withAlpha (0.16f));
            g.fillRect (x0, 0, x1 - x0, h);
            g.setColour (grp.colour);
            g.fillRect (x0, 0, x1 - x0, 3);
            g.saveState();
            g.addTransform (juce::AffineTransform::rotation (-juce::MathConstants<float>::halfPi, (float) x0 + (x1 - x0) * 0.5f, colHeader - 8.0f));
            g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
            g.drawText (juce::String (juce::CharPointer_UTF8 ("\xe2\x96\xb8 ")) + grp.name,
                        x0 + (x1 - x0) / 2, (int) (colHeader - 8 - (x1 - x0) / 2), colHeader - 12, x1 - x0, juce::Justification::centredLeft);
            g.restoreState();
            continue;
        }

        g.setColour (grp.colour.withAlpha (0.22f));
        g.fillRoundedRectangle ((float) x0, 2.0f, (float) (x1 - x0), (float) groupBand - 4.0f, 3.0f);
        g.setColour (grp.colour);
        g.fillRect (x0, groupBand - 3, x1 - x0, 2);
        g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        g.drawText (juce::String (juce::CharPointer_UTF8 ("\xe2\x96\xbe ")) + grp.name, x0 + 4, 2, x1 - x0 - 8, groupBand - 4,
                    juce::Justification::centred, true);
    }

    g.setFont (juce::FontOptions (11.5f));
    for (auto& c : cols)
    {
        if (c.header) continue;
        g.saveState();
        g.addTransform (juce::AffineTransform::rotation (-juce::MathConstants<float>::halfPi, (float) c.pos + cell * 0.5f, colHeader - 10.0f));
        g.setColour (c.index == hoverDst ? Colours::text : Colours::text.withAlpha (0.85f));
        g.drawText (core.engine.getDestinationName (c.index), c.pos + cell / 2, colHeader - 10 - cell / 2,
                    colHeader - groupBand - 14, cell, juce::Justification::centredLeft, true);
        g.restoreState();

        // vu-mètre de colonne
        const float lvl = juce::jmap (juce::Decibels::gainToDecibels (outLevels[(size_t) c.index], -60.0f), -60.0f, 0.0f, 0.0f, 1.0f);
        g.setColour (Colours::raised);
        g.fillRect (c.pos + 3, colHeader - 7, cell - 6, 4);
        g.setColour (lvl > 0.95f ? Colours::mute : Colours::on);
        g.fillRect ((float) c.pos + 3.0f, (float) colHeader - 7.0f, (cell - 6.0f) * lvl, 4.0f);
    }

    // ---- points de croisement ----
    for (auto& r : rows)
        for (auto& c : cols)
        {
            auto box = juce::Rectangle<int> (c.pos, r.pos, c.size, r.size);
            if (r.header && c.header)
                continue;

            if (r.header || c.header)
            {
                // groupe replié : un point indique qu'au moins une connexion existe dedans
                const auto& sg = srcGroups[(size_t) r.group];
                const bool any = r.header ? (c.header ? false : srcCollapsed[(size_t) r.group] && groupHasConnection (sg, c.index, nullptr, -1))
                                          : groupHasConnection (sg, -1, &dstGroups[(size_t) c.group], r.index);
                if (any)
                {
                    g.setColour ((r.header ? sg.colour : sourceColour (r.index)).withAlpha (0.9f));
                    g.fillEllipse (box.toFloat().withSizeKeepingCentre (7.0f, 7.0f));
                }
                continue;
            }

            if (! core.engine.isRoutable (r.index, c.index))
            {
                g.setColour (Colours::background.withAlpha (0.6f));
                g.fillRect (box.reduced (1));
                continue;   // bus -> bus interdit (pas de boucle)
            }

            auto rf = box.reduced (3).toFloat();
            const float gain = core.matrix.getGain (r.index, c.index);
            if (gain > 0.0f)
            {
                const float db = juce::Decibels::gainToDecibels (gain);
                const auto col = sourceColour (r.index);
                g.setColour (col.withAlpha (juce::jmap (juce::jlimit (minDb, 0.0f, db), minDb, 0.0f, 0.35f, 1.0f)));
                g.fillRoundedRectangle (rf, 3.5f);
                if (db > 0.05f)
                {
                    g.setColour (Colours::mute);
                    g.drawRoundedRectangle (rf, 3.5f, 1.4f);
                }
                const int rounded = juce::roundToInt (db);
                if (rounded != 0)
                {
                    g.setColour (db > -20.0f ? juce::Colours::black.withAlpha (0.85f) : Colours::text);
                    g.setFont (juce::FontOptions (9.5f, juce::Font::bold));
                    g.drawText (rounded > 0 ? "+" + juce::String (rounded) : juce::String (rounded), box, juce::Justification::centred);
                }
            }
            else
            {
                g.setColour (Colours::raised.withAlpha (r.index == hoverSrc || c.index == hoverDst ? 0.9f : 0.55f));
                g.fillRoundedRectangle (rf.reduced (1.0f), 3.0f);
            }
        }

    // ---- lignes de séparation entre groupes ----
    g.setColour (Colours::border);
    for (auto& r : rows)
        if (r.header)
            g.drawHorizontalLine (r.pos, 0.0f, (float) w);
    g.drawHorizontalLine (colHeader - 1, 0.0f, (float) w);
    g.drawVerticalLine (rowHeader - 1, 0.0f, (float) h);
    for (size_t i = 1; i < cols.size(); ++i)
        if (cols[i].group != cols[i - 1].group)
            g.drawVerticalLine (cols[i].pos - 2, 0.0f, (float) h);

    // coin haut-gauche
    g.setColour (Colours::panel);
    g.fillRect (0, 0, rowHeader - 1, colHeader - 1);
    g.setColour (Colours::textDim);
    g.setFont (juce::FontOptions (11.0f));
    g.drawFittedText (fr ("SOURCES  ↓\nDESTINATIONS  →"), 10, colHeader - 44, rowHeader - 20, 36, juce::Justification::bottomLeft, 2);
}

void RoutingGrid::showGainMenu (int s, int d)
{
    juce::PopupMenu m;
    m.addSectionHeader (core.engine.getSourceName (s) + fr ("  →  ") + plainName (core.engine.getDestinationName (d)));
    static const float dbs[] = { 6.0f, 3.0f, 0.0f, -3.0f, -6.0f, -10.0f, -12.0f, -18.0f, -24.0f };
    const float current = core.matrix.getGain (s, d);
    for (int i = 0; i < (int) std::size (dbs); ++i)
    {
        const bool ticked = current > 0.0f && std::abs (juce::Decibels::gainToDecibels (current) - dbs[i]) < 0.05f;
        m.addItem (i + 1, (dbs[i] > 0 ? "+" : "") + juce::String (dbs[i], 0) + " dB", true, ticked);
    }
    m.addSeparator();
    m.addItem (100, fr ("Déconnecter"), core.matrix.isConnected (s, d));

    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition(),
                     [this, s, d] (int r)
                     {
                         if (r >= 1 && r <= (int) std::size (dbs)) core.matrix.setGain (s, d, juce::Decibels::decibelsToGain (dbs[r - 1]));
                         else if (r == 100)                         core.matrix.setGain (s, d, 0.0f);
                         repaint();
                     });
}

void RoutingGrid::mouseDown (const juce::MouseEvent& e)
{
    dragMode = DragMode::None;
    const auto p = e.getPosition();

    // clic sur un en-tête de groupe : replier / déplier
    if (auto* r = rowAt (p.y); r != nullptr && r->header && p.x < rowHeader)
    {
        srcCollapsed[(size_t) r->group] = ! srcCollapsed[(size_t) r->group];
        rebuildLayout();
        return;
    }
    if (auto* c = colAt (p.x); c != nullptr && (c->header || p.y < groupBand))
    {
        dstCollapsed[(size_t) c->group] = ! dstCollapsed[(size_t) c->group];
        rebuildLayout();
        return;
    }

    int s, d;
    if (! cellAt (p, s, d))
        return;

    if (e.mods.isPopupMenu())
    {
        showGainMenu (s, d);
        return;
    }

    dragSrc = s; dragDst = d;
    if (core.matrix.isConnected (s, d) && e.getNumberOfClicks() == 1)
    {
        dragMode = DragMode::Gain;
        dragMoved = false;
        dragStartDb = juce::Decibels::gainToDecibels (core.matrix.getGain (s, d), minDb);
    }
    else
    {
        dragMode = DragMode::Paint;
        dragConnect = true;
        core.matrix.setGain (s, d, 1.0f);
        lastDragSrc = s; lastDragDst = d;
    }
    repaint();
}

void RoutingGrid::mouseDrag (const juce::MouseEvent& e)
{
    if (dragMode == DragMode::Gain)
    {
        const int dy = e.getDistanceFromDragStartY();
        if (! dragMoved && std::abs (dy) < 3)
            return;
        dragMoved = true;
        const float sensitivity = e.mods.isShiftDown() ? 0.05f : 0.25f;   // Maj = réglage fin
        const float db = juce::jlimit (minDb, maxDb, dragStartDb - (float) dy * sensitivity);
        core.matrix.setGain (dragSrc, dragDst, db <= minDb + 0.01f ? juce::Decibels::decibelsToGain (minDb) : juce::Decibels::decibelsToGain (db));
        setTooltip (core.engine.getSourceName (dragSrc) + fr (" → ") + plainName (core.engine.getDestinationName (dragDst)) + " : " + dbText (core.matrix.getGain (dragSrc, dragDst)));
        repaint();
        return;
    }

    int s, d;
    if (dragMode != DragMode::Paint || ! cellAt (e.getPosition(), s, d) || (s == lastDragSrc && d == lastDragDst))
        return;
    core.matrix.setGain (s, d, dragConnect ? 1.0f : 0.0f);
    lastDragSrc = s; lastDragDst = d;
    repaint();
}

void RoutingGrid::mouseUp (const juce::MouseEvent&)
{
    if (dragMode == DragMode::Gain && ! dragMoved)
        core.matrix.setGain (dragSrc, dragDst, 0.0f);   // simple clic sur un point connecté = déconnecter
    dragMode = DragMode::None;
    repaint();
}

void RoutingGrid::mouseDoubleClick (const juce::MouseEvent& e)
{
    int s, d;
    if (cellAt (e.getPosition(), s, d) && ! e.mods.isPopupMenu())
    {
        core.matrix.setGain (s, d, 1.0f);
        repaint();
    }
}

void RoutingGrid::mouseMove (const juce::MouseEvent& e)
{
    int s = -1, d = -1;
    const bool on = cellAt (e.getPosition(), s, d);
    if (! on)
    {
        auto* r = rowAt (e.y);
        auto* c = colAt (e.x);
        s = (r != nullptr && ! r->header) ? r->index : -1;
        d = (c != nullptr && ! c->header && e.y < colHeader) ? c->index : -1;
    }
    if (s != hoverSrc || d != hoverDst)
    {
        hoverSrc = s; hoverDst = d;
        repaint();
    }

    if (on)
    {
        const float gain = core.matrix.getGain (s, d);
        setTooltip (core.engine.getSourceName (s) + fr (" → ") + plainName (core.engine.getDestinationName (d))
                    + (gain > 0.0f ? " : " + dbText (gain) + fr ("  (glisser = gain, clic = couper)") : fr ("  (clic = connecter)")));
    }
    else
        setTooltip ({});
}

void RoutingGrid::mouseExit (const juce::MouseEvent&)
{
    hoverSrc = hoverDst = -1;
    repaint();
}

void RoutingGrid::updateMeters()
{
    for (int d = 0; d < core.engine.getNumDestinations(); ++d)
    {
        const float pk = core.engine.takeDestinationPeak (d);
        outLevels[(size_t) d] = juce::jmax (pk, outLevels[(size_t) d] * 0.85f);
    }
    repaint (rowHeader, colHeader - 8, getWidth() - rowHeader, 6);
}

//==============================================================================
ExternalIoPanel::ExternalIoPanel (AppCore& c) : core (c)
{
    auto heading = [this] (juce::Label& l, const juce::String& t)
    {
        l.setText (t, juce::dontSendNotification);
        l.setFont (juce::FontOptions (13.0f, juce::Font::bold));
        l.setColour (juce::Label::textColourId, Colours::text);
        addAndMakeVisible (l);
    };
    heading (inTitle, fr ("ENTRÉES EXTERNES"));
    heading (outTitle, "SORTIES EXTERNES");

    help.setText (fr ("Comme dans VB-Matrix : le son d'une appli ou de n'importe quel périphérique Windows entre dans la matrice, "
                      "et n'importe quelle colonne peut sortir vers un périphérique (VB-Cable pour Discord / OBS, carte intégrée, HDMI…)."),
                  juce::dontSendNotification);
    help.setFont (juce::FontOptions (11.5f));
    help.setColour (juce::Label::textColourId, Colours::textDim);
    help.setJustificationType (juce::Justification::topLeft);
    addAndMakeVisible (help);

    refreshButton.onClick = [this] { refreshLists(); };
    addAndMakeVisible (refreshButton);

    auto makeCard = [this] (juce::OwnedArray<Card>& arr, const juce::String& prefix, int i)
    {
        auto* card = arr.add (new Card());
        card->title.setText (prefix + juce::String (i + 1), juce::dontSendNotification);
        card->title.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        card->title.setColour (juce::Label::textColourId, Colours::ext);
        card->status.setFont (juce::FontOptions (10.5f));
        card->status.setColour (juce::Label::textColourId, Colours::textDim);
        addAndMakeVisible (card->title);
        addAndMakeVisible (card->status);
        addAndMakeVisible (card->box);
        return card;
    };

    for (int i = 0; i < AudioEngine::numExtIns; ++i)
    {
        auto* card = makeCard (inCards, "IN ", i);
        card->box.onChange = [this, i, card]
        {
            const int id = card->box.getSelectedId();
            if (id == 1)                                                    core.setExtIn (i, AppCore::ExtInKind::None, {});
            else if (id >= 1000 && id < 2000 && id - 1000 < apps.size())    core.setExtIn (i, AppCore::ExtInKind::App, apps[id - 1000].name);
            else if (id >= 2000 && id < 3000 && id - 2000 < inDevices.size()) core.setExtIn (i, AppCore::ExtInKind::Device, inDevices[id - 2000]);
            updateStatus();
            if (onRoutingChanged) onRoutingChanged();
        };
    }
    for (int i = 0; i < AudioEngine::numExtOuts; ++i)
    {
        auto* card = makeCard (outCards, "OUT ", i);
        card->box.onChange = [this, i, card]
        {
            const int id = card->box.getSelectedId();
            if (id == 1)                                                     core.setExtOut (i, {});
            else if (id >= 2000 && id < 3000 && id - 2000 < outDevices.size()) core.setExtOut (i, outDevices[id - 2000]);
            updateStatus();
            if (onRoutingChanged) onRoutingChanged();
        };
    }

    refreshLists();
}

void ExternalIoPanel::fillInBox (int slot)
{
    auto& box = inCards[slot]->box;
    box.clear (juce::dontSendNotification);
    box.addItem (fr ("— libre —"), 1);

    const auto kind = core.getExtInKind (slot);
    const auto target = core.getExtInTarget (slot);
    int selected = kind == AppCore::ExtInKind::None ? 1 : 0;

    box.addSectionHeading ("Applis qui jouent du son");
    if (! AppCapture::isSupported())
        box.addItem (fr ("(Windows 10 2004 ou plus récent requis)"), 999);
    for (int i = 0; i < apps.size(); ++i)
    {
        box.addItem (apps[i].name, 1000 + i);
        if (kind == AppCore::ExtInKind::App && apps[i].name.equalsIgnoreCase (target))
            selected = 1000 + i;
    }
    box.setItemEnabled (999, false);

    box.addSectionHeading (fr ("Périphériques d'entrée"));
    for (int i = 0; i < inDevices.size(); ++i)
    {
        box.addItem (inDevices[i], 2000 + i);
        if (kind == AppCore::ExtInKind::Device && inDevices[i] == target)
            selected = 2000 + i;
    }

    if (selected == 0)   // mémorisé mais absent pour l'instant (appli fermée, périphérique débranché)
    {
        box.addSeparator();
        box.addItem (target + (kind == AppCore::ExtInKind::App ? fr ("  (appli fermée)") : "  (absent)"), 3000);
        selected = 3000;
    }
    box.setSelectedId (selected, juce::dontSendNotification);
}

void ExternalIoPanel::fillOutBox (int slot)
{
    auto& box = outCards[slot]->box;
    box.clear (juce::dontSendNotification);
    box.addItem (fr ("— libre —"), 1);

    const auto current = core.getExtOutDevice (slot);
    int selected = current.isEmpty() ? 1 : 0;

    box.addSectionHeading (fr ("Périphériques de sortie"));
    for (int i = 0; i < outDevices.size(); ++i)
    {
        box.addItem (outDevices[i], 2000 + i);
        if (outDevices[i] == current)
            selected = 2000 + i;
    }
    if (selected == 0)
    {
        box.addSeparator();
        box.addItem (current + "  (absent)", 3000);
        selected = 3000;
    }
    box.setSelectedId (selected, juce::dontSendNotification);
}

void ExternalIoPanel::refreshLists()
{
    apps = AppCapture::listAudioApps();
    inDevices = core.listInputDevices();
    outDevices = core.listOutputDevices();
    for (int i = 0; i < inCards.size(); ++i)  fillInBox (i);
    for (int i = 0; i < outCards.size(); ++i) fillOutBox (i);
    updateStatus();
}

void ExternalIoPanel::updateStatus()
{
    auto apply = [] (Card& c, const juce::String& text)
    {
        const bool active = text.startsWith ("Actif") || text.startsWith ("Capture");
        const bool idle = text == "Libre";
        c.status.setText (text, juce::dontSendNotification);
        c.status.setColour (juce::Label::textColourId, active ? Colours::on : idle ? Colours::textDim : Colours::solo);
    };
    for (int i = 0; i < inCards.size(); ++i)  apply (*inCards[i], core.getExtInStatus (i));
    for (int i = 0; i < outCards.size(); ++i) apply (*outCards[i], core.getExtOutStatus (i));
    repaint();
}

int ExternalIoPanel::getIdealHeight() const
{
    return 8 + 26 + 58 + 30 + inCards.size() * 54 + 20 + 26 + outCards.size() * 54 + 12;
}

void ExternalIoPanel::paint (juce::Graphics& g)
{
    g.fillAll (Colours::panel);
    auto drawCard = [&g] (const Card& c, bool active)
    {
        auto r = c.title.getBounds().getUnion (c.status.getBounds()).getUnion (c.box.getBounds()).expanded (6, 4).toFloat();
        g.setColour (Colours::panelLight);
        g.fillRoundedRectangle (r, 5.0f);
        g.setColour (active ? Colours::ext : Colours::border);
        g.fillRoundedRectangle (r.removeFromLeft (3.0f), 1.5f);
    };
    for (auto* c : inCards)  drawCard (*c, c->status.getText() != "Libre");
    for (auto* c : outCards) drawCard (*c, c->status.getText() != "Libre");
}

void ExternalIoPanel::resized()
{
    auto r = getLocalBounds().reduced (12, 8);
    auto top = r.removeFromTop (26);
    refreshButton.setBounds (top.removeFromRight (96).reduced (0, 1));
    inTitle.setBounds (top);
    help.setBounds (r.removeFromTop (58));
    r.removeFromTop (6);

    auto layoutCard = [] (Card& c, juce::Rectangle<int> area)
    {
        area = area.reduced (8, 4);
        auto line1 = area.removeFromTop (26);
        c.title.setBounds (line1.removeFromLeft (52));
        c.box.setBounds (line1);
        c.status.setBounds (area.withTrimmedLeft (52));
    };

    for (auto* c : inCards)
        layoutCard (*c, r.removeFromTop (54));
    r.removeFromTop (20);
    outTitle.setBounds (r.removeFromTop (26));
    for (auto* c : outCards)
        layoutCard (*c, r.removeFromTop (54));
}

//==============================================================================
RoutingView::RoutingView (AppCore& c) : core (c), grid (c), ioPanel (c)
{
    title.setText ("MATRICE DE ROUTAGE", juce::dontSendNotification);
    title.setFont (juce::FontOptions (16.0f, juce::Font::bold));
    title.setColour (juce::Label::textColourId, Colours::text);

    help.setText (fr ("Clic = connecter · glisser sur un point = gain · double-clic = 0 dB · clic droit = gains · clic sur un groupe = replier"),
                  juce::dontSendNotification);
    help.setFont (juce::FontOptions (12.0f));
    help.setColour (juce::Label::textColourId, Colours::textDim);

    resetButton.setTooltip (fr ("Master → sorties 1-2, tout le reste effacé"));
    resetButton.onClick = [this] { core.engine.applyDefaultRouting(); grid.repaint(); };
    directButton.setTooltip (fr ("Chaque entrée de l'interface vers la sortie de même numéro"));
    directButton.onClick = [this]
    {
        for (int i = 0; i < juce::jmin (core.engine.getNumOutputs(), core.engine.getNumChannels()); ++i)
            core.matrix.setGain (core.engine.sourceForInput (i), core.engine.destForOutput (i), 1.0f);
        grid.repaint();
    };
    clearButton.onClick = [this] { core.matrix.clear(); grid.repaint(); };
    foldButton.onClick = [this] { grid.setAllCollapsed (true); };
    unfoldButton.onClick = [this] { grid.setAllCollapsed (false); };

    for (auto* comp : std::initializer_list<juce::Component*> { &title, &help, &resetButton, &directButton, &clearButton,
                                                                &foldButton, &unfoldButton, &viewport, &sideViewport })
        addAndMakeVisible (comp);

    viewport.setViewedComponent (&grid, false);
    viewport.setScrollBarsShown (true, true);
    sideViewport.setViewedComponent (&ioPanel, false);
    sideViewport.setScrollBarsShown (true, false);
    ioPanel.onRoutingChanged = [this] { grid.repaint(); };

    startTimerHz (20);
}

void RoutingView::paint (juce::Graphics& g)
{
    g.fillAll (Colours::background);
    g.setColour (Colours::border);
    g.drawRect (viewport.getBounds().expanded (1));
    g.drawRect (sideViewport.getBounds().expanded (1));
}

void RoutingView::resized()
{
    auto r = getLocalBounds().reduced (12, 10);
    auto top = r.removeFromTop (30);
    title.setBounds (top.removeFromLeft (220));
    for (auto* b : { &unfoldButton, &foldButton, &clearButton, &directButton, &resetButton })
    {
        b->setBounds (top.removeFromRight (b == &directButton ? 150 : 112).reduced (2, 1));
        top.removeFromRight (2);
    }
    help.setBounds (r.removeFromTop (24));
    r.removeFromTop (6);

    auto side = r.removeFromRight (360);
    r.removeFromRight (12);
    sideViewport.setBounds (side);
    ioPanel.setSize (side.getWidth() - sideViewport.getScrollBarThickness(), ioPanel.getIdealHeight());

    viewport.setBounds (r);
}

void RoutingView::timerCallback()
{
    if (grid.needsRebuild())
        grid.rebuildLayout();
    grid.updateMeters();

    if (--statusCountdown <= 0)
    {
        statusCountdown = 10;
        if (++retryCountdown >= 6)   // toutes les 3 s : rebrancher ce qui attendait
        {
            retryCountdown = 0;
            core.retryPendingExternal();
        }
        ioPanel.updateStatus();
        grid.repaint (0, 0, RoutingGrid::rowHeader, grid.getHeight());   // noms des entrées externes
    }
}

} // namespace diligence
