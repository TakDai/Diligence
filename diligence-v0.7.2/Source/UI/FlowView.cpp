#include "FlowView.h"
#include "../Bridge/AppCapture.h"

namespace diligence
{

namespace
{
    constexpr int rowH = 26, titleH = 22, headerH = 40, buttonH = 24, volumeH = 52, gap = 6;

    juce::String dbText (float gain)
    {
        if (gain <= 0.0f) return "-inf";
        const float db = juce::Decibels::gainToDecibels (gain);
        return (std::abs (db) < 0.05f ? juce::String ("0") : juce::String (db, 1)) + " dB";
    }

    juce::Colour sourceColourFor (AppCore& core, int src)
    {
        auto& e = core.engine;
        if (src < e.sourceForBus (0, 0)) return Colours::master;
        if (e.isBusSource (src))         return Colours::bus;
        if (e.isExtInSource (src))       return Colours::ext;
        const int ch = src >= e.sourceForStrip (0) ? src - e.sourceForStrip (0) : src - e.sourceForInput (0);
        return e.getChannelName (ch).startsWithIgnoreCase ("Mic") ? Colours::mic : Colours::line;
    }
}

//==============================================================================
GroupCard::GroupCard (AppCore& c, int b)
    : core (c), bus (b),
      fader (c.midi, juce::Slider::LinearHorizontal),
      mute (c.midi, "MUTE", Colours::mute)
{
    nameLabel.setFont (juce::FontOptions (15.0f, juce::Font::bold));
    nameLabel.setColour (juce::Label::textColourId, juce::Colours::black);
    nameLabel.setJustificationType (juce::Justification::centredLeft);
    if (bus >= 0)
    {
        nameLabel.setEditable (false, true);
        nameLabel.setTooltip (fr ("Double-clic pour renommer le groupe (le nom apparaît aussi dans OBS)"));
        nameLabel.onTextChange = [this] { core.engine.setBusName (bus, nameLabel.getText()); };
        fader.setParameter (&core.engine.getBusFader (bus));
        mute.setParameter (&core.engine.getBusMute (bus));
        fxSlots = std::make_unique<FxSlots> (core, [b] { return AppCore::fxTargetForBus (b); }, 1);
        addAndMakeVisible (*fxSlots);
    }
    else
    {
        nameLabel.setText ("MASTER", juce::dontSendNotification);
        fader.setParameter (&core.engine.masterFader);
        mute.setParameter (&core.engine.masterMute);
    }
    fader.getProperties().set ("hfader", true);
    fader.setTextBoxStyle (juce::Slider::TextBoxRight, false, 58, 18);
    fader.setTooltip (fr ("Volume du groupe (double-clic = 0 dB)"));

    addSource.setTooltip (fr ("Faire entrer dans ce groupe une voie de la console, une appli, un micro virtuel…"));
    addDest.setTooltip (fr ("Envoyer ce groupe vers une sortie de l'interface, un périphérique virtuel ou un autre périphérique Windows"));
    addSource.onClick = [this] { addSourceMenu(); };
    addDest.onClick = [this] { addDestinationMenu(); };

    for (auto* comp : std::initializer_list<juce::Component*> { &nameLabel, &fader, &mute, &meterL, &meterR, &addDest })
        addAndMakeVisible (comp);
    if (bus >= 0)
        addAndMakeVisible (addSource);

    refresh();
}

int GroupCard::srcL() const  { return bus < 0 ? core.engine.sourceForMaster (0) : core.engine.sourceForBus (bus, 0); }
int GroupCard::srcR() const  { return bus < 0 ? core.engine.sourceForMaster (1) : core.engine.sourceForBus (bus, 1); }
int GroupCard::destL() const { return core.engine.destForBus (bus, 0); }
int GroupCard::destR() const { return core.engine.destForBus (bus, 1); }
juce::Colour GroupCard::accent() const { return bus < 0 ? Colours::master : Colours::bus; }

bool GroupCard::isUsed() const
{
    return bus < 0 || ! sources.empty() || dests.size() > 1
        || core.engine.getBusName (bus) != "Bus " + juce::String (bus + 1);
}

bool GroupCard::refresh()
{
    auto& e = core.engine;
    auto& m = core.matrix;
    std::vector<Row> newSources, newDests;
    juce::String sig;

    if (bus >= 0)
    {
        if (! nameLabel.isBeingEdited() && nameLabel.getText() != e.getBusName (bus))
            nameLabel.setText (e.getBusName (bus), juce::dontSendNotification);

        // sources stéréo : master, applis / périphériques ; sources mono : voies et entrées brutes
        auto addStereo = [&] (int l, int r, const juce::String& name, const juce::String& detail)
        {
            if (! m.isConnected (l, destL()) && ! m.isConnected (r, destR()))
                return;
            Row row;
            row.label = name;
            row.tip = name + " : " + detail + fr (". Clic sur le niveau = le régler, × = retirer du groupe.");
            row.colour = sourceColourFor (core, l);
            row.gain = juce::jmax (m.getGain (l, destL()), m.getGain (r, destR()));
            row.remove = [this, l, r] { core.matrix.setGain (l, destL(), 0.0f); core.matrix.setGain (r, destR(), 0.0f); };
            row.setGain = [this, l, r] (float g) { core.matrix.setGain (l, destL(), g); core.matrix.setGain (r, destR(), g); };
            newSources.push_back (row);
        };
        auto addMono = [&] (int s, const juce::String& name, const juce::String& detail)
        {
            if (! m.isConnected (s, destL()) && ! m.isConnected (s, destR()))
                return;
            Row row;
            row.label = name;
            row.tip = name + " : " + detail + fr (". Clic sur le niveau = le régler, × = retirer du groupe.");
            row.colour = sourceColourFor (core, s);
            row.gain = juce::jmax (m.getGain (s, destL()), m.getGain (s, destR()));
            row.remove = [this, s] { core.matrix.setGain (s, destL(), 0.0f); core.matrix.setGain (s, destR(), 0.0f); };
            row.setGain = [this, s] (float g) { core.matrix.setGain (s, destL(), g); core.matrix.setGain (s, destR(), g); };
            newSources.push_back (row);
        };

        for (int ch = 0; ch < e.getNumChannels(); ++ch)
            addMono (e.sourceForStrip (ch), e.getChannelName (ch), fr ("voie de la console (après EQ / comp / fader)"));
        for (int a = 0; a < AudioEngine::numExtIns; ++a)
        {
            const auto kind = core.getExtInKind (a);
            addStereo (e.sourceForExtIn (a, 0), e.sourceForExtIn (a, 1), e.getExtInName (a),
                       kind == AppCore::ExtInKind::App ? fr ("son d'une appli")
                       : AppCore::isVirtualDevice (core.getExtInTarget (a)) ? fr ("micro virtuel")
                       : fr ("périphérique d'entrée Windows"));
        }
        for (int ch = 0; ch < e.getNumChannels(); ++ch)
            addMono (e.sourceForInput (ch), "IN " + juce::String (ch + 1), fr ("entrée brute (sans traitement)"));
        addStereo (e.sourceForMaster (0), e.sourceForMaster (1), "MASTER", fr ("le mix de la console"));
    }
    else
    {
        Row row;
        row.fixed = true;
        row.label = fr ("Toutes les voies de la console");
        row.tip = fr ("Le Master reçoit toutes les voies de la page CONSOLE, selon leur fader, pan et mute.");
        row.colour = Colours::line;
        newSources.push_back (row);
    }

    // destinations : paires de sorties de l'interface, sorties Windows
    const int l = srcL(), r = srcR();
    for (int p = 0; p * 2 + 1 < e.getNumOutputs(); ++p)
        if (core.isSourceSentToOutputPair (l, r, p))
        {
            Row row;
            row.label = "Out " + juce::String (p * 2 + 1) + "-" + juce::String (p * 2 + 2);
            row.tip = row.label + fr (" : sorties physiques de l'interface. Clic sur le niveau = le régler, × = retirer.");
            row.colour = Colours::output;
            row.gain = m.getGain (l, e.destForOutput (p * 2));
            row.remove = [this, p] { core.setSourceSentToOutputPair (srcL(), srcR(), p, false); };
            row.setGain = [this, p] (float g)
            {
                core.matrix.setGain (srcL(), core.engine.destForOutput (p * 2), g);
                core.matrix.setGain (srcR(), core.engine.destForOutput (p * 2 + 1), g);
            };
            newDests.push_back (row);
        }

    for (int v = 0; v < AudioEngine::numExtOuts; ++v)
    {
        const auto dev = core.getExtOutDevice (v);
        if (dev.isEmpty() || ! core.isSourceSentToDevice (l, r, dev))
            continue;
        Row row;
        row.label = AppCore::shortName (dev);
        const auto mic = AppCore::micForVirtualOutput (dev);
        row.detail = mic.isNotEmpty() ? fr ("micro : ") + mic : juce::String();
        row.tip = row.label + (mic.isNotEmpty() ? fr (" : périphérique virtuel. Dans Discord ou un jeu, choisissez le micro « ") + mic + fr (" ».")
                                                : fr (" : sortie Windows."));
        row.colour = Colours::ext;
        row.gain = m.getGain (l, e.destForExtOut (v, 0));
        row.remove = [this, dev] { core.setSourceSentToDevice (srcL(), srcR(), dev, false); };
        row.setGain = [this, v] (float g)
        {
            core.matrix.setGain (srcL(), core.engine.destForExtOut (v, 0), g);
            core.matrix.setGain (srcR(), core.engine.destForExtOut (v, 1), g);
        };
        newDests.push_back (row);
    }

    if (bus >= 0)
    {
        Row row;
        row.fixed = true;
        row.label = "OBS";
        row.detail = core.isObsShareActive() ? juce::String() : fr ("indisponible");
        row.tip = fr ("OBS : ajoutez la source « Diligence (bus audio) » et choisissez le groupe ") + juce::String (bus + 1)
                  + fr (". Toujours actif, rien à brancher.");
        row.colour = juce::Colour (0xff8c8c8c);
        newDests.push_back (row);
    }

    for (auto* list : { &newSources, &newDests })
        for (auto& row : *list)
            sig << row.label << '|' << row.detail << '|' << row.tip << '|' << row.gain << ';';
    sig << nameLabel.getText();

    if (sig == signature)
        return false;

    signature = sig;
    sources = std::move (newSources);
    dests = std::move (newDests);
    resized();
    repaint();
    return true;
}

int GroupCard::getIdealHeight() const
{
    const int nSrc = (int) sources.size(), nDst = (int) dests.size();
    return headerH + gap
         + titleH + juce::jmax (1, nSrc) * rowH + (bus >= 0 ? buttonH + gap : 0) + 18
         + titleH + volumeH + (bus >= 0 ? 19 : 0) + 18
         + titleH + juce::jmax (1, nDst) * rowH + buttonH + gap * 2;
}

void GroupCard::resized()
{
    auto r = getLocalBounds().reduced (8, 0);
    nameLabel.setBounds (r.removeFromTop (headerH).reduced (6, 4).withTrimmedRight (92));
    r.removeFromTop (gap);

    srcTitle = r.removeFromTop (titleH);
    auto y = r.getY();
    for (auto& row : sources) { row.bounds = { r.getX(), y, r.getWidth(), rowH - 2 }; y += rowH; }
    if (sources.empty()) y += rowH;
    r.setTop (y);
    if (bus >= 0)
    {
        addSource.setBounds (r.removeFromTop (buttonH));
        r.removeFromTop (gap);
    }
    r.removeFromTop (18);

    volTitle = r.removeFromTop (titleH);
    if (fxSlots != nullptr)
    {
        fxSlots->setBounds (r.removeFromTop (15));
        r.removeFromTop (4);
    }
    auto vol = r.removeFromTop (volumeH).reduced (0, 4);
    mute.setBounds (vol.removeFromLeft (52).withSizeKeepingCentre (52, 22));
    vol.removeFromLeft (8);
    auto meters = vol.removeFromBottom (8);
    meterL.setBounds (meters.removeFromTop (3));
    meters.removeFromTop (2);
    meterR.setBounds (meters.removeFromTop (3));
    fader.setBounds (vol);
    r.removeFromTop (18);

    dstTitle = r.removeFromTop (titleH);
    y = r.getY();
    for (auto& row : dests) { row.bounds = { r.getX(), y, r.getWidth(), rowH - 2 }; y += rowH; }
    if (dests.empty()) y += rowH;
    r.setTop (y);
    addDest.setBounds (r.removeFromTop (buttonH));
}

void GroupCard::paint (juce::Graphics& g)
{
    auto b = getLocalBounds();
    paintTexture (g, b, Colours::panel);
    g.setColour (Colours::border);
    g.drawRect (b, 1);

    // bandeau du nom
    auto head = b.removeFromTop (headerH).reduced (6, 4);
    juce::ColourGradient grad (accent().brighter (0.15f), 0.0f, (float) head.getY(), accent().darker (0.35f), 0.0f, (float) head.getBottom(), false);
    g.setGradientFill (grad);
    g.fillRect (head);
    g.setColour (juce::Colours::black);
    g.drawRect (head, 1);
    g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
    g.drawText (bus < 0 ? fr ("MIX CONSOLE") : "GROUPE " + juce::String (bus + 1), head.removeFromRight (96).reduced (6, 0),
                juce::Justification::centredRight);

    auto section = [&] (juce::Rectangle<int> t, const juce::String& text, const juce::String& hint)
    {
        g.setColour (Colours::text);
        g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        g.drawText (text, t, juce::Justification::centredLeft);
        g.setColour (Colours::textDim);
        g.setFont (juce::FontOptions (10.5f));
        g.drawText (hint, t.withTrimmedLeft (juce::GlyphArrangement::getStringWidthInt (juce::FontOptions (11.0f, juce::Font::bold), text) + 8),
                    juce::Justification::centredLeft);
    };

    auto arrow = [&] (int yTop)
    {
        const float cx = (float) getWidth() * 0.5f, yy = (float) yTop + 4.0f;
        juce::Path p;
        p.addTriangle (cx - 7.0f, yy, cx + 7.0f, yy, cx, yy + 9.0f);
        g.setColour (accent().withAlpha (0.8f));
        g.fillPath (p);
    };

    section (srcTitle, fr ("REÇOIT"), {});
    section (volTitle, bus >= 0 ? "EFFETS ET VOLUME" : "VOLUME", {});
    section (dstTitle, "ENVOIE VERS", {});
    arrow (volTitle.getY() - 18);
    arrow (dstTitle.getY() - 18);

    auto paintRows = [&] (std::vector<Row>& rows, int base, const juce::String& emptyText, juce::Rectangle<int> title)
    {
        if (rows.empty())
        {
            g.setColour (Colours::textDim.withAlpha (0.8f));
            g.setFont (juce::FontOptions (11.5f, juce::Font::italic));
            g.drawText (emptyText, title.translated (0, titleH).withHeight (rowH).withTrimmedLeft (10), juce::Justification::centredLeft);
        }
        for (int i = 0; i < (int) rows.size(); ++i)
        {
            auto& row = rows[(size_t) i];
            auto rb = row.bounds;
            const bool hot = hoverRow == base + i;
            g.setColour (hot && ! row.fixed ? Colours::raised : Colours::panelLight);
            g.fillRect (rb);
            g.setColour (row.colour);
            g.fillRect (rb.removeFromLeft (4));
            rb.removeFromLeft (6);

            if (! row.fixed)
            {
                auto x = rb.removeFromRight (22);
                g.setColour (hot && hoverRemove ? Colours::mute : Colours::textDim);
                g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
                g.drawText (juce::String (juce::CharPointer_UTF8 ("\xc3\x97")), x, juce::Justification::centred);

                auto lcd = rb.removeFromRight (52).reduced (2, 4);
                g.setColour (Colours::lcdBack);
                g.fillRect (lcd);
                g.setColour (Colours::lcd);
                g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
                g.drawText (dbText (row.gain), lcd, juce::Justification::centred);
                rb.removeFromRight (4);
            }

            g.setColour (Colours::text);
            g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
            if (row.detail.isEmpty())
            {
                g.drawText (row.label, rb, juce::Justification::centredLeft, true);
                continue;
            }
            g.drawText (row.label, rb.removeFromTop (rb.getHeight() / 2 + 2), juce::Justification::bottomLeft, true);
            g.setColour (Colours::textDim);
            g.setFont (juce::FontOptions (9.5f));
            g.drawText (row.detail, rb, juce::Justification::topLeft, true);
        }
    };

    paintRows (sources, 0, fr ("Rien pour l'instant : ajoute une source"), srcTitle);
    paintRows (dests, (int) sources.size(), fr ("Ne part nulle part"), dstTitle);
}

void GroupCard::mouseMove (const juce::MouseEvent& e)
{
    int hit = -1;
    bool onRemove = false;
    for (int i = 0; i < (int) (sources.size() + dests.size()); ++i)
    {
        auto& row = i < (int) sources.size() ? sources[(size_t) i] : dests[(size_t) i - sources.size()];
        if (row.bounds.contains (e.getPosition()))
        {
            hit = i;
            onRemove = e.x >= row.bounds.getRight() - 22;
        }
    }
    if (hit != hoverRow || onRemove != hoverRemove)
    {
        hoverRow = hit;
        hoverRemove = onRemove;
        repaint();
    }
}

juce::String GroupCard::getTooltip()
{
    if (hoverRow >= 0 && hoverRow < (int) (sources.size() + dests.size()))
        return hoverRow < (int) sources.size() ? sources[(size_t) hoverRow].tip : dests[(size_t) hoverRow - sources.size()].tip;
    return bus < 0 ? fr ("MASTER : le mix de la console. Choisissez en bas où il part (casque, enceintes…).")
                   : fr ("Groupe ") + juce::String (bus + 1) + fr (" : il reçoit des sources (en haut), a son volume, et part vers des sorties (en bas). "
                                                                 "Double-clic sur le nom pour le renommer.");
}

void GroupCard::mouseExit (const juce::MouseEvent&)
{
    hoverRow = -1;
    repaint();
}

void GroupCard::mouseUp (const juce::MouseEvent& e)
{
    for (int i = 0; i < (int) (sources.size() + dests.size()); ++i)
    {
        auto& row = i < (int) sources.size() ? sources[(size_t) i] : dests[(size_t) i - sources.size()];
        if (! row.bounds.contains (e.getPosition()) || row.fixed)
            continue;
        if (e.x >= row.bounds.getRight() - 22)
        {
            if (row.remove) row.remove();
            refresh();
        }
        else if (e.x >= row.bounds.getRight() - 78 || e.mods.isPopupMenu())
            showGainMenu (row);
        return;
    }
}

void GroupCard::showGainMenu (Row& row)
{
    juce::PopupMenu m;
    m.addSectionHeader (fr ("Niveau de « ") + row.label + fr (" »"));
    const float presets[] = { 6.0f, 3.0f, 0.0f, -3.0f, -6.0f, -10.0f, -15.0f, -20.0f, -30.0f };
    for (int i = 0; i < (int) std::size (presets); ++i)
    {
        const float g = juce::Decibels::decibelsToGain (presets[i]);
        m.addItem (i + 1, (presets[i] > 0 ? "+" : "") + juce::String ((int) presets[i]) + " dB", true, std::abs (row.gain - g) < 0.01f);
    }
    m.addSeparator();
    m.addItem (100, fr ("Retirer"));
    auto setGain = row.setGain;
    auto remove = row.remove;
    m.showMenuAsync (juce::PopupMenu::Options(), [this, setGain, remove, presets] (int r)
    {
        if (r >= 1 && r <= 9 && setGain) setGain (juce::Decibels::decibelsToGain (presets[r - 1]));
        if (r == 100 && remove) remove();
        refresh();
    });
}

void GroupCard::connectSource (int l, int r)
{
    core.matrix.setGain (l, destL(), 1.0f);
    core.matrix.setGain (r, destR(), 1.0f);
    refresh();
}

void GroupCard::addSourceMenu()
{
    auto& e = core.engine;
    juce::PopupMenu m;

    juce::PopupMenu voices, raw;
    for (int ch = 0; ch < e.getNumChannels(); ++ch)
    {
        const int s = e.sourceForStrip (ch);
        voices.addItem (1000 + ch, e.getChannelName (ch), true, core.matrix.isConnected (s, destL()));
        raw.addItem (2000 + ch, "IN " + juce::String (ch + 1) + "  (" + e.getChannelName (ch) + ")", true,
                     core.matrix.isConnected (e.sourceForInput (ch), destL()));
    }
    m.addSectionHeader (fr ("CONSOLE"));
    m.addSubMenu (fr ("Voies de la console (avec EQ, comp, fader)"), voices);

    // micros virtuels et périphériques d'entrée : déjà branchés, puis à brancher
    const auto inputs = core.listInputDevices();
    juce::StringArray virtualIns, otherIns;
    for (auto& d : inputs)
        (AppCore::isVirtualDevice (d) ? virtualIns : otherIns).add (d);

    m.addSectionHeader (fr ("APPLIS ET PÉRIPHÉRIQUES"));
    for (int a = 0; a < AudioEngine::numExtIns; ++a)
        if (core.getExtInKind (a) != AppCore::ExtInKind::None)
            m.addItem (3000 + a, e.getExtInName (a), true, core.matrix.isConnected (e.sourceForExtIn (a, 0), destL()));

    m.addItem (7600, fr ("Sons système de Windows (notifications, alertes)…"));
    m.addItem (7500, fr ("Tout le son du PC (sauf Diligence)"), AppCapture::isSupported());

    const auto apps = AppCapture::listAudioApps();
    juce::PopupMenu appMenu;
    for (int i = 0; i < apps.size(); ++i)
        appMenu.addItem (4000 + i, apps[i].name);
    if (apps.isEmpty())
        appMenu.addItem (-1, fr ("Aucune appli ne joue de son pour l'instant : lance le son, puis rouvre ce menu"), false);
    m.addSubMenu (fr ("Capter le son d'une appli…"), appMenu, AppCapture::isSupported());

    juce::PopupMenu virtMenu, devMenu;
    for (int i = 0; i < virtualIns.size(); ++i)
        virtMenu.addItem (5000 + i, AppCore::shortName (virtualIns[i]));
    for (int i = 0; i < otherIns.size(); ++i)
        devMenu.addItem (6000 + i, AppCore::shortName (otherIns[i]));
    m.addSubMenu (fr ("Micros virtuels (VB-Matrix Out, CABLE Output…)"), virtMenu, ! virtualIns.isEmpty());
    m.addSubMenu (fr ("Autres périphériques d'entrée Windows"), devMenu, ! otherIns.isEmpty());

    m.addSectionHeader (fr ("AVANCÉ"));
    m.addSubMenu (fr ("Entrées brutes de l'interface (sans traitement)"), raw);
    m.addItem (7000, fr ("Le MASTER (mix de la console)"), true, core.matrix.isConnected (e.sourceForMaster (0), destL()));

    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&addSource),
                     [this, apps, virtualIns, otherIns] (int r)
    {
        auto& en = core.engine;
        auto captureNew = [this] (AppCore::ExtInKind kind, const juce::String& target)
        {
            for (int a = 0; a < AudioEngine::numExtIns; ++a)   // déjà capté : on réutilise
                if (core.getExtInKind (a) == kind && core.getExtInTarget (a) == target)
                    return a;
            const int slot = core.firstFreeExtIn();
            if (slot < 0 && core.isVbFixed() && kind == AppCore::ExtInKind::App)
            {
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, fr ("Ajouter une source"),
                    fr ("Avec VB-Matrix, une appli passe par un VBMatrix In :\n\n"
                        "1. MATRICE → VB-MATRIX : choisis le In de l'appli (en bas).\n"
                        "2. Ici, ajoute la source « VBMatrix Out » qui reçoit ce In (micros virtuels)."));
                return -1;
            }
            if (slot < 0)
            {
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, fr ("Ajouter une source"),
                                                        fr ("Les 8 entrées « applis et périphériques » sont prises. Libérez-en une dans la vue Grille."));
                return -1;
            }
            core.setExtIn (slot, kind, target);
            return slot;
        };

        if (r >= 1000 && r < 2000)
        {
            const int s = en.sourceForStrip (r - 1000);
            if (core.matrix.isConnected (s, destL())) { core.matrix.setGain (s, destL(), 0.0f); core.matrix.setGain (s, destR(), 0.0f); refresh(); }
            else connectSource (s, s);
        }
        else if (r >= 2000 && r < 3000)
        {
            const int s = en.sourceForInput (r - 2000);
            if (core.matrix.isConnected (s, destL())) { core.matrix.setGain (s, destL(), 0.0f); core.matrix.setGain (s, destR(), 0.0f); refresh(); }
            else connectSource (s, s);
        }
        else if (r >= 3000 && r < 4000)
        {
            const int a = r - 3000;
            const int l = en.sourceForExtIn (a, 0), rr = en.sourceForExtIn (a, 1);
            if (core.matrix.isConnected (l, destL())) { core.matrix.setGain (l, destL(), 0.0f); core.matrix.setGain (rr, destR(), 0.0f); refresh(); }
            else connectSource (l, rr);
        }
        else if (r >= 4000 && r < 5000 && juce::isPositiveAndBelow (r - 4000, apps.size()))
        {
            if (const int a = captureNew (AppCore::ExtInKind::App, apps[r - 4000].name); a >= 0)
                connectSource (en.sourceForExtIn (a, 0), en.sourceForExtIn (a, 1));
        }
        else if (r >= 5000 && r < 6000 && juce::isPositiveAndBelow (r - 5000, virtualIns.size()))
        {
            if (const int a = captureNew (AppCore::ExtInKind::Device, virtualIns[r - 5000]); a >= 0)
                connectSource (en.sourceForExtIn (a, 0), en.sourceForExtIn (a, 1));
        }
        else if (r >= 6000 && r < 7000 && juce::isPositiveAndBelow (r - 6000, otherIns.size()))
        {
            if (const int a = captureNew (AppCore::ExtInKind::Device, otherIns[r - 6000]); a >= 0)
                connectSource (en.sourceForExtIn (a, 0), en.sourceForExtIn (a, 1));
        }
        else if (r == 7500)
        {
            if (const int a = captureNew (AppCore::ExtInKind::App, AppCore::systemSoundTarget()); a >= 0)
                connectSource (en.sourceForExtIn (a, 0), en.sourceForExtIn (a, 1));
        }
        else if (r == 7600)
        {
            // Windows ne laisse pas capter les sons système seuls : on les envoie dans un haut-parleur virtuel libre
            // (VBMatrix In n), et on capte le micro correspondant (VBMatrix Out n).
            // « Libre » = rien ne l'utilise vraiment dans le patch : une sortie / entrée externe déjà ouverte mais
            // reliée à aucun groupe compte comme libre (Diligence ouvre souvent les 8 VBMatrix d'office).
            const auto sysName = AppRouting::systemSoundsName();
            auto destUsed = [this] (int d)
            {
                for (int s = 0; s < core.engine.getNumSources(); ++s)
                    if (core.matrix.isConnected (s, d)) return true;
                return false;
            };
            auto srcUsed = [this] (int s)
            {
                for (int d = 0; d < core.engine.getNumDestinations(); ++d)
                    if (core.matrix.isConnected (s, d)) return true;
                return false;
            };
            auto speakerBusy = [&] (const juce::String& out)
            {
                const int v = core.extOutSlotFor (out);
                return (v >= 0 && (destUsed (core.engine.destForExtOut (v, 0)) || destUsed (core.engine.destForExtOut (v, 1))))
                       || core.appUsingOutput (out, sysName).isNotEmpty();
            };
            auto micBusy = [&] (const juce::String& in)
            {
                for (int a = 0; a < AudioEngine::numExtIns; ++a)
                    if (core.getExtInKind (a) == AppCore::ExtInKind::Device && core.getExtInTarget (a) == in
                        && (srcUsed (core.engine.sourceForExtIn (a, 0)) || srcUsed (core.engine.sourceForExtIn (a, 1))))
                        return true;
                return false;
            };

            const auto ins = core.listInputDevices();
            juce::String speaker, mic;
            const auto already = core.getAppOutput (sysName);   // déjà réglé : on garde le même
            for (auto& out : core.listOutputDevices())
            {
                const auto micName = AppCore::micForVirtualOutput (out);
                if (micName.isEmpty() || (out != already && speakerBusy (out)))
                    continue;
                for (auto& in : ins)
                    if (AppCore::shortName (in).equalsIgnoreCase (micName) && (out == already || ! micBusy (in)))
                    {
                        if (speaker != already || speaker.isEmpty()) { speaker = out; mic = in; }   // le dernier libre (ex. VBMatrix In 8)
                    }
            }
            if (mic.isEmpty())
            {
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, fr ("Sons système de Windows"),
                    fr ("Aucun haut-parleur virtuel libre : tous les VBMatrix In (ou CABLE Input) sont déjà utilisés par un groupe ou une appli.\n\n"
                        "Libère-en un, ou choisis la sortie des sons système dans MATRICE → APPLIS → SORTIES."));
                return;
            }
            if (const int a = captureNew (AppCore::ExtInKind::Device, mic); a >= 0)
                connectSource (en.sourceForExtIn (a, 0), en.sourceForExtIn (a, 1));

            const auto spk = AppCore::shortName (speaker);
            if (core.isVbFixed())   // VB-Matrix fixe : In n doit bien ressortir par Out n
                if (const int v = core.extOutSlotFor (speaker); juce::isPositiveAndBelow (v, AppCore::numVb))
                    core.setVbPatched (v, v, true);

            // Diligence règle lui-même la sortie des sons système (comme le mélangeur de volume de Windows)
            if (AppRouting::isSupported() && core.setAppOutput (sysName, speaker).isEmpty())
            {
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, fr ("Sons système de Windows"),
                    fr ("C'est fait : les sons système de Windows jouent sur « ") + spk + fr (" » et arrivent dans ce groupe.\n\n"
                        "Tu peux changer ça dans MATRICE → APPLIS → SORTIES."));
                return;
            }

            auto* w = new juce::AlertWindow (fr ("Sons système de Windows"),
                fr ("Dernière étape, à faire une seule fois dans Windows :\n\n"
                    "1. Clique « Ouvrir les réglages Windows » (Son > Mélangeur de volume).\n"
                    "2. Sur la ligne « Sons système », choisis la sortie « ") + spk + fr (" ».\n\n"
                    "Les notifications et alertes de Windows arriveront alors dans ce groupe, "
                    "et plus du tout dans tes haut-parleurs.")
                + (spk.startsWithIgnoreCase ("VBMatrix") ? fr ("\n\nVB-Matrix doit être lancé pour que ce haut-parleur virtuel laisse passer le son.") : juce::String()),
                juce::MessageBoxIconType::InfoIcon);
            w->addButton (fr ("Ouvrir les réglages Windows"), 1);
            w->addButton ("OK", 0);
            w->enterModalState (true, juce::ModalCallbackFunction::create ([] (int res)
            {
                if (res == 1)
                    juce::Process::openDocument ("ms-settings:apps-volume", {});
            }), true);
        }
        else if (r == 7000)
        {
            const int l = en.sourceForMaster (0), rr = en.sourceForMaster (1);
            if (core.matrix.isConnected (l, destL())) { core.matrix.setGain (l, destL(), 0.0f); core.matrix.setGain (rr, destR(), 0.0f); refresh(); }
            else connectSource (l, rr);
        }
    });
}

void GroupCard::addDestinationMenu()
{
    juce::PopupMenu m;
    const int l = srcL(), r = srcR();

    m.addSectionHeader (fr ("SORTIES DE L'INTERFACE (TASCAM)"));
    const int pairs = core.engine.getNumOutputs() / 2;
    for (int p = 0; p < pairs; ++p)
        m.addItem (1 + p, "Out " + juce::String (p * 2 + 1) + "-" + juce::String (p * 2 + 2), true, core.isSourceSentToOutputPair (l, r, p));
    if (pairs == 0)
        m.addItem (-1, fr ("Interface audio non connectée"), false);

    const auto devices = core.listOutputDevices();
    juce::StringArray virtuals, others, vbIns;
    const bool fixed = core.isVbFixed();
    for (int v = 0; v < AppCore::numVb && fixed; ++v)
        vbIns.add (core.getExtOutDevice (v));
    for (auto& d : devices)
    {
        if (fixed && vbIns.contains (d)) continue;
        (AppCore::isVirtualDevice (d) ? virtuals : others).add (d);
    }

    if (fixed)
    {
        m.addSectionHeader (fr ("VBMATRIX IN (haut-parleurs virtuels, suivent la grille VB-Matrix)"));
        for (int v = 0; v < AppCore::numVb; ++v)
        {
            juce::StringArray to;
            for (int o = 0; o < AppCore::numVb; ++o)
                if (core.isVbPatched (v, o)) to.add ("Out " + juce::String (o + 1));
            m.addItem (100 + v, core.vbInLabel (v) + (to.isEmpty() ? fr ("   (relié à rien)") : fr ("   → ") + to.joinIntoString (", ")),
                       vbIns[v].isNotEmpty(), core.isSourceSentToDevice (l, r, vbIns[v]));
        }
        m.addSectionHeader (fr ("VBMATRIX OUT (micros virtuels pour Discord, OBS, jeux…)"));
        for (int o = 0; o < AppCore::numVb; ++o)
            m.addItem (200 + o, core.vbOutLabel (o) + fr ("   (par In ") + juce::String (o + 1) + ")",
                       vbIns[o].isNotEmpty(), core.isSourceSentToDevice (l, r, vbIns[o]) && core.isVbPatched (o, o));
    }

    if (! virtuals.isEmpty() || ! fixed)
    {
        m.addSectionHeader (fixed ? fr ("AUTRES PÉRIPHÉRIQUES VIRTUELS") : fr ("PÉRIPHÉRIQUES VIRTUELS (vers Discord, jeux, autres applis)"));
        if (virtuals.isEmpty())
            m.addItem (-1, fr ("Aucun installé (VB-Matrix, VB-Cable…)"), false);
        for (int i = 0; i < virtuals.size(); ++i)
        {
            const auto mic = AppCore::micForVirtualOutput (virtuals[i]);
            m.addItem (400 + i, AppCore::shortName (virtuals[i]) + (mic.isNotEmpty() ? fr ("   → micro « ") + mic + fr (" »") : juce::String()),
                       true, core.isSourceSentToDevice (l, r, virtuals[i]));
        }
    }

    m.addSectionHeader (fr ("PÉRIPHÉRIQUES WINDOWS (casque Bluetooth, haut-parleurs, HDMI…)"));
    if (others.isEmpty())
        m.addItem (-1, fr ("Aucun autre périphérique de sortie"), false);
    for (int i = 0; i < others.size(); ++i)
        m.addItem (300 + i, AppCore::shortName (others[i]), true, core.isSourceSentToDevice (l, r, others[i]));

    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&addDest), [this, virtuals, others, vbIns] (int res)
    {
        const int sl = srcL(), sr = srcR();
        juce::String err;
        auto toggle = [&] (const juce::String& dev) { err = core.setSourceSentToDevice (sl, sr, dev, ! core.isSourceSentToDevice (sl, sr, dev)); };

        if (res >= 1 && res < 100)
            core.setSourceSentToOutputPair (sl, sr, res - 1, ! core.isSourceSentToOutputPair (sl, sr, res - 1));
        else if (res >= 100 && res < 200 && juce::isPositiveAndBelow (res - 100, vbIns.size()))
            toggle (vbIns[res - 100]);
        else if (res >= 200 && res < 300 && juce::isPositiveAndBelow (res - 200, vbIns.size()))
        {
            // vers le micro VBMatrix Out n : on joue dans VBMatrix In n, relié à Out n dans VB-Matrix
            const int o = res - 200;
            const bool on = ! (core.isSourceSentToDevice (sl, sr, vbIns[o]) && core.isVbPatched (o, o));
            if (on) core.setVbPatched (o, o, true);
            err = core.setSourceSentToDevice (sl, sr, vbIns[o], on);
        }
        else if (res >= 300 && res < 400 && juce::isPositiveAndBelow (res - 300, others.size()))
            toggle (others[res - 300]);
        else if (res >= 400 && juce::isPositiveAndBelow (res - 400, virtuals.size()))
            toggle (virtuals[res - 400]);
        if (err.isNotEmpty())
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, fr ("Ajouter une destination"), err);
        refresh();
    });
}

void GroupCard::updateMeters()
{
    if (bus >= 0)
    {
        meterL.pushPeak (core.engine.takeBusPeak (bus, 0));
        meterR.pushPeak (core.engine.takeBusPeak (bus, 1));
        fxSlots->refresh();
    }
    else
    {
        meterL.pushPeak (core.engine.takeDestinationPeak (core.engine.destForOutput (0)));
        meterR.pushPeak (core.engine.takeDestinationPeak (core.engine.destForOutput (1)));
    }
}

//==============================================================================
FlowView::FlowView (AppCore& c) : core (c)
{
    cards.add (new GroupCard (core, -1));
    for (int b = 0; b < AudioEngine::numBuses; ++b)
        cards.add (new GroupCard (core, b));
    for (auto* card : cards)
        addChildComponent (card);

    newGroup.setTooltip (fr ("Utiliser un groupe libre (8 au total) : par exemple « Discord », « Stream », « Casque »"));
    newGroup.onClick = [this]
    {
        for (auto* card : cards)
            if (card->getBus() >= 0 && ! card->isUsed() && ! revealed[(size_t) card->getBus()])
            {
                revealed[(size_t) card->getBus()] = true;
                break;
            }
        layout();
    };
    addAndMakeVisible (newGroup);
    layout();
}

void FlowView::refresh()
{
    bool changed = false;
    for (auto* card : cards)
        changed = card->refresh() || changed;
    if (changed)
        layout();
}

void FlowView::updateMeters()
{
    for (auto* card : cards)
        if (card->isVisible())
            card->updateMeters();
}

void FlowView::layout()
{
    int x = 12, maxH = 0;
    bool anyHidden = false;
    for (auto* card : cards)
    {
        const bool show = card->getBus() < 0 || card->isUsed() || revealed[(size_t) card->getBus()];
        card->setVisible (show);
        anyHidden = anyHidden || ! show;
        if (show)
            maxH = juce::jmax (maxH, card->getIdealHeight());
    }
    const int h = juce::jmax (maxH, minHeight - 24);
    for (auto* card : cards)
        if (card->isVisible())
        {
            card->setBounds (x, 12, GroupCard::width, h);
            x += GroupCard::width + 12;
        }
    newGroup.setVisible (anyHidden);
    newGroup.setBounds (x, 12, 170, 40);
    setSize (x + (anyHidden ? 190 : 0), h + 24);
}

void FlowView::resized() {}

void FlowView::paint (juce::Graphics& g)
{
    g.fillAll (Colours::background);
}

} // namespace diligence
