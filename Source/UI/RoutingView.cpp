#include "RoutingView.h"
#include "Modules.h"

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
    srcCollapsed.add ("input");   // entrées directes (brutes) repliées par défaut
    rebuildLayout();
}

bool RoutingGrid::needsRebuild() const
{
    return layoutSources != core.engine.getNumSources()
        || layoutDests != core.engine.getNumDestinations()
        || layoutVbSlots != (int) core.getMatrixModel().getSlots().size()
        || layoutVbFixed != core.isVbFixed()
        || layoutSerial != core.getLayoutSerial()
        || layoutModuleMask != Modules::mask();
}

void RoutingGrid::setAllCollapsed (bool collapsed)
{
    srcCollapsed.clear();
    dstCollapsed.clear();
    if (collapsed)
    {
        for (auto& g : srcGroups) srcCollapsed.add (g.id);
        for (auto& g : dstGroups) dstCollapsed.add (g.id);
        vbExpandedIn.clear();
        vbExpandedOut.clear();
    }
    rebuildLayout();
}

void RoutingGrid::setStereoView (bool s)
{
    stereo = s;
    rebuildLayout();
}

void RoutingGrid::setHideUnused (bool hide)
{
    hideUnused = hide;
    rebuildLayout();
}

void RoutingGrid::showAllHidden()
{
    srcHiddenGroups.clear();
    dstHiddenGroups.clear();
    hiddenVbInSlots.clear();
    hiddenVbOutSlots.clear();
    rebuildLayout();
}

void RoutingGrid::rebuildLayout()
{
    auto& e = core.engine;
    const int n = e.getNumChannels();
    const int vb = core.isVbFixed() ? AppCore::numVb : 0;
    const auto& vbModel = core.getMatrixModel();
    const auto vbExtraColour = Colours::ext.brighter (0.18f);

    auto srcHasConnection = [this, &e] (int src)
    {
        for (int d = 0; d < e.getNumDestinations(); ++d)
            if (core.matrix.isConnected (src, d))
                return true;
        return false;
    };
    auto dstHasConnection = [this, &e] (int dst)
    {
        for (int s = 0; s < e.getNumSources(); ++s)
            if (core.matrix.isConnected (s, dst))
                return true;
        return false;
    };

    srcGroups = {
        { "master",      "MASTER",                                  Colours::master, e.sourceForMaster (0),   2, true },
        { "bus",         "BUS",                                     Colours::bus,    e.sourceForBus (0, 0),   AudioEngine::numBuses * 2, true },
        { "vb_in",       fr ("VB-MATRIX · REÇU PAR DILIGENCE (Out)"), Colours::ext,   e.sourceForExtIn (0, 0), vb * 2, true, true, false },
        { "vb_extra_in", fr ("VB-MATRIX · VASIO & AUTRES (IN)"),    vbExtraColour,   -1,                      0, true, false, true },
        { "ext_in",      fr ("APPLIS & PÉRIPHÉRIQUES (IN)"),        Colours::ext,    e.sourceForExtIn (vb, 0), (AudioEngine::numExtIns - vb) * 2, true },
        { "input",       fr ("ENTRÉES DIRECTES (brutes)"),          Colours::mic,    e.sourceForInput (0),    n, false },
        { "strip",       fr ("VOIES DE LA CONSOLE"),                Colours::line,   e.sourceForStrip (0),    n, false },
    };
    dstGroups = {
        { "bus",          "BUS",                                    Colours::bus,    e.destForBus (0, 0),     AudioEngine::numBuses * 2, true },
        { "vb_out",       fr ("VB-MATRIX · ENVOYÉ VERS APPLIS (In)"), Colours::ext,   e.destForExtOut (0, 0),  vb * 2, true, true, false },
        { "vb_extra_out", fr ("VB-MATRIX · VASIO & AUTRES (OUT)"),  vbExtraColour,   -1,                      0, true, false, true },
        { "ext_out",      "WINDOWS (OUT)",                          Colours::ext,    e.destForExtOut (vb, 0), (AudioEngine::numExtOuts - vb) * 2, true },
        { "interface_out", fr ("SORTIES DE L'INTERFACE"),           Colours::output, e.destForOutput (0),     e.getNumOutputs(), true },
    };

    const int rowH = stereo ? cell + 4 : cell;
    rows.clear();
    int y = colHeader;
    for (int gi = 0; gi < (int) srcGroups.size(); ++gi)
    {
        auto& grp = srcGroups[(size_t) gi];
        if (srcHiddenGroups.contains (grp.id))
            continue;
        if ((grp.vb || grp.vbExtra) && ! Modules::isEnabled (Modules::vbMatrix))
            continue;

        std::vector<Slot> groupRows;
        if (grp.vb || grp.vbExtra)
        {
            for (auto& s : vbModel.getSlots())
            {
                const bool isVaio = s.suid.startsWithIgnoreCase ("VAIO");
                if (grp.vb != isVaio || ! s.online || s.numIns <= 0 || hiddenVbInSlots.contains (s.suid))
                    continue;

                const int vaioIdx = isVaio ? s.suid.substring (4).getIntValue() - 1 : -1;
                const bool fixed = isVaio && core.isVbFixed() && juce::isPositiveAndBelow (vaioIdx, AppCore::numVb);
                const int engIdx = fixed ? e.sourceForExtIn (vaioIdx, 0) : -1;
                const bool engUsed = fixed && (srcHasConnection (engIdx) || srcHasConnection (engIdx + 1)
                                               || ! core.appsOnOutput (core.getExtOutDevice (vaioIdx)).isEmpty()
                                               || core.defaultAppsVb() == vaioIdx
                                               || core.getVbInName (vaioIdx).isNotEmpty()
                                               || core.getVbOutName (vaioIdx).isNotEmpty());

                if (hideUnused)
                {
                    if (isVaio && ! vbModel.isSlotUsed (s.suid, true) && ! engUsed)
                        continue;
                    if (! isVaio && ! s.online && ! vbModel.isSlotUsed (s.suid, true))
                        continue;
                }

                groupRows.push_back ({ engIdx, gi, 0, rowH, false, fixed ? 2 : 1, s.suid, 1, s.numIns, true });
                if (vbExpandedIn.contains (s.suid))
                {
                    const int step = stereo ? 2 : 1;
                    for (int ch = 1; ch <= s.numIns; ch += step)
                    {
                        const int cnt = juce::jmin (step, s.numIns - ch + 1);
                        const bool chEng = fixed && ch == 1;
                        if (hideUnused && ! vbModel.hasPointsInRange (s.suid, true, ch, ch + cnt - 1)
                            && ! (chEng && (srcHasConnection (engIdx) || srcHasConnection (engIdx + 1))))
                            continue;
                        groupRows.push_back ({ chEng ? engIdx : -1, gi, 0, rowH, false, chEng ? 2 : 1, s.suid, ch, cnt, false });
                    }
                }
            }
        }
        else
        {
            if (grp.count <= 0)
                continue;
            const int step = stereo && grp.stereo ? 2 : 1;
            for (int i = 0; i + step <= grp.count; i += step)
            {
                const int idx = grp.first + i;
                if (grp.id == "bus")
                {
                    const int b = (idx - e.sourceForBus (0, 0)) / 2;
                    if (core.isBusHidden (b) && ! core.isBusUsed (b))
                        continue;
                }
                if (hideUnused)
                {
                    bool used = srcHasConnection (idx) || (step == 2 && srcHasConnection (idx + 1));
                    if (grp.id == "bus")
                    {
                        const int b = (idx - e.sourceForBus (0, 0)) / 2;
                        if (! used && core.isBusHidden (b)) continue;
                        if (core.isBusHidden (b) && ! used) continue;
                        used = used || ! core.isBusHidden (b);
                    }
                    else if (grp.id == "ext_in")
                    {
                        const int slot = (idx - e.sourceForExtIn (0, 0)) / 2;
                        used = used || core.getExtInKind (slot) != AppCore::ExtInKind::None;
                    }
                    else if (grp.id == "input")
                    {
                        // entrées directes : affichées seulement si connectées quand Masquer inutilisés est actif
                    }
                    else if (grp.id == "strip")
                    {
                        const int ch = idx - e.sourceForStrip (0);
                        used = used || ! core.isStripHidden (ch);
                    }
                    else
                        used = true;

                    if (! used)
                        continue;
                }
                groupRows.push_back ({ idx, gi, 0, rowH, false, step, {}, 1, 0, false });
            }
        }

        if (groupRows.empty())
            continue;
        rows.push_back ({ -1, gi, y, groupBand, true, 1, {}, 1, 0, false });
        y += groupBand;
        if (srcCollapsed.contains (grp.id))
            continue;
        for (auto& sr : groupRows)
        {
            sr.pos = y;
            rows.push_back (sr);
            y += rowH;
        }
    }

    cols.clear();
    int x = rowHeader;
    for (int gi = 0; gi < (int) dstGroups.size(); ++gi)
    {
        auto& grp = dstGroups[(size_t) gi];
        if (dstHiddenGroups.contains (grp.id))
            continue;
        if ((grp.vb || grp.vbExtra) && ! Modules::isEnabled (Modules::vbMatrix))
            continue;

        std::vector<Slot> groupCols;
        if (grp.vb || grp.vbExtra)
        {
            const int w = cell + 14;
            for (auto& s : vbModel.getSlots())
            {
                const bool isVaio = s.suid.startsWithIgnoreCase ("VAIO");
                if (grp.vb != isVaio || ! s.online || s.numOuts <= 0 || hiddenVbOutSlots.contains (s.suid))
                    continue;

                const int vaioIdx = isVaio ? s.suid.substring (4).getIntValue() - 1 : -1;
                const bool fixed = isVaio && core.isVbFixed() && juce::isPositiveAndBelow (vaioIdx, AppCore::numVb);
                const int engIdx = fixed ? e.destForExtOut (vaioIdx, 0) : -1;
                const bool engUsed = fixed && (dstHasConnection (engIdx) || dstHasConnection (engIdx + 1)
                                               || core.getVbInName (vaioIdx).isNotEmpty()
                                               || core.getVbOutName (vaioIdx).isNotEmpty());

                if (hideUnused)
                {
                    if (isVaio && ! vbModel.isSlotUsed (s.suid, false) && ! engUsed)
                        continue;
                    if (! isVaio && ! s.online && ! vbModel.isSlotUsed (s.suid, false))
                        continue;
                }

                groupCols.push_back ({ engIdx, gi, 0, w, false, fixed ? 2 : 1, s.suid, 1, s.numOuts, true });
                if (vbExpandedOut.contains (s.suid))
                {
                    const int step = stereo ? 2 : 1;
                    for (int ch = 1; ch <= s.numOuts; ch += step)
                    {
                        const int cnt = juce::jmin (step, s.numOuts - ch + 1);
                        const bool chEng = fixed && ch == 1;
                        if (hideUnused && ! vbModel.hasPointsInRange (s.suid, false, ch, ch + cnt - 1)
                            && ! (chEng && (dstHasConnection (engIdx) || dstHasConnection (engIdx + 1))))
                            continue;
                        groupCols.push_back ({ chEng ? engIdx : -1, gi, 0, w, false, chEng ? 2 : 1, s.suid, ch, cnt, false });
                    }
                }
            }
        }
        else
        {
            if (grp.count <= 0)
                continue;
            const int step = stereo && grp.stereo ? 2 : 1;
            const int w = stereo ? cell + 14 : cell;
            for (int i = 0; i + step <= grp.count; i += step)
            {
                const int idx = grp.first + i;
                if (grp.id == "bus")
                {
                    const int b = (idx - e.destForBus (0, 0)) / 2;
                    if (core.isBusHidden (b) && ! core.isBusUsed (b))
                        continue;
                }
                if (hideUnused)
                {
                    bool used = dstHasConnection (idx) || (step == 2 && dstHasConnection (idx + 1));
                    if (grp.id == "bus")
                    {
                        const int b = (idx - e.destForBus (0, 0)) / 2;
                        used = used || ! core.isBusHidden (b);
                    }
                    else if (grp.id == "ext_out")
                    {
                        const int slot = (idx - e.destForExtOut (0, 0)) / 2;
                        used = used || core.getExtOutDevice (slot).isNotEmpty();
                    }
                    else
                        used = true;

                    if (! used)
                        continue;
                }
                groupCols.push_back ({ idx, gi, 0, w, false, step, {}, 1, 0, false });
            }
        }

        if (groupCols.empty())
            continue;
        if (dstCollapsed.contains (grp.id))
        {
            cols.push_back ({ -1, gi, x, groupBand + 4, true, 1, {}, 1, 0, false });
            x += groupBand + 4;
        }
        else
        {
            for (auto& sc : groupCols)
            {
                sc.pos = x;
                cols.push_back (sc);
                x += sc.size;
            }
        }
        x += 4;
    }

    layoutSources = e.getNumSources();
    layoutDests = e.getNumDestinations();
    layoutVbSlots = (int) vbModel.getSlots().size();
    layoutVbFixed = core.isVbFixed();
    layoutSerial = core.getLayoutSerial();
    layoutModuleMask = Modules::mask();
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

std::vector<std::pair<int, int>> RoutingGrid::vbLinks (const Slot& r, const Slot& c) const
{
    std::vector<std::pair<int, int>> out;
    if (r.vbCount == 2 && c.vbCount == 2)      { out.push_back ({ r.vbFirst, c.vbFirst }); out.push_back ({ r.vbFirst + 1, c.vbFirst + 1 }); }
    else if (r.vbCount == 1 && c.vbCount == 2) { out.push_back ({ r.vbFirst, c.vbFirst }); out.push_back ({ r.vbFirst, c.vbFirst + 1 }); }
    else if (r.vbCount == 2 && c.vbCount == 1) { out.push_back ({ r.vbFirst, c.vbFirst }); out.push_back ({ r.vbFirst + 1, c.vbFirst }); }
    else                                       out.push_back ({ r.vbFirst, c.vbFirst });
    return out;
}

int RoutingGrid::vbOfRow (const Slot& r) const
{
    return r.index >= 0 && r.vbSuid.startsWithIgnoreCase ("VAIO") ? (r.index - core.engine.sourceForExtIn (0, 0)) / 2 : -1;
}

int RoutingGrid::vbOfCol (const Slot& c) const
{
    return c.index >= 0 && c.vbSuid.startsWithIgnoreCase ("VAIO") ? (c.index - core.engine.destForExtOut (0, 0)) / 2 : -1;
}

bool RoutingGrid::isCellRoutable (const Slot& r, const Slot& c) const
{
    if (r.header || c.header)
        return false;
    if (isVbRow (r) && isVbCol (c))
        return true;
    return r.index >= 0 && c.index >= 0 && core.engine.isRoutable (r.index, c.index);
}

RoutingGrid::CellState RoutingGrid::stateOf (const Slot& r, const Slot& c) const
{
    CellState st;
    if (isVbRow (r) && isVbCol (c))   // point interne de VB-Matrix (VAIO, VASIO, ASIO, VBAN...)
    {
        const auto& m = core.getMatrixModel();
        if (r.vbSlotHeader != c.vbSlotHeader)
        {
            st.total = 2;
            if (m.countPoints (r.vbSuid, r.vbFirst, r.vbFirst + r.vbCount - 1, c.vbSuid, c.vbFirst, c.vbFirst + c.vbCount - 1) > 0)
            {
                st.connected = 1;
                st.gain = 1.0f;
            }
            return st;
        }
        if (r.vbSlotHeader && c.vbSlotHeader)
        {
            const int n = juce::jmin (r.vbCount, c.vbCount);
            int diag = 0;
            float maxDb = minDb;
            for (int k = 0; k < n; ++k)
                if (const auto* pt = m.findPoint (r.vbSuid, 1 + k, c.vbSuid, 1 + k))
                {
                    ++diag;
                    maxDb = juce::jmax (maxDb, pt->dBGain);
                }
            if (diag == n && n > 0)
            {
                st.connected = 1;
                st.total = 1;
                st.gain = juce::Decibels::decibelsToGain (maxDb);
            }
            else if (diag > 0 || m.countPoints (r.vbSuid, 1, r.vbCount, c.vbSuid, 1, c.vbCount) > 0)
            {
                st.connected = 1;
                st.total = 2;
                st.gain = diag > 0 ? juce::Decibels::decibelsToGain (maxDb) : 1.0f;
            }
            else
                st.total = 1;
            return st;
        }

        for (auto [inCh, outCh] : vbLinks (r, c))
        {
            st.total++;
            if (const auto* pt = m.findPoint (r.vbSuid, inCh, c.vbSuid, outCh))
            {
                st.connected++;
                st.gain = juce::jmax (st.gain, juce::Decibels::decibelsToGain (pt->dBGain));
            }
        }
        return st;
    }
    if (r.index < 0 || c.index < 0)
        return st;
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
    if (isVbRow (r) || r.index < 0)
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
        const bool on = gain > 0.0f;
        const float db = juce::jlimit (minDb, maxDb, juce::Decibels::gainToDecibels (gain, minDb));
        if (r.vbSlotHeader && c.vbSlotHeader)
        {
            const int n = juce::jmin (r.vbCount, c.vbCount);
            core.setMatrixPoints (r.vbSuid, 1, c.vbSuid, 1, n, on, db);
        }
        else if (! r.vbSlotHeader && ! c.vbSlotHeader)
        {
            for (auto [inCh, outCh] : vbLinks (r, c))
                core.setMatrixPoints (r.vbSuid, inCh, c.vbSuid, outCh, 1, on, db);
        }
        return;
    }
    if (r.index < 0 || c.index < 0)
        return;
    for (auto [s, d] : links (r, c))
        if (core.engine.isRoutable (s, d))
            core.matrix.setGain (s, d, gain);
    if (gain > 0.0f)
    {
        // en coulisses : le son d'un VBMatrix In arrive par son VBMatrix Out, et ce qu'on envoie vers un VBMatrix Out
        // entre par son VBMatrix In ; le point VB-Matrix n → n doit exister
        if (const int vr = vbOfRow (r); vr >= 0 && ! core.isVbPatched (vr, vr)) core.setVbPatched (vr, vr, true);
        if (const int vc = vbOfCol (c); vc >= 0 && ! core.isVbPatched (vc, vc)) core.setVbPatched (vc, vc, true);
    }
}

juce::String RoutingGrid::rowName (const Slot& r) const
{
    if (r.vbSuid.isNotEmpty())
    {
        if (r.vbSlotHeader)
        {
            if (const int v = vbOfRow (r); v >= 0)
                return core.vbOutLabel (v);
            if (const auto* s = core.getMatrixModel().findSlot (r.vbSuid))
                return s->label;
            return MatrixModel::labelFor (r.vbSuid);
        }
        return "    ch " + (r.vbCount == 2 ? juce::String (r.vbFirst) + "-" + juce::String (r.vbFirst + 1) : juce::String (r.vbFirst));
    }
    if (r.width == 2)
        return pairName (core.engine.getSourceName (r.index), core.engine.getSourceName (r.index + 1));
    return core.engine.getSourceName (r.index);
}

juce::String RoutingGrid::colName (const Slot& c) const
{
    if (c.vbSuid.isNotEmpty())
    {
        if (c.vbSlotHeader)
        {
            if (const int v = vbOfCol (c); v >= 0)
                return core.vbInLabel (v);
            if (const auto* s = core.getMatrixModel().findSlot (c.vbSuid))
                return s->label;
            return MatrixModel::labelFor (c.vbSuid);
        }
        return "  ch " + (c.vbCount == 2 ? juce::String (c.vbFirst) + "-" + juce::String (c.vbFirst + 1) : juce::String (c.vbFirst));
    }
    if (c.width == 2)
        return pairName (plainName (core.engine.getDestinationName (c.index)), plainName (core.engine.getDestinationName (c.index + 1)));
    return plainName (core.engine.getDestinationName (c.index));
}

juce::Colour RoutingGrid::sourceColour (int src) const
{
    if (src < 0) return Colours::ext;
    auto& e = core.engine;
    if (src < e.sourceForBus (0, 0))   return Colours::master;
    if (e.isBusSource (src))           return Colours::bus;
    if (e.isExtInSource (src))         return Colours::ext;
    const int ch = src < e.sourceForStrip (0) ? src - e.sourceForInput (0) : src - e.sourceForStrip (0);
    if (juce::isPositiveAndBelow (ch, core.profile.numInputs()))
        return core.profile.inputs[ch].name.startsWithIgnoreCase ("Mic") ? Colours::mic : Colours::line;
    return Colours::line;
}

juce::Colour RoutingGrid::rowColour (const Slot& r) const
{
    if (r.vbSuid.isNotEmpty())
        return srcGroups[(size_t) r.group].colour;
    return sourceColour (r.index);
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

void RoutingGrid::setScrollOffset (int x, int y)
{
    if (scrollX != x || scrollY != y)
    {
        scrollX = x;
        scrollY = y;
        repaint();
    }
}

void RoutingGrid::repaintRowHeaders()
{
    repaint (scrollX, scrollY, rowHeader, getHeight() - scrollY);
}

bool RoutingGrid::cellAt (juce::Point<int> p, const Slot*& row, const Slot*& col) const
{
    if (p.x < scrollX + rowHeader || p.y < scrollY + colHeader)
        return false;
    row = rowAt (p.y);
    col = colAt (p.x);
    if (row == nullptr || col == nullptr || row->header || col->header)
        return false;
    return isCellRoutable (*row, *col);
}

void RoutingGrid::paint (juce::Graphics& g)
{
    g.fillAll (Colours::background);
    const int w = getWidth(), h = getHeight();
    const int rhX = scrollX, chY = scrollY;
    const int gridX0 = rhX + rowHeader, gridY0 = chY + colHeader;
    const auto& vbModel = core.getMatrixModel();

    auto groupHasConnection = [this, &vbModel] (const Group& sg, const Slot* srcSlot, const Group& dg, const Slot* dstSlot)
    {
        if ((sg.vb || sg.vbExtra) && (dg.vb || dg.vbExtra))
        {
            for (auto& p : vbModel.getPoints())
            {
                const bool inMatch = srcSlot != nullptr
                    ? (p.slotIn.equalsIgnoreCase (srcSlot->vbSuid) && p.in >= srcSlot->vbFirst && p.in < srcSlot->vbFirst + srcSlot->vbCount)
                    : (sg.vb == p.slotIn.startsWithIgnoreCase ("VAIO"));
                const bool outMatch = dstSlot != nullptr
                    ? (p.slotOut.equalsIgnoreCase (dstSlot->vbSuid) && p.out >= dstSlot->vbFirst && p.out < dstSlot->vbFirst + dstSlot->vbCount)
                    : (dg.vb == p.slotOut.startsWithIgnoreCase ("VAIO"));
                if (inMatch && outMatch)
                    return true;
            }
        }
        const int s0 = srcSlot != nullptr ? srcSlot->index : sg.first;
        const int s1 = srcSlot != nullptr ? (srcSlot->index >= 0 ? srcSlot->index + srcSlot->width : -1) : (sg.first + sg.count);
        const int d0 = dstSlot != nullptr ? dstSlot->index : dg.first;
        const int d1 = dstSlot != nullptr ? (dstSlot->index >= 0 ? dstSlot->index + dstSlot->width : -1) : (dg.first + dg.count);
        if (s0 < 0 || d0 < 0)
            return false;
        for (int s = s0; s < s1; ++s)
            for (int d = d0; d < d1; ++d)
                if (core.matrix.isConnected (s, d))
                    return true;
        return false;
    };

    // ---- 1. Zone des cellules (clippée sous les en-têtes figés) ----
    {
        juce::Graphics::ScopedSaveState clipCells (g);
        g.reduceClipRegion (gridX0, gridY0, juce::jmax (0, w - gridX0), juce::jmax (0, h - gridY0));

        // fonds des lignes dans la grille
        int stripe = 0;
        for (auto& r : rows)
        {
            if (r.pos + r.size < gridY0) { if (r.header) stripe = 0; else ++stripe; continue; }
            auto& grp = srcGroups[(size_t) r.group];
            if (r.header)
            {
                stripe = 0;
                g.setColour (grp.colour.withAlpha (0.14f));
                g.fillRect (gridX0, r.pos, w - gridX0, r.size);
            }
            else
            {
                g.setColour ((stripe++ % 2) ? Colours::panel : Colours::panel.darker (0.18f));
                g.fillRect (gridX0, r.pos, w - gridX0, r.size);
            }
        }

        // croix de survol dans la grille
        if (juce::isPositiveAndBelow (hoverRow, (int) rows.size()) && ! rows[(size_t) hoverRow].header)
        {
            g.setColour (Colours::accent.withAlpha (0.12f));
            g.fillRect (gridX0, rows[(size_t) hoverRow].pos, w - gridX0, rows[(size_t) hoverRow].size);
        }
        if (juce::isPositiveAndBelow (hoverCol, (int) cols.size()) && ! cols[(size_t) hoverCol].header)
        {
            g.setColour (Colours::accent.withAlpha (0.12f));
            g.fillRect (cols[(size_t) hoverCol].pos, gridY0, cols[(size_t) hoverCol].size, h - gridY0);
        }

        // points de croisement
        for (auto& r : rows)
        {
            if (r.pos + r.size < gridY0) continue;
            for (auto& c : cols)
            {
                if (c.pos + c.size < gridX0) continue;
                auto box = juce::Rectangle<int> (c.pos, r.pos, c.size, r.size);
                if (r.header && c.header)
                    continue;

                if (r.header || c.header)
                {
                    const auto& sg = srcGroups[(size_t) r.group];
                    const auto& dg = dstGroups[(size_t) c.group];
                    bool any = false;
                    if (r.header && ! c.header)      any = srcCollapsed.contains (sg.id) && groupHasConnection (sg, nullptr, dg, &c);
                    else if (c.header && ! r.header) any = dstCollapsed.contains (dg.id) && groupHasConnection (sg, &r, dg, nullptr);
                    if (any)
                    {
                        g.setColour ((r.header ? sg.colour : rowColour (r)).withAlpha (0.9f));
                        g.fillRect (box.toFloat().withSizeKeepingCentre (7.0f, 7.0f));
                    }
                    continue;
                }

                auto rf = box.reduced (3).toFloat();
                if (! isCellRoutable (r, c))
                {
                    // case impossible à patcher : grisée + diagonale discrète
                    g.setColour (Colours::background.darker (0.28f));
                    g.fillRect (box.reduced (2));
                    g.setColour (Colours::border.withAlpha (0.35f));
                    g.drawLine (rf.getX() + 2.0f, rf.getBottom() - 2.0f, rf.getRight() - 2.0f, rf.getY() + 2.0f, 1.0f);
                    continue;
                }

                const auto st = stateOf (r, c);
                if (st.connected > 0)
                {
                    const float db = juce::Decibels::gainToDecibels (st.gain);
                    const auto col = rowColour (r);
                    g.setColour (col.withAlpha (juce::jmap (juce::jlimit (minDb, 0.0f, db), minDb, 0.0f, 0.35f, 1.0f)));
                    if (st.connected < st.total)
                    {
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
                    if (st.dry)
                    {
                        juce::Path corner;
                        corner.addTriangle (rf.getRight() - 9.0f, rf.getY(), rf.getRight(), rf.getY(), rf.getRight(), rf.getY() + 9.0f);
                        g.setColour (juce::Colours::black.withAlpha (0.8f));
                        g.fillPath (corner);
                    }
                    if (st.fx)
                    {
                        juce::Path corner;
                        corner.addTriangle (rf.getRight() - 10.0f, rf.getY(), rf.getRight(), rf.getY(), rf.getRight(), rf.getY() + 10.0f);
                        g.setColour (juce::Colours::black.withAlpha (0.8f));
                        g.strokePath (corner, juce::PathStrokeType (1.0f));
                        g.setColour (Colours::lcd);
                        g.fillPath (corner);
                    }
                    if (st.mono)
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
        }

        // séparations dans la grille
        g.setColour (Colours::border);
        for (auto& r : rows)
            if (r.header)
                g.drawHorizontalLine (r.pos, (float) gridX0, (float) w);
        for (size_t i = 1; i < cols.size(); ++i)
            if (cols[i].group != cols[i - 1].group)
                g.drawVerticalLine (cols[i].pos - 2, (float) gridY0, (float) h);
    }

    // ---- 2. En-têtes de colonnes figés en haut (y = scrollY) ----
    {
        juce::Graphics::ScopedSaveState clipCols (g);
        g.reduceClipRegion (gridX0, chY, juce::jmax (0, w - gridX0), colHeader);

        g.setColour (Colours::panel);
        g.fillRect (gridX0, chY, w - gridX0, colHeader - 1);

        if (juce::isPositiveAndBelow (hoverCol, (int) cols.size()) && ! cols[(size_t) hoverCol].header)
        {
            g.setColour (Colours::accent.withAlpha (0.12f));
            g.fillRect (cols[(size_t) hoverCol].pos, chY, cols[(size_t) hoverCol].size, colHeader - 1);
        }

        for (size_t gi = 0; gi < dstGroups.size(); ++gi)
        {
            auto& grp = dstGroups[gi];
            int x0 = -1, x1 = -1;
            for (auto& c : cols)
                if (c.group == (int) gi) { if (x0 < 0) x0 = c.pos; x1 = c.pos + c.size; }
            if (x0 < 0 || x1 < gridX0) continue;

            if (dstCollapsed.contains (grp.id))
            {
                g.setColour (grp.colour.withAlpha (0.14f));
                g.fillRect (x0, chY, x1 - x0, colHeader - 1);
                g.setColour (grp.colour);
                g.fillRect (x0, chY, x1 - x0, 3);
                g.saveState();
                g.addTransform (juce::AffineTransform::rotation (-juce::MathConstants<float>::halfPi, (float) x0 + (x1 - x0) * 0.5f, (float) chY + colHeader - 8.0f));
                g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
                g.drawText (juce::String (juce::CharPointer_UTF8 ("\xe2\x96\xb8 ")) + grp.name,
                            x0 + (x1 - x0) / 2, chY + colHeader - 8 - (x1 - x0) / 2, colHeader - 12, x1 - x0, juce::Justification::centredLeft, true);
                g.restoreState();
                continue;
            }

            g.setColour (grp.colour.withAlpha (0.20f));
            g.fillRect (x0, chY, x1 - x0, groupBand);
            g.setColour (grp.colour);
            g.fillRect (x0, chY + groupBand - 2, x1 - x0, 2);
            g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
            g.drawText (juce::String (juce::CharPointer_UTF8 ("\xe2\x96\xbe ")) + grp.name, x0 + 4, chY, x1 - x0 - 8, groupBand - 2,
                        juce::Justification::centred, true);
        }

        for (size_t ci = 0; ci < cols.size(); ++ci)
        {
            auto& c = cols[ci];
            if (c.header || c.pos + c.size < gridX0) continue;
            const bool hot = hoverCol == (int) ci;
            const bool isOfflineVb = c.vbSlotHeader && ! c.vbSuid.startsWithIgnoreCase ("VAIO")
                                     && [&] { auto* s = vbModel.findSlot (c.vbSuid); return s != nullptr && ! s->online; }();
            g.saveState();
            g.addTransform (juce::AffineTransform::rotation (-juce::MathConstants<float>::halfPi, (float) c.pos + c.size * 0.5f, (float) chY + colHeader - 12.0f));
            g.setColour (hot ? Colours::text : (isOfflineVb ? Colours::textDim : Colours::text.withAlpha (0.88f)));
            g.setFont (juce::FontOptions (11.5f, (hot || c.vbSlotHeader) ? juce::Font::bold : juce::Font::plain));
            const auto prefix = c.vbSlotHeader
                ? juce::String (juce::CharPointer_UTF8 (vbExpandedOut.contains (c.vbSuid) ? "\xe2\x96\xbe " : "\xe2\x96\xb8 "))
                : juce::String();
            g.drawText (prefix + colName (c), c.pos + c.size / 2, chY + colHeader - 12 - c.size / 2, colHeader - groupBand - 16, c.size,
                        juce::Justification::centredLeft, true);
            g.restoreState();

            if (c.index >= 0)
            {
                float pk = outLevels[(size_t) c.index];
                if (c.width == 2) pk = juce::jmax (pk, outLevels[(size_t) c.index + 1]);
                const float lvl = juce::jmap (juce::Decibels::gainToDecibels (pk, -60.0f), -60.0f, 0.0f, 0.0f, 1.0f);
                g.setColour (Colours::raised);
                g.fillRect (c.pos + 3, chY + colHeader - 7, c.size - 6, 4);
                g.setColour (lvl > 0.95f ? Colours::mute : Colours::on);
                g.fillRect ((float) c.pos + 3.0f, (float) chY + colHeader - 7.0f, (c.size - 6.0f) * lvl, 4.0f);
            }
        }

        g.setColour (Colours::border);
        for (size_t i = 1; i < cols.size(); ++i)
            if (cols[i].group != cols[i - 1].group)
                g.drawVerticalLine (cols[i].pos - 2, (float) chY, (float) gridY0);
        g.drawHorizontalLine (gridY0 - 1, (float) gridX0, (float) w);
    }

    // ---- 3. En-têtes de lignes figés à gauche (x = scrollX) ----
    {
        juce::Graphics::ScopedSaveState clipRows (g);
        g.reduceClipRegion (rhX, gridY0, rowHeader, juce::jmax (0, h - gridY0));

        int stripe = 0;
        for (auto& r : rows)
        {
            if (r.pos + r.size < gridY0) { if (r.header) stripe = 0; else ++stripe; continue; }
            auto& grp = srcGroups[(size_t) r.group];
            if (r.header)
            {
                stripe = 0;
                g.setColour (Colours::background);
                g.fillRect (rhX, r.pos, rowHeader - 1, r.size);
                g.setColour (grp.colour.withAlpha (0.14f));
                g.fillRect (rhX, r.pos, rowHeader - 1, r.size);
                g.setColour (grp.colour);
                g.fillRect (rhX, r.pos, 4, r.size);
                g.setFont (juce::FontOptions (11.5f, juce::Font::bold));
                const auto arrow = juce::String (juce::CharPointer_UTF8 (srcCollapsed.contains (grp.id) ? "\xe2\x96\xb8  " : "\xe2\x96\xbe  "));
                g.drawText (arrow + grp.name, rhX + 10, r.pos, rowHeader - 14, r.size, juce::Justification::centredLeft, true);
                continue;
            }

            g.setColour ((stripe++ % 2) ? Colours::panel : Colours::panel.darker (0.18f));
            g.fillRect (rhX, r.pos, rowHeader - 1, r.size);
            if (hoverRow == &r - rows.data())
            {
                g.setColour (Colours::accent.withAlpha (0.12f));
                g.fillRect (rhX, r.pos, rowHeader - 1, r.size);
            }
            g.setColour (rowColour (r));
            g.fillRect (rhX, r.pos, 4, r.size);
            const bool hot = hoverRow == &r - rows.data();
            const bool isOfflineVb = r.vbSlotHeader && ! r.vbSuid.startsWithIgnoreCase ("VAIO")
                                     && [&] { auto* s = vbModel.findSlot (r.vbSuid); return s != nullptr && ! s->online; }();
            g.setColour (hot ? Colours::text : (isOfflineVb ? Colours::textDim : Colours::text.withAlpha (0.88f)));
            g.setFont (juce::FontOptions (12.0f, (hot || r.vbSlotHeader) ? juce::Font::bold : juce::Font::plain));
            const auto prefix = r.vbSlotHeader
                ? juce::String (juce::CharPointer_UTF8 (vbExpandedIn.contains (r.vbSuid) ? "\xe2\x96\xbe " : "\xe2\x96\xb8 "))
                : juce::String();
            const bool hasBadge = (r.width == 2 && ! r.vbSlotHeader) || r.vbSlotHeader;
            g.drawText (prefix + rowName (r), rhX + 10, r.pos, rowHeader - (hasBadge ? 38 : 14), r.size, juce::Justification::centredLeft, true);
            if (r.width == 2 && ! r.vbSlotHeader)
            {
                g.setColour (Colours::textDim);
                g.setFont (juce::FontOptions (9.5f, juce::Font::bold));
                g.drawText ("ST", rhX + rowHeader - 28, r.pos, 22, r.size, juce::Justification::centredRight);
            }
            else if (r.vbSlotHeader)
            {
                g.setColour (Colours::textDim);
                g.setFont (juce::FontOptions (9.5f));
                g.drawText (juce::String (r.vbCount) + "ch", rhX + rowHeader - 32, r.pos, 26, r.size, juce::Justification::centredRight);
            }
        }

        g.setColour (Colours::border);
        for (auto& r : rows)
            if (r.header)
                g.drawHorizontalLine (r.pos, (float) rhX, (float) gridX0);
        g.drawVerticalLine (gridX0 - 1, (float) gridY0, (float) h);
    }

    // ---- 4. Coin haut-gauche figé (légende + poignées de redimensionnement) ----
    g.setColour (Colours::panel);
    g.fillRect (rhX, chY, rowHeader - 1, colHeader - 1);
    g.setColour (Colours::border);
    g.drawHorizontalLine (gridY0 - 1, (float) rhX, (float) gridX0);
    g.drawVerticalLine (gridX0 - 1, (float) chY, (float) gridY0);
    g.setColour (Colours::textDim);
    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    g.drawText (fr ("DESTINATIONS  →"), rhX + 12, chY + colHeader - 52, rowHeader - 20, 18, juce::Justification::centredRight);
    g.drawText (fr ("SOURCES  ↓"), rhX + 12, chY + colHeader - 26, rowHeader - 20, 18, juce::Justification::centredLeft);
    if (hasHiddenItems())
    {
        g.setColour (Colours::accent);
        g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
        g.drawText (fr ("Clic : réafficher tout"), rhX + 12, chY + 8, rowHeader - 20, 16, juce::Justification::centredLeft);
    }
    // discrets repères de redimensionnement sur les bords
    g.setColour (Colours::textDim.withAlpha (0.45f));
    g.fillRect (gridX0 - 3, chY + colHeader / 2 - 10, 2, 20);
    g.fillRect (rhX + rowHeader / 2 - 10, gridY0 - 3, 20, 2);
}

void RoutingGrid::showGroupMenu (bool isSource, const Group& grp)
{
    juce::PopupMenu m;
    m.addSectionHeader (grp.name);
    auto& collapsed = isSource ? srcCollapsed : dstCollapsed;
    const bool isCollapsed = collapsed.contains (grp.id);
    m.addItem (1, isCollapsed ? fr ("Déplier") : fr ("Replier"));
    m.addItem (2, fr ("Masquer ce groupe"));
    if (hasHiddenItems())
    {
        m.addSeparator();
        m.addItem (3, fr ("Réafficher tout ce qui est masqué"));
    }
    const auto id = grp.id;
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition(),
                     [this, isSource, id, isCollapsed] (int res)
                     {
                         auto& col = isSource ? srcCollapsed : dstCollapsed;
                         auto& hid = isSource ? srcHiddenGroups : dstHiddenGroups;
                         if (res == 1)
                         {
                             if (isCollapsed) col.removeString (id); else col.addIfNotAlreadyThere (id);
                             rebuildLayout();
                         }
                         else if (res == 2)
                         {
                             hid.addIfNotAlreadyThere (id);
                             rebuildLayout();
                         }
                         else if (res == 3)
                         {
                             showAllHidden();
                         }
                     });
}

void RoutingGrid::renameVaio (const juce::String& suid, bool input)
{
    const int n = suid.substring (4).getIntValue() - 1;
    if (! juce::isPositiveAndBelow (n, AppCore::numVb))
        return;
    auto* w = new juce::AlertWindow (fr ("Renommer"), (input ? "VBMatrix In " : "VBMatrix Out ") + juce::String (n + 1)
                                     + fr ("  (vide = nom d'origine)"), juce::MessageBoxIconType::NoIcon);
    w->addTextEditor ("name", input ? core.getVbInName (n) : core.getVbOutName (n));
    w->addButton ("OK", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Annuler", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<RoutingGrid> safe (this);
    w->enterModalState (true, juce::ModalCallbackFunction::create ([safe, w, n, input] (int res)
    {
        if (res == 1 && safe != nullptr)
        {
            const auto t = w->getTextEditorContents ("name");
            if (input) safe->core.setVbInName (n, t); else safe->core.setVbOutName (n, t);
            safe->rebuildLayout();
        }
    }), true);
}

void RoutingGrid::showVbSlotMenu (bool isInput, const Slot& s)
{
    juce::PopupMenu m;
    const auto suid = s.vbSuid;
    const auto* slotInfo = core.getMatrixModel().findSlot (suid);
    const bool online = slotInfo != nullptr && slotInfo->online;
    auto& expanded = isInput ? vbExpandedIn : vbExpandedOut;
    const bool isExpanded = expanded.contains (suid);

    m.addSectionHeader (isInput ? rowName (s) : colName (s));
    m.addItem (1, isExpanded ? fr ("Replier les canaux") : fr ("Déplier les canaux (") + juce::String (s.vbCount) + ")");
    m.addItem (2, online ? fr ("Mettre hors ligne (Offline)") : fr ("Mettre en ligne (Online)"), true, online);
    if (suid.startsWithIgnoreCase ("VAIO") && core.isVbFixed())
        m.addItem (3, fr ("Renommer..."));
    m.addSeparator();
    m.addItem (4, fr ("Masquer ce slot"));
    if (hasHiddenItems())
        m.addItem (5, fr ("Réafficher tout ce qui est masqué"));

    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition(),
                     [this, isInput, suid, isExpanded, online] (int res)
                     {
                         auto& exp = isInput ? vbExpandedIn : vbExpandedOut;
                         auto& hid = isInput ? hiddenVbInSlots : hiddenVbOutSlots;
                         if (res == 1)
                         {
                             if (isExpanded) exp.removeString (suid); else exp.addIfNotAlreadyThere (suid);
                             rebuildLayout();
                         }
                         else if (res == 2)
                         {
                             core.setMatrixSlotOnline (suid, ! online);
                             rebuildLayout();
                         }
                         else if (res == 3)
                         {
                             renameVaio (suid, isInput);
                         }
                         else if (res == 4)
                         {
                             hid.addIfNotAlreadyThere (suid);
                             rebuildLayout();
                         }
                         else if (res == 5)
                         {
                             showAllHidden();
                         }
                     });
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
                         else if (res == 101) { for (auto& c2 : cols) if (! c2.header && isCellRoutable (rr, c2)) setGain (rr, c2, 0.0f); }
                         else if (res == 102) { for (auto& r2 : rows) if (! r2.header && isCellRoutable (r2, cc)) setGain (r2, cc, 0.0f); }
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

    // redimensionnement des libellés (bord droit des lignes ou bord bas des colonnes)
    if (std::abs (p.x - (scrollX + rowHeader)) <= 4 && p.y >= scrollY)
    {
        dragMode = DragMode::ResizeRowHeader;
        return;
    }
    if (std::abs (p.y - (scrollY + colHeader)) <= 4 && p.x >= scrollX)
    {
        dragMode = DragMode::ResizeColHeader;
        return;
    }

    // coin haut-gauche figé : réafficher les éléments masqués
    if (p.x < scrollX + rowHeader && p.y < scrollY + colHeader)
    {
        if (hasHiddenItems())
        {
            juce::PopupMenu m;
            m.addItem (1, fr ("Réafficher tout ce qui est masqué"));
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition(),
                             [this] (int res) { if (res == 1) showAllHidden(); });
        }
        return;
    }

    // en-tête de groupe / slot figé à gauche
    if (p.x < scrollX + rowHeader && p.y >= scrollY + colHeader)
    {
        if (auto* r = rowAt (p.y))
        {
            if (r->header)
            {
                const auto& grp = srcGroups[(size_t) r->group];
                if (e.mods.isPopupMenu()) { showGroupMenu (true, grp); return; }
                if (srcCollapsed.contains (grp.id)) srcCollapsed.removeString (grp.id);
                else                                srcCollapsed.add (grp.id);
                rebuildLayout();
                return;
            }
            if (r->vbSlotHeader)
            {
                if (e.mods.isPopupMenu()) { showVbSlotMenu (true, *r); return; }
                if (vbExpandedIn.contains (r->vbSuid)) vbExpandedIn.removeString (r->vbSuid);
                else                                   vbExpandedIn.add (r->vbSuid);
                rebuildLayout();
                return;
            }
        }
        return;
    }

    // en-tête de groupe / slot figé en haut
    if (p.y < scrollY + colHeader && p.x >= scrollX + rowHeader)
    {
        if (auto* c = colAt (p.x))
        {
            if (c->header || p.y < scrollY + groupBand)
            {
                const auto& grp = dstGroups[(size_t) c->group];
                if (e.mods.isPopupMenu()) { showGroupMenu (false, grp); return; }
                if (dstCollapsed.contains (grp.id)) dstCollapsed.removeString (grp.id);
                else                                dstCollapsed.add (grp.id);
                rebuildLayout();
                return;
            }
            if (c->vbSlotHeader)
            {
                if (e.mods.isPopupMenu()) { showVbSlotMenu (false, *c); return; }
                if (vbExpandedOut.contains (c->vbSuid)) vbExpandedOut.removeString (c->vbSuid);
                else                                    vbExpandedOut.add (c->vbSuid);
                rebuildLayout();
                return;
            }
        }
        return;
    }

    const Slot* r = nullptr;
    const Slot* c = nullptr;
    if (! cellAt (p, r, c))
        return;

    if (e.mods.isPopupMenu())
    {
        if (isVbRow (*r) && isVbCol (*c) && r->vbSlotHeader != c->vbSlotHeader)
            return;
        showGainMenu (*r, *c);
        return;
    }

    // case mixte VB-Matrix (slot replié vs canal déplié) : clic = déplier le slot replié
    if (isVbRow (*r) && isVbCol (*c) && r->vbSlotHeader != c->vbSlotHeader)
    {
        if (r->vbSlotHeader) vbExpandedIn.addIfNotAlreadyThere (r->vbSuid);
        else                 vbExpandedOut.addIfNotAlreadyThere (c->vbSuid);
        rebuildLayout();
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
    if (dragMode == DragMode::ResizeRowHeader)
    {
        const int w = juce::jlimit (130, 520, e.x - scrollX);
        if (w != rowHeader)
        {
            rowHeader = w;
            rebuildLayout();
        }
        return;
    }
    if (dragMode == DragMode::ResizeColHeader)
    {
        const int h = juce::jlimit (100, 320, e.y - scrollY);
        if (h != colHeader)
        {
            colHeader = h;
            rebuildLayout();
        }
        return;
    }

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
    if (isVbRow (*r) && isVbCol (*c) && r->vbSlotHeader != c->vbSlotHeader)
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
    const auto p = e.getPosition();
    if (std::abs (p.x - (scrollX + rowHeader)) <= 4 && p.y >= scrollY)
    {
        // double-clic sur le séparateur : ajuster à la largeur du plus long libellé
        juce::Font f (juce::FontOptions (12.0f, juce::Font::bold));
        int maxW = 180;
        for (auto& r : rows)
        {
            const auto t = r.header ? srcGroups[(size_t) r.group].name : rowName (r);
            maxW = juce::jmax (maxW, juce::roundToInt (juce::GlyphArrangement::getStringWidth (f, t)) + 56);
        }
        rowHeader = juce::jlimit (130, 520, maxW);
        rebuildLayout();
        return;
    }
    if (std::abs (p.y - (scrollY + colHeader)) <= 4 && p.x >= scrollX)
    {
        juce::Font f (juce::FontOptions (11.5f, juce::Font::bold));
        int maxH = 130;
        for (auto& c : cols)
            if (! c.header)
                maxH = juce::jmax (maxH, juce::roundToInt (juce::GlyphArrangement::getStringWidth (f, colName (c))) + groupBand + 34);
        colHeader = juce::jlimit (100, 320, maxH);
        rebuildLayout();
        return;
    }

    const Slot* r = nullptr;
    const Slot* c = nullptr;
    if (cellAt (p, r, c) && ! e.mods.isPopupMenu())
    {
        if (isVbRow (*r) && isVbCol (*c) && r->vbSlotHeader != c->vbSlotHeader)
            return;
        setGain (*r, *c, 1.0f);
        repaint();
    }
}

void RoutingGrid::mouseMove (const juce::MouseEvent& e)
{
    const auto p = e.getPosition();
    const bool onRowEdge = std::abs (p.x - (scrollX + rowHeader)) <= 4 && p.y >= scrollY;
    const bool onColEdge = std::abs (p.y - (scrollY + colHeader)) <= 4 && p.x >= scrollX;
    if (onRowEdge)
    {
        setMouseCursor (juce::MouseCursor::LeftRightResizeCursor);
        setTooltip (fr ("Glisser pour redimensionner la largeur des libellés (double-clic = ajuster)"));
        return;
    }
    if (onColEdge)
    {
        setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
        setTooltip (fr ("Glisser pour redimensionner la hauteur des libellés (double-clic = ajuster)"));
        return;
    }
    setMouseCursor (juce::MouseCursor::NormalCursor);

    const Slot* r = nullptr;
    const Slot* c = nullptr;
    const bool on = cellAt (p, r, c);
    if (! on)
    {
        if (p.y >= scrollY + colHeader)
            r = rowAt (p.y);
        if (p.x >= scrollX + rowHeader && p.y < scrollY + colHeader)
            c = colAt (p.x);
        if (r != nullptr && r->header) r = nullptr;
        if (c != nullptr && (c->header || p.y < scrollY + groupBand)) c = nullptr;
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
        if (isVbRow (*r) && isVbCol (*c) && r->vbSlotHeader != c->vbSlotHeader)
            setTooltip (rowName (*r) + fr (" → ") + colName (*c) + fr ("  (clic = déplier les canaux)"));
        else
        {
            const auto st = stateOf (*r, *c);
            setTooltip (rowName (*r) + fr (" → ") + colName (*c)
                        + (st.connected > 0 ? " : " + dbText (st.gain) + fr ("  (glisser = gain, clic = couper)") : fr ("  (clic = connecter)")));
        }
    }
    else if (r != nullptr && p.x < scrollX + rowHeader)
    {
        setTooltip (r->vbSlotHeader ? rowName (*r) + fr ("  (clic = déplier/replier les canaux, clic droit = options / masquer)")
                                    : rowName (*r));
    }
    else if (c != nullptr && p.y >= scrollY + groupBand && p.y < scrollY + colHeader)
    {
        setTooltip (c->vbSlotHeader ? colName (*c) + fr ("  (clic = déplier/replier les canaux, clic droit = options / masquer)")
                                    : colName (*c));
    }
    else if (p.x >= scrollX + rowHeader && p.y >= scrollY + colHeader)
    {
        const auto* rr = rowAt (p.y);
        const auto* cc = colAt (p.x);
        if (rr != nullptr && cc != nullptr && ! rr->header && ! cc->header && ! isCellRoutable (*rr, *cc))
        {
            if ((isVbRow (*rr) && rr->index < 0) || (isVbCol (*cc) && cc->index < 0))
                setTooltip (fr ("Case non patchable directement : un slot VASIO / VBAN passe par un VAIO dans VB-Matrix (patchez-le vers un VAIO, puis ce VAIO vers votre sortie)."));
            else
                setTooltip (fr ("Case non patchable (ex. Bus → Bus direct interdit : passez par la vue Groupes)."));
        }
        else
            setTooltip ({});
    }
    else
        setTooltip ({});
}

void RoutingGrid::mouseExit (const juce::MouseEvent&)
{
    setMouseCursor (juce::MouseCursor::NormalCursor);
    hoverRow = hoverCol = -1;
    repaint();
}

void RoutingGrid::updateMeters()
{
    for (int d = 0; d < core.engine.getNumDestinations(); ++d)
    {
        const float pk = core.engine.getDestinationPeak (d);
        outLevels[(size_t) d] = juce::jmax (pk, outLevels[(size_t) d] * 0.85f);
    }
    repaint (scrollX + rowHeader, scrollY + colHeader - 8, getWidth() - scrollX - rowHeader, 6);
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

    box.addSectionHeading (fr ("Applis qui jouent du son"));
    if (! AppCapture::isSupported())
        box.addItem (fr ("(Windows 10 2004 ou plus récent requis)"), 999);
    for (int i = 0; i < apps.size(); ++i)
    {
        box.addItem (apps[i].name, 1000 + i);
        if (kind == AppCore::ExtInKind::App && apps[i].name.equalsIgnoreCase (target))
            selected = 1000 + i;
    }
    box.setItemEnabled (999, false);

    juce::Array<int> virtIdx, hwIdx;
    for (int i = 0; i < inDevices.size(); ++i)
        (AppCore::isVirtualDevice (inDevices[i]) ? virtIdx : hwIdx).add (i);

    if (! virtIdx.isEmpty())
    {
        box.addSectionHeading (fr ("Entrées virtuelles (VB-Matrix, VB-Cable, Diligence ASIO…)"));
        for (int i : virtIdx)
        {
            box.addItem (inDevices[i], 2000 + i);
            if (kind == AppCore::ExtInKind::Device && inDevices[i] == target)
                selected = 2000 + i;
        }
    }

    if (! hwIdx.isEmpty())
    {
        box.addSectionHeading (fr ("Périphériques d'entrée matériels (micros, lignes…)"));
        for (int i : hwIdx)
        {
            box.addItem (inDevices[i], 2000 + i);
            if (kind == AppCore::ExtInKind::Device && inDevices[i] == target)
                selected = 2000 + i;
        }
    }

    if (selected == 0)   // mémorisé mais absent pour l'instant (appli fermée, périphérique débranché)
    {
        box.addSeparator();
        box.addItem (target + (kind == AppCore::ExtInKind::App ? fr ("  (appli fermée)") : "  (absent)"), 3000);
        selected = 3000;
    }
    box.setSelectedId (selected, juce::dontSendNotification);
    box.setTooltip (box.getText());
}

void ExternalIoPanel::fillOutBox (int slot)
{
    auto& box = outCards[slot]->box;
    box.clear (juce::dontSendNotification);
    box.addItem (fr ("— libre —"), 1);

    const auto current = core.getExtOutDevice (slot);
    int selected = current.isEmpty() ? 1 : 0;

    juce::Array<int> virtIdx, hwIdx;
    for (int i = 0; i < outDevices.size(); ++i)
        (AppCore::isVirtualDevice (outDevices[i]) ? virtIdx : hwIdx).add (i);

    if (! virtIdx.isEmpty())
    {
        box.addSectionHeading (fr ("Sorties virtuelles (VB-Matrix, VB-Cable, Diligence ASIO…)"));
        for (int i : virtIdx)
        {
            box.addItem (outDevices[i], 2000 + i);
            if (outDevices[i] == current)
                selected = 2000 + i;
        }
    }

    if (! hwIdx.isEmpty())
    {
        box.addSectionHeading (fr ("Sorties matérielles Windows (casques, enceintes, HDMI…)"));
        for (int i : hwIdx)
        {
            box.addItem (outDevices[i], 2000 + i);
            if (outDevices[i] == current)
                selected = 2000 + i;
        }
    }

    if (selected == 0)
    {
        box.addSeparator();
        box.addItem (current + "  (absent)", 3000);
        selected = 3000;
    }
    box.setSelectedId (selected, juce::dontSendNotification);
    box.setTooltip (box.getText());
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

    title.setText (fr ("MATRICE DE ROUTAGE"), juce::dontSendNotification);
    title.setFont (juce::FontOptions (16.0f, juce::Font::bold));
    title.setColour (juce::Label::textColourId, Colours::text);

    help.setText (fr ("Clic = connecter · glisser verticalement = gain · clic droit = options · seuls les slots VB-Matrix activés dans Paramètres sont affichés"),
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
    hideUnusedButton.setClickingTogglesState (true);
    hideUnusedButton.setColour (juce::TextButton::buttonOnColourId, Colours::accent);
    hideUnusedButton.setTooltip (fr ("Masque les groupes, slots VB-Matrix (VASIO...) et canaux non utilisés"));
    hideUnusedButton.onClick = [this] { grid.setHideUnused (hideUnusedButton.getToggleState()); };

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
    title.setText (fr ("VUE"), juce::dontSendNotification);
    title.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    title.setColour (juce::Label::textColourId, Colours::textDim);

    for (auto* comp : std::initializer_list<juce::Component*> { &title, &stereoButton, &monoButton, &resetButton, &directButton, &clearButton,
                                                                &foldButton, &unfoldButton, &hideUnusedButton, &viewport, &sideViewport })
        addAndMakeVisible (comp);

    viewport.setViewedComponent (&grid, false);
    viewport.setScrollBarsShown (true, true);
    viewport.onScroll = [this] (int x, int y) { grid.setScrollOffset (x, y); };
    sideViewport.setViewedComponent (&ioPanel, false);
    sideViewport.setScrollBarsShown (true, false);
    ioPanel.onRoutingChanged = [this] { if (grid.isHideUnused()) grid.rebuildLayout(); else grid.repaint(); };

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
                                                                &foldButton, &unfoldButton, &hideUnusedButton, &viewport, &sideViewport })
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
    auto tabs = r.removeFromTop (36).reduced (8, 0).withTrimmedTop (4).withTrimmedBottom (3);
    groupsButton.setBounds (tabs.removeFromLeft (140));
    tabs.removeFromLeft (6);
    gridButton.setBounds (tabs.removeFromLeft (140));
    navIndicator.update (false);

    if (simpleMode)
    {
        flowViewport.setBounds (r.reduced (8, 6));
        flow.setMinimumHeight (flowViewport.getHeight() - flowViewport.getScrollBarThickness());
        return;
    }

    r = r.reduced (8, 6);
    auto top = r.removeFromTop (28);
    title.setBounds (top.removeFromLeft (42));
    stereoButton.setBounds (top.removeFromLeft (84));
    top.removeFromLeft (6);
    monoButton.setBounds (top.removeFromLeft (112));
    top.removeFromLeft (14);
    foldButton.setBounds (top.removeFromLeft (104));
    top.removeFromLeft (6);
    unfoldButton.setBounds (top.removeFromLeft (104));
    top.removeFromLeft (14);
    hideUnusedButton.setBounds (top.removeFromLeft (156));
    for (auto* b : { &clearButton, &directButton, &resetButton })
    {
        b->setBounds (top.removeFromRight (b == &directButton ? 152 : 112));
        top.removeFromRight (6);
    }
    r.removeFromTop (8);

    auto side = r.removeFromRight (juce::jmin (410, juce::jmax (340, r.getWidth() / 3)));
    r.removeFromRight (8);
    sideViewport.setBounds (side);
    ioPanel.setSize (side.getWidth() - sideViewport.getScrollBarThickness(), ioPanel.getIdealHeight());

    // bas de la grille : bandeau VB-Matrix / applis (replié = juste son titre). Module « Applis Windows » masqué : rien.
    if (! Modules::isEnabled (Modules::windowsApps))
    {
        appsShown = false;
        appsAnim.jumpTo (0.0f);
        appsFold.setVisible (false);
        appsViewport.setVisible (false);
        viewport.setBounds (r);
        return;
    }
    appsFold.setVisible (! simpleMode);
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
        grid.repaintRowHeaders();   // noms des entrées externes
    }
}

} // namespace diligence
