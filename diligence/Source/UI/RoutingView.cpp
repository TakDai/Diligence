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

    /** Nom d'une paire stéréo : "Casque L" + "Casque R" -> "Casque" ; "Out 1" + "Out 2" -> "Out 1-2". */
    juce::String pairName (const juce::String& left, const juce::String& right)
    {
        if (left.endsWith (" L") && right.endsWith (" R"))
            return left.dropLastCharacters (2);
        return left + "-" + right.fromLastOccurrenceOf (" ", false, false);
    }
}

//==============================================================================
RoutingGrid::RoutingGrid (AppCore& c) : core (c)
{
    srcCollapsed[3] = true;   // entrées directes (brutes) repliées par défaut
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

void RoutingGrid::setStereoView (bool s)
{
    stereo = s;
    rebuildLayout();
}

void RoutingGrid::rebuildLayout()
{
    auto& e = core.engine;
    const int n = e.getNumChannels();

    // Une seule grille : avec VB-Matrix, ses 8 VBMatrix In (où jouent les applis) sont des lignes et ses 8 VBMatrix Out
    // (micros virtuels pour Discord, OBS…) des colonnes, à côté de tout le reste.
    const int vb = core.isVbFixed() ? AppCore::numVb : 0;
    srcGroups = {
        { "MASTER",                         Colours::master, e.sourceForMaster (0),   2, true },
        { "BUS",                            Colours::bus,    e.sourceForBus (0, 0),   AudioEngine::numBuses * 2, true },
        { fr ("VB-MATRIX IN (le son des applis Windows)"), Colours::ext, e.sourceForExtIn (0, 0), vb * 2, true, true },
        { fr ("APPLIS & PÉRIPHÉRIQUES (IN)"), Colours::ext,  e.sourceForExtIn (vb, 0), (AudioEngine::numExtIns - vb) * 2, true },
        { fr ("ENTRÉES DIRECTES (brutes)"), Colours::mic,    e.sourceForInput (0),    n, false },
        { fr ("VOIES DE LA CONSOLE"),       Colours::line,   e.sourceForStrip (0),    n, false },
    };
    dstGroups = {
        { "BUS",                       Colours::bus,    e.destForBus (0, 0),    AudioEngine::numBuses * 2, true },
        { fr ("VB-MATRIX OUT (micros virtuels)"), Colours::ext, e.destForExtOut (0, 0), vb * 2, true, true },
        { "WINDOWS (OUT)",             Colours::ext,    e.destForExtOut (vb, 0), (AudioEngine::numExtOuts - vb) * 2, true },
        { "SORTIES TASCAM",            Colours::output, e.destForOutput (0),    e.getNumOutputs(), true },
    };

    const int rowH = stereo ? cell + 4 : cell;
    rows.clear();
    int y = colHeader;
    for (int gi = 0; gi < (int) srcGroups.size(); ++gi)
    {
        auto& grp = srcGroups[(size_t) gi];
        if (grp.count <= 0) continue;
        rows.push_back ({ -1, gi, y, groupBand, true, 1 });
        y += groupBand;
        if (srcCollapsed[(size_t) gi])
            continue;
        const int step = (stereo || grp.vb) && grp.stereo ? 2 : 1;
        for (int i = 0; i + step <= grp.count; i += step)
        {
            rows.push_back ({ grp.first + i, gi, y, rowH, false, step });
            y += rowH;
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
            cols.push_back ({ -1, gi, x, groupBand + 4, true, 1 });
            x += groupBand + 4;
        }
        else
        {
            const int step = (stereo || grp.vb) && grp.stereo ? 2 : 1;
            const int w = stereo || grp.vb ? cell + 14 : cell;
            for (int i = 0; i + step <= grp.count; i += step)
            {
                cols.push_back ({ grp.first + i, gi, x, w, false, step });
                x += w;
            }
        }
        x += 4;
    }

    layoutSources = e.getNumSources();
    layoutDests = e.getNumDestinations();
    setSize (x + 1, y + 1);
    repaint();
}

std::vector<std::pair<int, int>> RoutingGrid::links (const Slot& r, const Slot& c) const
{
    // Patch stéréo : L→L et R→R ; une source mono va sur les deux côtés ; une paire vers une sortie mono se somme.
    std::vector<std::pair<int, int>> out;
    if (r.width == 2 && c.width == 2)      { out.push_back ({ r.index, c.index }); out.push_back ({ r.index + 1, c.index + 1 }); }
    else if (r.width == 1 && c.width == 2) { out.push_back ({ r.index, c.index }); out.push_back ({ r.index, c.index + 1 }); }
    else if (r.width == 2 && c.width == 1) { out.push_back ({ r.index, c.index }); out.push_back ({ r.index + 1, c.index }); }
    else                                   out.push_back ({ r.index, c.index });
    return out;
}

int RoutingGrid::vbOfRow (const Slot& r) const { return (r.index - core.engine.sourceForExtIn (0, 0)) / 2; }
int RoutingGrid::vbOfCol (const Slot& c) const { return (c.index - core.engine.destForExtOut (0, 0)) / 2; }

RoutingGrid::CellState RoutingGrid::stateOf (const Slot& r, const Slot& c) const
{
    CellState st;
    if (isVbRow (r) && isVbCol (c))   // point de VB-Matrix : VBMatrix In n → VBMatrix Out m
    {
        st.total = 1;
        if (core.isVbPatched (vbOfRow (r), vbOfCol (c))) { st.connected = 1; st.gain = 1.0f; }
        return st;
    }
    for (auto [s, d] : links (r, c))
    {
        const float gn = core.matrix.getGain (s, d);
        st.total++;
        if (gn > 0.0f) { st.connected++; st.gain = juce::jmax (st.gain, gn); st.dry = st.dry || core.matrix.isDry (s, d); st.mono = st.mono || core.matrix.isMono (s, d); st.fx = st.fx || core.matrix.isFx (s, d); }
    }
    return st;
}

bool RoutingGrid::canBeDry (const Slot& r) const
{
    if (isVbRow (r))
        return false;
    auto& e = core.engine;
    return e.isBusSource (r.index) || (r.index >= e.sourceForStrip (0) && r.index < e.sourceForStrip (e.getNumChannels()));
}

bool RoutingGrid::canBeFx (const Slot& r) const
{
    auto& e = core.engine;
    return ! isVbRow (r) && r.index >= e.sourceForInput (0) && r.index < e.sourceForInput (e.getNumChannels());
}

void RoutingGrid::setGain (const Slot& r, const Slot& c, float gain)
{
    if (isVbRow (r) && isVbCol (c))
    {
        core.setVbPatched (vbOfRow (r), vbOfCol (c), gain > 0.0f);
        return;
    }
    for (auto [s, d] : links (r, c))
        if (core.engine.isRoutable (s, d))
            core.matrix.setGain (s, d, gain);
    if (gain > 0.0f)
    {
        // en coulisses : le son d'un VBMatrix In arrive par son VBMatrix Out, et ce qu'on envoie vers un VBMatrix Out
        // entre par son VBMatrix In ; le point VB-Matrix n → n doit exister
        if (isVbRow (r) && ! core.isVbPatched (vbOfRow (r), vbOfRow (r))) core.setVbPatched (vbOfRow (r), vbOfRow (r), true);
        if (isVbCol (c) && ! core.isVbPatched (vbOfCol (c), vbOfCol (c))) core.setVbPatched (vbOfCol (c), vbOfCol (c), true);
    }
}

juce::String RoutingGrid::rowName (const Slot& r) const
{
    if (isVbRow (r))
        return core.vbInLabel (vbOfRow (r));
    if (r.width == 2)
        return pairName (core.engine.getSourceName (r.index), core.engine.getSourceName (r.index + 1));
    return core.engine.getSourceName (r.index);
}

juce::String RoutingGrid::colName (const Slot& c) const
{
    if (isVbCol (c))
        return core.vbOutLabel (vbOfCol (c));
    if (c.width == 2)
        return pairName (plainName (core.engine.getDestinationName (c.index)), plainName (core.engine.getDestinationName (c.index + 1)));
    return plainName (core.engine.getDestinationName (c.index));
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

bool RoutingGrid::cellAt (juce::Point<int> p, const Slot*& row, const Slot*& col) const
{
    row = rowAt (p.y);
    col = colAt (p.x);
    if (row == nullptr || col == nullptr || row->header || col->header || p.x < rowHeader || p.y < colHeader)
        return false;
    return core.engine.isRoutable (row->index, col->index);
}

void RoutingGrid::paint (juce::Graphics& g)
{
    g.fillAll (Colours::background);
    const int w = getWidth(), h = getHeight();

    auto groupHasConnection = [this] (const Group& sg, int srcOnly, const Group& dg, int dstOnly)
    {
        for (int s = sg.first; s < sg.first + sg.count; ++s)
        {
            if (srcOnly >= 0 && s != srcOnly && s != srcOnly + 1) continue;
            for (int d = dg.first; d < dg.first + dg.count; ++d)
            {
                if (dstOnly >= 0 && d != dstOnly && d != dstOnly + 1) continue;
                if (core.matrix.isConnected (s, d)) return true;
            }
        }
        return false;
    };

    // ---- lignes ----
    int stripe = 0;
    for (auto& r : rows)
    {
        auto& grp = srcGroups[(size_t) r.group];
        if (r.header)
        {
            stripe = 0;
            g.setColour (grp.colour.withAlpha (0.14f));
            g.fillRect (0, r.pos, w, r.size);
            g.setColour (grp.colour);
            g.fillRect (0, r.pos, 4, r.size);
            g.setFont (juce::FontOptions (11.5f, juce::Font::bold));
            const auto arrow = juce::String (juce::CharPointer_UTF8 (srcCollapsed[(size_t) r.group] ? "\xe2\x96\xb8  " : "\xe2\x96\xbe  "));
            g.drawText (arrow + grp.name, 10, r.pos, rowHeader - 12, r.size, juce::Justification::centredLeft, true);
            continue;
        }

        g.setColour ((stripe++ % 2) ? Colours::panel : Colours::panel.darker (0.18f));
        g.fillRect (0, r.pos, w, r.size);
        g.setColour (sourceColour (r.index));
        g.fillRect (0, r.pos, 4, r.size);
        const bool hot = hoverRow == &r - rows.data();
        g.setColour (hot ? Colours::text : Colours::text.withAlpha (0.88f));
        g.setFont (juce::FontOptions (13.0f, hot ? juce::Font::bold : juce::Font::plain));
        g.drawText (rowName (r), 12, r.pos, rowHeader - 40, r.size, juce::Justification::centredLeft, true);
        if (r.width == 2)
        {
            g.setColour (Colours::textDim);
            g.setFont (juce::FontOptions (9.5f, juce::Font::bold));
            g.drawText ("ST", rowHeader - 28, r.pos, 22, r.size, juce::Justification::centredRight);
        }
    }

    // ---- croix de survol ----
    if (juce::isPositiveAndBelow (hoverRow, (int) rows.size()) && ! rows[(size_t) hoverRow].header)
    {
        g.setColour (Colours::accent.withAlpha (0.12f));
        g.fillRect (0, rows[(size_t) hoverRow].pos, w, rows[(size_t) hoverRow].size);
    }
    if (juce::isPositiveAndBelow (hoverCol, (int) cols.size()) && ! cols[(size_t) hoverCol].header)
    {
        g.setColour (Colours::accent.withAlpha (0.12f));
        g.fillRect (cols[(size_t) hoverCol].pos, 0, cols[(size_t) hoverCol].size, h);
    }

    // ---- en-têtes de colonnes ----
    g.setColour (Colours::panel);
    g.fillRect (rowHeader, 0, w - rowHeader, colHeader - 1);
    for (size_t gi = 0; gi < dstGroups.size(); ++gi)
    {
        auto& grp = dstGroups[gi];
        int x0 = -1, x1 = -1;
        for (auto& c : cols)
            if (c.group == (int) gi) { if (x0 < 0) x0 = c.pos; x1 = c.pos + c.size; }
        if (x0 < 0) continue;

        if (dstCollapsed[gi])
        {
            g.setColour (grp.colour.withAlpha (0.14f));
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

        g.setColour (grp.colour.withAlpha (0.20f));
        g.fillRect (x0, 0, x1 - x0, groupBand);
        g.setColour (grp.colour);
        g.fillRect (x0, groupBand - 2, x1 - x0, 2);
        g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        g.drawText (juce::String (juce::CharPointer_UTF8 ("\xe2\x96\xbe ")) + grp.name, x0 + 4, 0, x1 - x0 - 8, groupBand - 2,
                    juce::Justification::centred, true);
    }

    for (size_t ci = 0; ci < cols.size(); ++ci)
    {
        auto& c = cols[ci];
        if (c.header) continue;
        const bool hot = hoverCol == (int) ci;
        g.saveState();
        g.addTransform (juce::AffineTransform::rotation (-juce::MathConstants<float>::halfPi, (float) c.pos + c.size * 0.5f, colHeader - 12.0f));
        g.setColour (hot ? Colours::text : Colours::text.withAlpha (0.88f));
        g.setFont (juce::FontOptions (12.5f, hot ? juce::Font::bold : juce::Font::plain));
        g.drawText (colName (c), c.pos + c.size / 2, colHeader - 12 - c.size / 2, colHeader - groupBand - 16, c.size,
                    juce::Justification::centredLeft, true);
        g.restoreState();

        // vu-mètre de colonne (max des deux côtés en stéréo)
        float pk = outLevels[(size_t) c.index];
        if (c.width == 2) pk = juce::jmax (pk, outLevels[(size_t) c.index + 1]);
        const float lvl = juce::jmap (juce::Decibels::gainToDecibels (pk, -60.0f), -60.0f, 0.0f, 0.0f, 1.0f);
        g.setColour (Colours::raised);
        g.fillRect (c.pos + 3, colHeader - 7, c.size - 6, 4);
        g.setColour (lvl > 0.95f ? Colours::mute : Colours::on);
        g.fillRect ((float) c.pos + 3.0f, (float) colHeader - 7.0f, (c.size - 6.0f) * lvl, 4.0f);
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
                // groupe replié : un point signale au moins une connexion à l'intérieur
                const auto& sg = srcGroups[(size_t) r.group];
                const auto& dg = dstGroups[(size_t) c.group];
                bool any = false;
                if (r.header && ! c.header)      any = srcCollapsed[(size_t) r.group] && groupHasConnection (sg, -1, dg, c.index);
                else if (c.header && ! r.header) any = groupHasConnection (sg, r.index, dg, -1);
                if (any)
                {
                    g.setColour ((r.header ? sg.colour : sourceColour (r.index)).withAlpha (0.9f));
                    g.fillRect (box.toFloat().withSizeKeepingCentre (7.0f, 7.0f));
                }
                continue;
            }

            if (! core.engine.isRoutable (r.index, c.index))
            {
                g.setColour (Colours::background.withAlpha (0.7f));
                g.fillRect (box.reduced (1));
                continue;   // bus -> bus interdit (pas de boucle)
            }

            auto rf = box.reduced (3).toFloat();
            const auto st = stateOf (r, c);
            if (st.connected > 0)
            {
                const float db = juce::Decibels::gainToDecibels (st.gain);
                const auto col = sourceColour (r.index);
                g.setColour (col.withAlpha (juce::jmap (juce::jlimit (minDb, 0.0f, db), minDb, 0.0f, 0.35f, 1.0f)));
                if (st.connected < st.total)
                {
                    // connexion partielle (un seul côté de la paire) : moitié remplie
                    g.fillRect (rf.withWidth (rf.getWidth() * 0.5f));
                    g.setColour (col);
                    g.drawRect (rf, 1.0f);
                }
                else
                    g.fillRect (rf);
                if (db > 0.05f)
                {
                    g.setColour (Colours::mute);
                    g.drawRect (rf, 1.5f);
                }
                if (st.dry)   // envoi sans effets : coin sombre en haut à droite
                {
                    juce::Path corner;
                    corner.addTriangle (rf.getRight() - 9.0f, rf.getY(), rf.getRight(), rf.getY(), rf.getRight(), rf.getY() + 9.0f);
                    g.setColour (juce::Colours::black.withAlpha (0.8f));
                    g.fillPath (corner);
                }
                if (st.fx)   // entrée brute avec les effets de sa voie : coin orange en haut à droite
                {
                    juce::Path corner;
                    corner.addTriangle (rf.getRight() - 10.0f, rf.getY(), rf.getRight(), rf.getY(), rf.getRight(), rf.getY() + 10.0f);
                    g.setColour (juce::Colours::black.withAlpha (0.8f));
                    g.strokePath (corner, juce::PathStrokeType (1.0f));
                    g.setColour (Colours::lcd);
                    g.fillPath (corner);
                }
                if (st.mono)   // envoi en mono (G+D mélangés) : point sombre en bas à gauche
                {
                    g.setColour (juce::Colours::black.withAlpha (0.8f));
                    g.fillEllipse (rf.getX() + 2.5f, rf.getBottom() - 8.5f, 6.0f, 6.0f);
                }
                const int rounded = juce::roundToInt (db);
                if (rounded != 0)
                {
                    g.setColour (db > -20.0f ? juce::Colours::black.withAlpha (0.85f) : Colours::text);
                    g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
                    g.drawText (rounded > 0 ? "+" + juce::String (rounded) : juce::String (rounded), box, juce::Justification::centred);
                }
            }
            else
            {
                const bool hot = (&r - rows.data()) == hoverRow || (&c - cols.data()) == hoverCol;
                g.setColour (Colours::raised.withAlpha (hot ? 0.95f : 0.5f));
                g.fillRect (rf.reduced (2.0f));
            }
        }

    // ---- séparations ----
    g.setColour (Colours::border);
    for (auto& r : rows)
        if (r.header)
            g.drawHorizontalLine (r.pos, 0.0f, (float) w);
    g.drawHorizontalLine (colHeader - 1, 0.0f, (float) w);
    g.drawVerticalLine (rowHeader - 1, 0.0f, (float) h);
    for (size_t i = 1; i < cols.size(); ++i)
        if (cols[i].group != cols[i - 1].group)
            g.drawVerticalLine (cols[i].pos - 2, 0.0f, (float) h);

    // coin haut-gauche : légende
    g.setColour (Colours::panel);
    g.fillRect (0, 0, rowHeader - 1, colHeader - 1);
    g.setColour (Colours::textDim);
    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    g.drawText (fr ("DESTINATIONS  →"), 12, colHeader - 52, rowHeader - 20, 18, juce::Justification::centredRight);
    g.drawText (fr ("SOURCES  ↓"), 12, colHeader - 26, rowHeader - 20, 18, juce::Justification::centredLeft);
}

void RoutingGrid::showGainMenu (const Slot& r, const Slot& c)
{
    juce::PopupMenu m;
    m.addSectionHeader (rowName (r) + fr ("  →  ") + colName (c));
    static const float dbs[] = { 6.0f, 3.0f, 0.0f, -3.0f, -6.0f, -10.0f, -12.0f, -18.0f, -24.0f };
    const auto st = stateOf (r, c);
    for (int i = 0; i < (int) std::size (dbs); ++i)
    {
        const bool ticked = st.connected > 0 && std::abs (juce::Decibels::gainToDecibels (st.gain) - dbs[i]) < 0.05f;
        m.addItem (i + 1, (dbs[i] > 0 ? "+" : "") + juce::String (dbs[i], 0) + " dB", true, ticked);
    }
    m.addSeparator();
    m.addItem (100, fr ("Déconnecter"), st.connected > 0);
    if (canBeDry (r))
    {
        m.addSeparator();
        m.addItem (103, fr ("Avec les effets de la source"), st.connected > 0, st.connected > 0 && ! st.dry);
        m.addItem (104, fr ("Sans les effets de la source (coin noir)"), st.connected > 0, st.dry);
    }
    if (canBeFx (r))
    {
        m.addSeparator();
        m.addItem (107, fr ("Son brut de l'entrée"), st.connected > 0, st.connected > 0 && ! st.fx);
        m.addItem (108, fr ("Avec les effets de la voie (avant fader, coin orange)"), st.connected > 0, st.fx);
    }
    if (! (isVbRow (r) && isVbCol (c)))
    {
        m.addSeparator();
        m.addItem (105, fr ("Stéréo"), st.connected > 0, st.connected > 0 && ! st.mono);
        m.addItem (106, fr ("Mono : gauche et droite mélangées (point noir)"), st.connected > 0, st.mono);
    }
    m.addSeparator();
    m.addItem (101, fr ("Déconnecter toute la ligne « ") + rowName (r) + fr (" »"));
    m.addItem (102, fr ("Déconnecter toute la colonne « ") + colName (c) + fr (" »"));

    const int ri = (int) (&r - rows.data()), ci = (int) (&c - cols.data());
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition(),
                     [this, ri, ci] (int res)
                     {
                         if (! juce::isPositiveAndBelow (ri, (int) rows.size()) || ! juce::isPositiveAndBelow (ci, (int) cols.size()))
                             return;
                         const auto& rr = rows[(size_t) ri];
                         const auto& cc = cols[(size_t) ci];
                         if (res >= 1 && res <= (int) std::size (dbs)) setGain (rr, cc, juce::Decibels::decibelsToGain (dbs[res - 1]));
                         else if (res == 100) setGain (rr, cc, 0.0f);
                         else if (res == 101) { for (auto& c2 : cols) if (! c2.header) setGain (rr, c2, 0.0f); }
                         else if (res == 102) { for (auto& r2 : rows) if (! r2.header) setGain (r2, cc, 0.0f); }
                         else if (res == 103 || res == 104)
                             for (auto [s, d] : links (rr, cc))
                                 core.matrix.setDry (s, d, res == 104);
                         else if (res == 107 || res == 108)
                             for (auto [s, d] : links (rr, cc))
                                 core.matrix.setFx (s, d, res == 108);
                         else if (res == 105 || res == 106)
                             for (auto [s, d] : links (rr, cc))
                                 core.matrix.setMono (s, d, res == 106);
                         repaint();
                     });
}

void RoutingGrid::mouseDown (const juce::MouseEvent& e)
{
    dragMode = DragMode::None;
    const auto p = e.getPosition();

    // en-tête de groupe : replier / déplier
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

    const Slot* r = nullptr;
    const Slot* c = nullptr;
    if (! cellAt (p, r, c))
        return;

    if (e.mods.isPopupMenu())
    {
        showGainMenu (*r, *c);
        return;
    }

    dragRow = (int) (r - rows.data());
    dragCol = (int) (c - cols.data());
    const auto st = stateOf (*r, *c);
    if (st.connected > 0 && e.getNumberOfClicks() == 1)
    {
        dragMode = DragMode::Gain;
        dragMoved = false;
        dragStartDb = juce::Decibels::gainToDecibels (st.gain, minDb);
    }
    else
    {
        dragMode = DragMode::Paint;
        setGain (*r, *c, 1.0f);
        lastPaintRow = dragRow; lastPaintCol = dragCol;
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
        auto& r = rows[(size_t) dragRow];
        auto& c = cols[(size_t) dragCol];
        setGain (r, c, juce::Decibels::decibelsToGain (db));
        setTooltip (rowName (r) + fr (" → ") + colName (c) + " : " + dbText (juce::Decibels::decibelsToGain (db)));
        repaint();
        return;
    }

    const Slot* r = nullptr;
    const Slot* c = nullptr;
    if (dragMode != DragMode::Paint || ! cellAt (e.getPosition(), r, c))
        return;
    const int ri = (int) (r - rows.data()), ci = (int) (c - cols.data());
    if (ri == lastPaintRow && ci == lastPaintCol)
        return;
    setGain (*r, *c, 1.0f);
    lastPaintRow = ri; lastPaintCol = ci;
    repaint();
}

void RoutingGrid::mouseUp (const juce::MouseEvent&)
{
    if (dragMode == DragMode::Gain && ! dragMoved)
        setGain (rows[(size_t) dragRow], cols[(size_t) dragCol], 0.0f);   // simple clic sur un point connecté = déconnecter
    dragMode = DragMode::None;
    repaint();
}

void RoutingGrid::mouseDoubleClick (const juce::MouseEvent& e)
{
    const Slot* r = nullptr;
    const Slot* c = nullptr;
    if (cellAt (e.getPosition(), r, c) && ! e.mods.isPopupMenu())
    {
        setGain (*r, *c, 1.0f);
        repaint();
    }
}

void RoutingGrid::mouseMove (const juce::MouseEvent& e)
{
    const Slot* r = nullptr;
    const Slot* c = nullptr;
    const bool on = cellAt (e.getPosition(), r, c);
    if (! on)
    {
        r = rowAt (e.y);
        c = colAt (e.x);
        if (r != nullptr && r->header) r = nullptr;
        if (c != nullptr && (c->header || e.y >= colHeader)) c = nullptr;
    }
    const int ri = r != nullptr ? (int) (r - rows.data()) : -1;
    const int ci = c != nullptr ? (int) (c - cols.data()) : -1;
    if (ri != hoverRow || ci != hoverCol)
    {
        hoverRow = ri; hoverCol = ci;
        repaint();
    }

    if (on)
    {
        const auto st = stateOf (*r, *c);
        setTooltip (rowName (*r) + fr (" → ") + colName (*c)
                    + (st.connected > 0 ? " : " + dbText (st.gain) + fr ("  (glisser = gain, clic = couper)") : fr ("  (clic = connecter)")));
    }
    else
        setTooltip ({});
}

void RoutingGrid::mouseExit (const juce::MouseEvent&)
{
    hoverRow = hoverCol = -1;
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

    refreshButton.onClick = [this] { core.rescanSystem(); refreshLists(); };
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
        g.fillRect (r);
        g.setColour (active ? Colours::ext : Colours::border);
        g.fillRect (r.removeFromLeft (3.0f));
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
RoutingView::RoutingView (AppCore& c)
    : appsAnim (*this, [this]
      {
          if (! appsShown && appsAnim.value() <= 0.01f)
              appsViewport.setVisible (false);
          resized();
          repaint();
      }, 220.0),
      core (c), flow (c), apps (c), grid (c), ioPanel (c)
{
    // Deux façons de voir le même patch : GROUPES (cartes lisibles, par défaut) ou GRILLE (tous les points)
    for (auto* b : { &groupsButton, &gridButton })
    {
        b->setRadioGroupId (2002);
        b->setClickingTogglesState (true);
        b->getProperties().set ("nav", true);
        addAndMakeVisible (b);
    }
    groupsButton.setTooltip (fr ("Vue simple : un groupe = ce qu'il reçoit, son volume, où il part"));
    gridButton.setTooltip (fr ("Tout le patch au même endroit : la grille de Diligence, la grille VB-Matrix et la sortie Windows de chaque appli"));
    navIndicator.setButtons ({ &groupsButton, &gridButton });
    groupsButton.onClick = [this] { setSimpleMode (true); };
    gridButton.onClick = [this] { setSimpleMode (false); };
    // La grille VB-Matrix et la sortie Windows de chaque appli font partie de la GRILLE (plus d'onglet à part) :
    // un bandeau repliable sous la grille de Diligence.
    appsFold.setTooltip (fr ("Sortie Windows de chaque appli (sons système compris) et lancement de VB-Matrix ; la grille VB-Matrix est dans la grille au-dessus"));
    appsFold.onClick = [this]
    {
        appsShown = ! appsShown;
        if (appsShown) apps.refresh (true);
        appsViewport.setVisible (! simpleMode);
        appsAnim.animateTo (appsShown ? 1.0f : 0.0f);   // le bandeau s'ouvre / se replie en glissant
        resized();
        repaint();
    };
    appsAnim.jumpTo (appsShown ? 1.0f : 0.0f);
    addChildComponent (appsFold);
    apps.showVbGrid = false;   // la grille VB-Matrix fait partie de la grille principale
    appsViewport.setViewedComponent (&apps, false);
    appsViewport.setScrollBarsShown (true, true);
    apps.onIdealSizeChanged = [this] { if (! simpleMode) resized(); };
    addChildComponent (appsViewport);
    flowViewport.setViewedComponent (&flow, false);
    flowViewport.setScrollBarsShown (true, true);
    addAndMakeVisible (flowViewport);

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

    // Vue stéréo (par défaut) ou mono : bouton segmenté
    for (auto* b : { &stereoButton, &monoButton })
    {
        b->setRadioGroupId (2001);
        b->setClickingTogglesState (true);
        b->setColour (juce::TextButton::buttonOnColourId, Colours::accent);
    }
    stereoButton.setToggleState (true, juce::dontSendNotification);
    stereoButton.setTooltip (fr ("Une ligne par source stéréo, une colonne par paire : un clic patche L et R d'un coup"));
    monoButton.setTooltip (fr ("Chaque canal séparément (L et R), pour les routages particuliers"));
    stereoButton.onClick = [this] { grid.setStereoView (true); };
    monoButton.onClick = [this] { grid.setStereoView (false); };
    title.setText ("VUE", juce::dontSendNotification);
    title.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    title.setColour (juce::Label::textColourId, Colours::textDim);

    for (auto* comp : std::initializer_list<juce::Component*> { &title, &stereoButton, &monoButton, &resetButton, &directButton, &clearButton,
                                                                &foldButton, &unfoldButton, &viewport, &sideViewport })
        addAndMakeVisible (comp);

    viewport.setViewedComponent (&grid, false);
    viewport.setScrollBarsShown (true, true);
    sideViewport.setViewedComponent (&ioPanel, false);
    sideViewport.setScrollBarsShown (true, false);
    ioPanel.onRoutingChanged = [this] { grid.repaint(); };

    startTimerHz (20);
    setSimpleMode (true);
}

void RoutingView::setSimpleMode (bool simple)
{
    simpleMode = simple;
    groupsButton.setToggleState (simple, juce::dontSendNotification);
    gridButton.setToggleState (! simple, juce::dontSendNotification);
    navIndicator.update();
    appsFold.setVisible (! simple);
    appsViewport.setVisible (! simple && appsAnim.value() > 0.01f);
    if (! simple && appsShown)
        apps.refresh (true);
    flowViewport.setVisible (simple);
    for (auto* comp : std::initializer_list<juce::Component*> { &title, &stereoButton, &monoButton, &resetButton, &directButton, &clearButton,
                                                                &foldButton, &unfoldButton, &viewport, &sideViewport })
        comp->setVisible (! simple);
    if (simple)
        flow.refresh();
    else
        grid.repaint();
    resized();
    repaint();
}

void RoutingView::paint (juce::Graphics& g)
{
    g.fillAll (Colours::background);
    // bande des onglets de vue
    g.setColour (juce::Colours::black);
    g.fillRect (getLocalBounds().removeFromTop (34).removeFromBottom (3));

    if (simpleMode)
    {
        g.setColour (Colours::border);
        g.drawRect (flowViewport.getBounds().expanded (1));
        return;
    }

    g.setColour (Colours::border);
    g.drawRect (viewport.getBounds().expanded (1));
    if (appsViewport.isVisible())
        g.drawRect (appsViewport.getBounds().expanded (1));
    g.drawRect (sideViewport.getBounds().expanded (1));
}

void RoutingView::resized()
{
    auto r = getLocalBounds();
    auto tabs = r.removeFromTop (34).reduced (8, 0).withTrimmedTop (4).withTrimmedBottom (3);
    groupsButton.setBounds (tabs.removeFromLeft (150));
    gridButton.setBounds (groupsButton.getRight() - 16, tabs.getY(), 150, tabs.getHeight());
    navIndicator.update (false);

    if (simpleMode)
    {
        flowViewport.setBounds (r.reduced (8, 6));
        flow.setMinimumHeight (flowViewport.getHeight() - flowViewport.getScrollBarThickness());
        return;
    }

    r = r.reduced (8, 6);
    auto top = r.removeFromTop (26);
    title.setBounds (top.removeFromLeft (36));
    stereoButton.setBounds (top.removeFromLeft (84));
    monoButton.setBounds (top.removeFromLeft (110));
    top.removeFromLeft (12);
    foldButton.setBounds (top.removeFromLeft (110));
    top.removeFromLeft (2);
    unfoldButton.setBounds (top.removeFromLeft (110));
    for (auto* b : { &clearButton, &directButton, &resetButton })
    {
        b->setBounds (top.removeFromRight (b == &directButton ? 150 : 110));
        top.removeFromRight (2);
    }
    r.removeFromTop (6);

    auto side = r.removeFromRight (340);
    r.removeFromRight (8);
    sideViewport.setBounds (side);
    ioPanel.setSize (side.getWidth() - sideViewport.getScrollBarThickness(), ioPanel.getIdealHeight());

    // bas de la grille : bandeau VB-Matrix / applis (replié = juste son titre)
    appsFold.setButtonText ((appsShown ? juce::String (juce::CharPointer_UTF8 ("\xe2\x96\xbc  ")) : juce::String (juce::CharPointer_UTF8 ("\xe2\x96\xb6  ")))
                            + fr ("APPLIS WINDOWS  ·  sur quel VBMatrix In joue chaque appli, lancement de VB-Matrix"));
    if (const float k = appsAnim.value(); k > 0.01f)
    {
        const int full = juce::jmax (200, r.getHeight() * 2 / 5);
        auto bottom = r.removeFromBottom (26 + juce::roundToInt ((float) (full - 26) * k));
        appsFold.setBounds (bottom.removeFromTop (26));
        bottom.removeFromTop (4);
        appsViewport.setBounds (bottom);
        const int sb = appsViewport.getScrollBarThickness();
        apps.setSize (juce::jmax (appsViewport.getWidth() - sb, apps.getIdealWidth()),
                      juce::jmax (apps.getIdealHeight(), appsViewport.getHeight() - sb));
        r.removeFromBottom (6);
    }
    else
    {
        appsFold.setBounds (r.removeFromBottom (26));
        r.removeFromBottom (6);
    }

    viewport.setBounds (r);
}

void RoutingView::timerCallback()
{
    if (simpleMode)
    {
        flow.updateMeters();
        if (--statusCountdown <= 0)
        {
            statusCountdown = 5;
            flow.refresh();
            if (++retryCountdown >= 12)
            {
                retryCountdown = 0;
                core.retryPendingExternal();
            }
        }
        return;
    }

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
