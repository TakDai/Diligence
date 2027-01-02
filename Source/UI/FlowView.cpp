#include "../Bridge/DawBridge.h"
#include "FlowView.h"
#include "Modules.h"
#include "../Bridge/AppCapture.h"

namespace diligence
{

namespace
{
    constexpr int rowH = 28, titleH = 22, headerH = 42, buttonH = 26, volumeH = 54, gap = 8;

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
    nameLabel.setColour (juce::Label::textColourId, Colours::text);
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
        nameLabel.setText (fr ("MASTER"), juce::dontSendNotification);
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

    collapseBtn.setTooltip (fr ("Réduire / agrandir ce groupe"));
    collapseBtn.onClick = [this] { setCollapsed (! collapsed); };

    deleteBtn.setTooltip (fr ("Supprimer ce groupe (retire ses branchements et effets)"));
    deleteBtn.setColour (juce::TextButton::buttonColourId, Colours::mute.withAlpha (0.35f));
    deleteBtn.onClick = [this] { if (onDeleteRequested && bus >= 0) onDeleteRequested (bus); };

    for (auto* comp : std::initializer_list<juce::Component*> { &nameLabel, &collapseBtn, &fader, &mute, &meterL, &meterR, &addDest })
        addAndMakeVisible (comp);
    if (bus >= 0)
    {
        addAndMakeVisible (addSource);
        addAndMakeVisible (deleteBtn);
    }

    refresh();
}

void GroupCard::setCollapsed (bool c)
{
    if (collapsed == c)
        return;
    collapsed = c;
    collapseBtn.setButtonText (collapsed ? "+" : juce::String (juce::CharPointer_UTF8 ("\xe2\x88\x92")));
    fader.setSliderStyle (collapsed ? juce::Slider::LinearVertical : juce::Slider::LinearHorizontal);
    fader.getProperties().set ("hfader", ! collapsed);
    fader.setTextBoxStyle (collapsed ? juce::Slider::TextBoxBelow : juce::Slider::TextBoxRight, false, collapsed ? 54 : 58, 18);
    if (bus >= 0)
        addSource.setVisible (! collapsed);
    addDest.setVisible (! collapsed);
    if (fxSlots != nullptr)
        fxSlots->setVisible (! collapsed);
    resized();
    repaint();
    if (onLayoutChanged)
        onLayoutChanged();
}

int GroupCard::srcL() const  { return bus < 0 ? core.engine.sourceForMaster (0) : core.engine.sourceForBus (bus, 0); }
int GroupCard::srcR() const  { return bus < 0 ? core.engine.sourceForMaster (1) : core.engine.sourceForBus (bus, 1); }
int GroupCard::destL() const { return core.engine.destForBus (bus, 0); }
int GroupCard::destR() const { return core.engine.destForBus (bus, 1); }
juce::Colour GroupCard::accent() const { return bus < 0 ? Colours::master : Colours::bus; }

bool GroupCard::isUsed() const
{
    return bus < 0 || ! sources.empty() || ! dests.empty()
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
            row.points = { { l, destL() }, { r, destR() } };
            row.canDry = e.isBusSource (l);   // un autre groupe : avec ou sans ses effets
            row.canMono = true;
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
            row.points = { { s, destL() }, { s, destR() } };
            row.canDry = s >= e.sourceForStrip (0);   // voie de la console : avec ou sans ses effets
            row.canMono = row.canDry;                 // une voie n'est stéréo qu'avec un plugin stéréo
            row.rawInput = s >= e.sourceForInput (0) && s < e.sourceForInput (e.getNumChannels());
            if (row.rawInput)
                row.canDry = row.canMono = true;   // BRUT ou avec les effets de sa voie (appliqués dans le patch)
            newSources.push_back (row);
        };

        for (int ch = 0; ch < e.getNumChannels(); ++ch)
            addMono (e.sourceForStrip (ch), e.getChannelName (ch), fr ("voie de la console (après EQ / comp / fader)"));
        for (int a = 0; a < AudioEngine::numExtIns; ++a)
        {
            const auto kind = core.getExtInKind (a);
            addStereo (e.sourceForExtIn (a, 0), e.sourceForExtIn (a, 1), e.getExtInName (a),
                       kind == AppCore::ExtInKind::App ? fr ("son d'une appli")
                       : kind == AppCore::ExtInKind::Loopback ? fr ("tout ce qui joue sur cette sortie Windows")
                       : AppCore::isVirtualDevice (core.getExtInTarget (a)) ? fr ("micro virtuel")
                       : fr ("périphérique d'entrée Windows"));
        }
        for (int ch = 0; ch < e.getNumChannels(); ++ch)
            addMono (e.sourceForInput (ch), "IN " + juce::String (ch + 1), fr ("entrée brute (sans traitement)"));
        addStereo (e.sourceForMaster (0), e.sourceForMaster (1), "MASTER", fr ("le mix de la console"));
        for (int b = 0; b < AudioEngine::numBuses; ++b)
            if (b != bus)
                addStereo (e.sourceForBus (b, 0), e.sourceForBus (b, 1), e.getBusName (b), fr ("un autre groupe (après son fader)"));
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
            row.points = { { l, e.destForOutput (p * 2) }, { r, e.destForOutput (p * 2 + 1) } };
            row.canDry = bus >= 0;
            row.canMono = true;
            row.setGain = [this, p] (float g)
            {
                core.matrix.setGain (srcL(), core.engine.destForOutput (p * 2), g);
                core.matrix.setGain (srcR(), core.engine.destForOutput (p * 2 + 1), g);
            };
            newDests.push_back (row);
        }

    if (bus >= 0)
        for (int b = 0; b < AudioEngine::numBuses; ++b)
        {
            if (b == bus || ! (m.isConnected (l, e.destForBus (b, 0)) || m.isConnected (r, e.destForBus (b, 1))))
                continue;
            Row row;
            row.label = e.getBusName (b);
            row.detail = fr ("groupe");
            row.tip = row.label + fr (" : ce groupe s'ajoute à l'autre (après son fader). Clic sur le niveau = le régler, × = retirer.");
            row.colour = Colours::bus;
            row.gain = juce::jmax (m.getGain (l, e.destForBus (b, 0)), m.getGain (r, e.destForBus (b, 1)));
            row.remove = [this, b] { core.matrix.setGain (srcL(), core.engine.destForBus (b, 0), 0.0f); core.matrix.setGain (srcR(), core.engine.destForBus (b, 1), 0.0f); };
            row.setGain = [this, b] (float g) { core.matrix.setGain (srcL(), core.engine.destForBus (b, 0), g); core.matrix.setGain (srcR(), core.engine.destForBus (b, 1), g); };
            row.points = { { l, e.destForBus (b, 0) }, { r, e.destForBus (b, 1) } };
            row.canDry = true;
            row.canMono = true;
            newDests.push_back (row);
        }

    for (int v = 0; v < AudioEngine::numExtOuts; ++v)
    {
        const auto dev = core.getExtOutDevice (v);
        if (dev.isEmpty() || ! core.isSourceSentToDevice (l, r, dev))
            continue;
        Row row;
        row.label = core.isVbFixed() && v < AppCore::numVb ? core.vbInLabel (v) : AppCore::shortName (dev);
        const auto mic = AppCore::micForVirtualOutput (dev);
        row.detail = mic.isNotEmpty() ? fr ("micro : ") + mic : juce::String();
        row.tip = row.label + (mic.isNotEmpty() ? fr (" : périphérique virtuel. Dans Discord ou un jeu, choisissez le micro « ") + mic + fr (" ».")
                                                : fr (" : sortie Windows."));
        row.colour = Colours::ext;
        row.gain = m.getGain (l, e.destForExtOut (v, 0));
        row.remove = [this, dev] { core.setSourceSentToDevice (srcL(), srcR(), dev, false); };
        row.points = { { l, e.destForExtOut (v, 0) }, { r, e.destForExtOut (v, 1) } };
        row.canDry = bus >= 0;
        row.canMono = true;
        row.setGain = [this, v] (float g)
        {
            core.matrix.setGain (srcL(), core.engine.destForExtOut (v, 0), g);
            core.matrix.setGain (srcR(), core.engine.destForExtOut (v, 1), g);
        };
        newDests.push_back (row);
    }

    if (bus >= 0 && bus < (int) busshare::maxBuses && Modules::isEnabled (Modules::obs) && core.engine.isBusSentToObs (bus))
    {
        Row row;
        row.label = "OBS Studio";
        row.detail = core.isObsShareActive() ? fr ("piste ") + juce::String (bus + 1) : fr ("indisponible");
        row.tip = fr ("OBS Studio : ce groupe est envoyé vers OBS (source « Diligence (bus audio) », piste ")
                  + juce::String (bus + 1) + fr ("). Cliquez sur × pour couper l'envoi vers OBS.");
        row.colour = Colours::accent;
        row.remove = [this] { core.engine.setBusSendToObs (bus, false); };
        newDests.push_back (row);
    }

    for (auto* list : { &newSources, &newDests })
        for (auto& row : *list)
        {
            if (row.rawInput)
            {
                bool fx = false;
                for (auto& pt : row.points)
                    fx = fx || m.isFx (pt.first, pt.second);
                row.dry = ! fx;
                row.tip << (fx ? fr (" Bouton FX : cette entrée part avec les effets de sa voie, avant fader (clic = son brut).")
                               : fr (" Bouton BRUT : son brut de l'entrée (clic = avec les effets de sa voie)."));
            }
            else if (row.canDry)
            {
                for (auto& pt : row.points)
                    row.dry = row.dry || m.isDry (pt.first, pt.second);
                row.tip << (row.dry ? fr (" Bouton SANS : cet envoi part sans les effets de la source (clic = avec effets).")
                                    : fr (" Bouton FX : cet envoi part avec les effets de la source (clic = sans effets)."));
            }
            if (row.canMono)
            {
                for (auto& pt : row.points)
                    row.mono = row.mono || m.isMono (pt.first, pt.second);
                row.tip << (row.mono ? fr (" Bouton MONO : gauche et droite mélangées (clic = stéréo).")
                                     : fr (" Bouton ST : envoi en stéréo (clic = mono)."));
            }
            sig << row.label << '|' << row.detail << '|' << row.tip << '|' << row.gain << '|' << (int) row.dry << (int) row.mono << ';';
        }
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
    auto r = getLocalBounds().reduced (6, 0);
    if (collapsed)
    {
        auto head = r.removeFromTop (headerH).reduced (2, 6);
        if (bus >= 0)
        {
            deleteBtn.setBounds (head.removeFromRight (20).withSizeKeepingCentre (20, 22));
            head.removeFromRight (2);
        }
        collapseBtn.setBounds (head.removeFromRight (20).withSizeKeepingCentre (20, 22));
        nameLabel.setBounds (head);
        r.removeFromTop (24);   // place pour badge "X in → Y out"
        mute.setBounds (r.removeFromTop (24).reduced (10, 0));
        r.removeFromTop (8);
        auto body = r.withTrimmedBottom (10);
        auto meters = body.removeFromRight (20);
        meterL.setBounds (meters.removeFromLeft (8));
        meters.removeFromLeft (2);
        meterR.setBounds (meters.removeFromLeft (8));
        fader.setBounds (body.reduced (2, 0));
        return;
    }

    r = getLocalBounds().reduced (8, 0);
    auto head = r.removeFromTop (headerH).reduced (4, 4);
    if (bus >= 0)
    {
        deleteBtn.setBounds (head.removeFromRight (24).withSizeKeepingCentre (24, 22));
        head.removeFromRight (6);
    }
    collapseBtn.setBounds (head.removeFromRight (24).withSizeKeepingCentre (24, 22));
    head.removeFromRight (80);   // 10 px d'air + place pour "GROUPE N"
    nameLabel.setBounds (head.withTrimmedLeft (14));   // LED signal à gauche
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
    auto vol = r.removeFromTop (volumeH + 6).reduced (0, 2);
    mute.setBounds (vol.removeFromLeft (52).withSizeKeepingCentre (52, 22));
    vol.removeFromLeft (8);
    auto meters = vol.removeFromBottom (14);
    meterL.setBounds (meters.removeFromTop (6));
    meters.removeFromTop (2);
    meterR.setBounds (meters.removeFromTop (6));
    vol.removeFromBottom (2);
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
    const bool isMuted = bus >= 0 ? core.engine.getBusMute (bus).isOn() : core.engine.masterMute.isOn();
    const bool hasSignal = ! isMuted && livePeak > 0.002f;

    g.setColour (Colours::panel);
    g.fillRoundedRectangle (b.toFloat().reduced (0.5f), 7.0f);
    g.setColour (hasSignal ? accent().withAlpha (0.55f) : Colours::border);
    g.drawRoundedRectangle (b.toFloat().reduced (0.5f), 7.0f, 1.0f);

    // bandeau du nom : surface sombre, filet de couleur du groupe en haut + voyant LED signal
    auto head = b.removeFromTop (headerH).reduced (6, 4);
    g.setColour (Colours::panelLight);
    g.fillRoundedRectangle (head.toFloat(), 5.0f);
    g.setColour (isMuted ? Colours::mute : accent());
    g.fillRoundedRectangle (head.toFloat().removeFromTop (3.0f).reduced (4.0f, 0.0f), 1.5f);

    if (collapsed)
    {
        // Vue réduite : badge compact "X in → Y out" + LED d'état
        auto badge = juce::Rectangle<int> (8, headerH + 2, getWidth() - 16, 18);
        g.setColour (Colours::lcdBack);
        g.fillRoundedRectangle (badge.toFloat(), 3.0f);
        g.setColour (isMuted ? Colours::mute : hasSignal ? Colours::on : Colours::textDim);
        g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
        g.drawText (juce::String ((int) sources.size()) + " \xe2\x86\x92 " + juce::String ((int) dests.size()),
                    badge, juce::Justification::centred);
        return;
    }

    // LED d'état en temps réel (vert = son actif, rouge = MUTE, éteint = silence)
    const auto ledColour = isMuted ? Colours::mute : (hasSignal ? Colours::on : Colours::raised);
    g.setColour (ledColour);
    g.fillEllipse ((float) head.getX() + 6.0f, (float) head.getCentreY() - 3.5f, 7.0f, 7.0f);

    g.setColour (accent().withAlpha (0.9f));
    g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
    auto tagArea = head.withRight (collapseBtn.getX() - 10).removeFromRight (68);
    g.drawText (bus < 0 ? fr ("MIX") : "GROUPE " + juce::String (bus + 1),
                tagArea, juce::Justification::centredRight);

    auto section = [&] (juce::Rectangle<int> t, const juce::String& text, const juce::String& hint)
    {
        g.setColour (Colours::text);
        g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        g.drawText (text, t, juce::Justification::centredLeft);
        if (hint.isNotEmpty())
        {
            g.setColour (Colours::textDim);
            g.setFont (juce::FontOptions (10.0f));
            g.drawText (hint, t, juce::Justification::centredRight);
        }
    };

    auto arrow = [&] (int yTop)
    {
        const float cx = (float) getWidth() * 0.5f, yy = (float) yTop + 2.0f;
        const auto flowCol = isMuted ? Colours::mute.withAlpha (0.5f)
                           : hasSignal ? Colours::on : accent().withAlpha (0.75f);
        g.setColour (flowCol);
        g.drawLine (cx, yy, cx, yy + 7.0f, 2.0f);
        juce::Path p;
        p.addTriangle (cx - 6.0f, yy + 5.0f, cx + 6.0f, yy + 5.0f, cx, yy + 13.0f);
        g.fillPath (p);
    };

    section (srcTitle, fr ("REÇOIT"), juce::String ((int) sources.size()) + " source(s)");
    section (volTitle, bus >= 0 ? "EFFETS ET VOLUME" : "VOLUME", isMuted ? "MUET" : (hasSignal ? "SIGNAL OK" : "silence"));
    section (dstTitle, "ENVOIE VERS", juce::String ((int) dests.size()) + " sortie(s)");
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

                auto drawPill = [&g] (juce::Rectangle<int> area, bool lit, const juce::String& text, juce::Colour litColour)
                {
                    auto pill = area.reduced (1, 6).toFloat();
                    if (lit) { g.setColour (litColour); g.fillRoundedRectangle (pill, 3.0f); }
                    else     { g.setColour (Colours::textDim.withAlpha (0.7f)); g.drawRoundedRectangle (pill.reduced (0.5f), 3.0f, 1.0f); }
                    g.setColour (lit ? juce::Colour (0xff101214) : Colours::textDim);
                    g.setFont (juce::FontOptions (9.0f, juce::Font::bold));
                    g.drawText (text, pill, juce::Justification::centred);
                };
                const auto full = row.bounds;
                if (row.canDry)    // avec (FX allumé) ou sans les effets de la source
                    drawPill (fxPillArea (full), ! row.dry, row.dry ? (row.rawInput ? "BRUT" : "SANS") : "FX", Colours::accent);
                if (row.canMono)   // stéréo (ST) ou mono (MONO, allumé en jaune)
                    drawPill (monoPillArea (full), row.mono, row.mono ? "MONO" : "ST", Colours::solo);
                if (row.canDry || row.canMono)
                    rb.setRight (monoPillArea (full).getX() - 2);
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
        else if (row.canDry && fxPillArea (row.bounds).contains (e.getPosition()))
        {
            setRowDry (row, ! row.dry);
            refresh();
        }
        else if (row.canMono && monoPillArea (row.bounds).contains (e.getPosition()))
        {
            setRowMono (row, ! row.mono);
            refresh();
        }
        else if (e.x >= row.bounds.getRight() - 78 || e.mods.isPopupMenu())
            showGainMenu (row);
        return;
    }
}

juce::Rectangle<int> GroupCard::fxPillArea (juce::Rectangle<int> rb)
{
    // même découpe que paint() : ×  22, niveau 52, marge 4, puis FX (33) et ST / MONO (35)
    return rb.withTrimmedRight (22 + 52 + 4).removeFromRight (33);
}

juce::Rectangle<int> GroupCard::monoPillArea (juce::Rectangle<int> rb)
{
    return rb.withTrimmedRight (22 + 52 + 4 + 33).removeFromRight (35);
}

void GroupCard::setRowMono (const Row& row, bool mono)
{
    for (auto& pt : row.points)
        core.matrix.setMono (pt.first, pt.second, mono);
}

void GroupCard::setRowDry (const Row& row, bool dry)
{
    for (auto& pt : row.points)
        if (row.rawInput)
            core.matrix.setFx (pt.first, pt.second, ! dry);
        else
            core.matrix.setDry (pt.first, pt.second, dry);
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
    if (row.canDry)
    {
        m.addItem (101, row.rawInput ? fr ("Avec les effets de la voie (avant fader)") : fr ("Avec les effets de la source"), true, ! row.dry);
        m.addItem (102, row.rawInput ? fr ("Son brut de l'entrée") : fr ("Sans les effets de la source"), true, row.dry);
        m.addSeparator();
    }
    if (row.canMono)
    {
        m.addItem (103, fr ("Stéréo (gauche et droite séparées)"), true, ! row.mono);
        m.addItem (104, fr ("Mono (gauche et droite mélangées)"), true, row.mono);
        m.addSeparator();
    }
    m.addItem (100, fr ("Retirer"));
    auto setGain = row.setGain;
    auto remove = row.remove;
    m.showMenuAsync (juce::PopupMenu::Options(), [this, setGain, remove, presets, rowCopy = row] (int r)
    {
        if (r >= 1 && r <= 9 && setGain) setGain (juce::Decibels::decibelsToGain (presets[r - 1]));
        if (r == 100 && remove) remove();
        if (r == 101 || r == 102) setRowDry (rowCopy, r == 102);
        if (r == 103 || r == 104) setRowMono (rowCopy, r == 104);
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

    // 1. APPLIS WINDOWS (masqué si le module Applis Windows est désactivé)
    juce::StringArray appNames;
    const auto outDevices = core.listOutputDevices();
    if (Modules::isEnabled (Modules::windowsApps))
    {
        for (auto& ses : AppRouting::listSessions())
            if (! ses.isSystemSounds) appNames.addIfNotAlreadyThere (ses.name, true);
        for (auto& app : AppCapture::listAudioApps())
            appNames.addIfNotAlreadyThere (app.name, true);
        appNames.sortNatural();
        juce::StringArray openApps;
        for (auto& w : AppRouting::listWindowApps())
            if (! appNames.contains (w.name, true))
                openApps.addIfNotAlreadyThere (w.name, true);
        openApps.sortNatural();
        const int numPlaying = appNames.size();
        appNames.addArray (openApps);

        m.addSectionHeader (fr ("APPLIS WINDOWS"));
        if (numPlaying == 0)
            m.addItem (-1, fr ("Aucune appli ne joue de son actuellement"), false);
        else if (numPlaying <= 6)
            for (int i = 0; i < numPlaying; ++i)
                m.addItem (4000 + i, appNames[i]);
        else
        {
            juce::PopupMenu playingMenu;
            for (int i = 0; i < numPlaying; ++i)
                playingMenu.addItem (4000 + i, appNames[i]);
            m.addSubMenu (fr ("Applis actives (") + juce::String (numPlaying) + ")", playingMenu);
        }

        if (! openApps.isEmpty())
        {
            juce::PopupMenu others;
            for (int i = numPlaying; i < appNames.size(); ++i)
                others.addItem (4000 + i, appNames[i]);
            m.addSubMenu (fr ("Autres applis ouvertes (") + juce::String (openApps.size()) + ")", others);
        }
        m.addItem (7600, fr ("Sons système de Windows (notifications, alertes)"));
        m.addItem (7500, fr ("Tout le son du PC (sauf Diligence)"), AppCapture::isSupported());

        {
            juce::PopupMenu defMenu;
            const int cur = core.defaultAppsVb();
            if (Modules::isEnabled (Modules::vbMatrix))
            {
                for (int v = 0; v < AppCore::numVb && core.isVbFixed(); ++v)
                    defMenu.addItem (7800 + v, fr ("par ") + core.vbInLabel (v), core.getExtOutDevice (v).isNotEmpty(), v == cur);
                defMenu.addSeparator();
            }
            for (int i = 0; i < outDevices.size() && i < 50; ++i)
            {
                const auto& d = outDevices[i];
                if (d.containsIgnoreCase ("VBMatrix"))
                    continue;
                const bool virt = AppCore::isVirtualDevice (d);
                defMenu.addItem (7850 + i, fr ("par ") + AppCore::shortName (d)
                                           + (virt ? fr ("   (sans VB-Matrix)") : fr ("   (s'entend aussi directement sur cette sortie)")),
                                 true, d == core.getDefaultAppsDevice());
            }
            m.addSubMenu (AppCore::defaultAppsLabel() + fr (" (sortie par défaut)"), defMenu, AppCapture::isSupported());
        }
        {
            juce::PopupMenu listenMenu;
            for (int i = 0; i < outDevices.size(); ++i)
                listenMenu.addItem (7900 + i, AppCore::shortName (outDevices[i]));
            m.addSubMenu (fr ("Écouter une sortie Windows (loopback)"), listenMenu, AppCapture::isSupported() && ! outDevices.isEmpty());
        }
    }

    // 2. CONSOLE & INTERFACE AUDIO
    juce::PopupMenu voices, raw;
    for (int ch = 0; ch < e.getNumChannels(); ++ch)
    {
        const int s = e.sourceForStrip (ch);
        voices.addItem (1000 + ch, e.getChannelName (ch), true, core.matrix.isConnected (s, destL()));
        raw.addItem (2000 + ch, "IN " + juce::String (ch + 1) + "  (" + e.getChannelName (ch) + ")", true,
                     core.matrix.isConnected (e.sourceForInput (ch), destL()));
    }
    m.addSectionHeader (fr ("CONSOLE & INTERFACE AUDIO"));
    m.addSubMenu (fr ("Voies de la console (avec EQ, comp, fader)"), voices);
    m.addSubMenu (fr ("Entrées brutes de l'interface (sans traitement)"), raw);
    m.addItem (7000, fr ("Le MASTER (mix de la console)"), true, core.matrix.isConnected (e.sourceForMaster (0), destL()));

    // 3. PÉRIPHÉRIQUES & MICROS WINDOWS
    const auto inputs = core.listInputDevices();
    juce::StringArray virtualIns, otherIns;
    for (auto& d : inputs)
        (AppCore::isVirtualDevice (d) ? virtualIns : otherIns).add (d);

    m.addSectionHeader (fr ("PÉRIPHÉRIQUES & MICROS WINDOWS"));
    juce::PopupMenu configuredIns;
    int configuredCount = 0;
    for (int a = 0; a < AudioEngine::numExtIns; ++a)
        if (core.getExtInKind (a) != AppCore::ExtInKind::None)
        {
            configuredIns.addItem (3000 + a, e.getExtInName (a), true, core.matrix.isConnected (e.sourceForExtIn (a, 0), destL()));
            ++configuredCount;
        }
    if (configuredCount > 0)
        m.addSubMenu (fr ("Entrées déjà actives dans Diligence (") + juce::String (configuredCount) + ")", configuredIns);

    juce::PopupMenu virtMenu, devMenu;
    for (int i = 0; i < otherIns.size(); ++i)
        devMenu.addItem (6000 + i, AppCore::shortName (otherIns[i]));
    for (int i = 0; i < virtualIns.size(); ++i)
        virtMenu.addItem (5000 + i, AppCore::shortName (virtualIns[i]));
    m.addSubMenu (fr ("Micros & entrées matérielles (") + juce::String (otherIns.size()) + ")", devMenu, ! otherIns.isEmpty());
    if (Modules::isEnabled (Modules::vbMatrix) || ! virtualIns.isEmpty())
        m.addSubMenu (fr ("Micros virtuels : VB-Matrix Out, VB-Cable… (") + juce::String (virtualIns.size()) + ")", virtMenu, ! virtualIns.isEmpty());

    // 4. ABLETON / DAW (masqué si le module DAW est désactivé)
    if (Modules::isEnabled (Modules::daw))
    {
        m.addSectionHeader (fr ("ABLETON / DAW"));
        {
            juce::PopupMenu dawMenu;
            const auto dawIns = DawBridge::listDevices (true);
            for (int i = 0; i < dawIns.size(); ++i)
                dawMenu.addItem (8200 + i, dawIns[i] + fr ("   (sortie Ableton Out ") + juce::String (i * 2 + 1) + "-" + juce::String (i * 2 + 2) + ")");
            m.addSubMenu (fr ("Direct (« Diligence ASIO »)"), dawMenu);
        }
        if (core.isVbFixed() && Modules::isEnabled (Modules::vbMatrix))
        {
            juce::PopupMenu vasio;
            static const char* const vasioList[] = { "VASIO8", "VASIO32", "VASIO64A", "VASIO128" };
            for (int k = 0; k < 4; ++k)
            {
                const auto* sl = core.getMatrixModel().findSlot (vasioList[k]);
                if (sl != nullptr && ! sl->online)
                    continue;
                juce::PopupMenu perOut;
                for (int v = 0; v < AppCore::numVb; ++v)
                    if (const auto* vs = core.getMatrixModel().findSlot ("VAIO" + juce::String (v + 1)); vs == nullptr || vs->online)
                        perOut.addItem (8100 + k * 16 + v, core.vbOutLabel (v));
                if (perOut.getNumItems() > 0)
                    vasio.addSubMenu (juce::String (vasioList[k]) + fr (" → via…"), perOut);
            }
            if (vasio.getNumItems() > 0)
                m.addSubMenu (fr ("Via VB-Matrix VASIO"), vasio);
        }
    }

    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&addSource),
                     [this, appNames, virtualIns, otherIns, outDevices] (int r)
    {
        auto& en = core.engine;
        auto captureNew = [this] (AppCore::ExtInKind kind, const juce::String& target)
        {
            for (int a = 0; a < AudioEngine::numExtIns; ++a)   // déjà capté : on réutilise
                if (core.getExtInKind (a) == kind && core.getExtInTarget (a) == target)
                    return a;
            const int slot = core.firstFreeExtIn();
            if (slot < 0)
            {
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, fr ("Ajouter une source"),
                                                        fr ("Les 8 entrées « applis et périphériques » sont prises. Libérez-en une dans la vue Grille."));
                return -1;
            }
            core.setExtIn (slot, kind, target);
            return slot;
        };

        // Envoie une appli (ou les sons système) dans un haut-parleur virtuel libre (VBMatrix In n) et capte
        // le micro correspondant (VBMatrix Out n) dans ce groupe. Renvoie 1 = fait, 0 = rien de libre,
        // -1 = branché mais Windows a refusé de changer la sortie de l'appli (speaker = le haut-parleur choisi).
        // « Libre » = rien ne l'utilise vraiment : une entrée / sortie ouverte mais reliée à aucun groupe compte comme libre.
        auto routeAppViaVirtual = [this, captureNew] (const juce::String& appName, juce::String& speaker) -> int
        {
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
                       || core.appUsingOutput (out, appName).isNotEmpty();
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
            const auto already = core.getAppOutput (appName);   // déjà réglée : on garde la même
            juce::String mic;
            speaker.clear();
            for (auto& out : core.listOutputDevices())
            {
                const auto micName = AppCore::micForVirtualOutput (out);
                if (micName.isEmpty() || (out != already && speakerBusy (out)))
                    continue;
                for (auto& in : ins)
                    if (AppCore::shortName (in).equalsIgnoreCase (micName) && (out == already || ! micBusy (in)))
                        if (speaker != already || speaker.isEmpty()) { speaker = out; mic = in; }   // le dernier libre
            }
            if (mic.isEmpty())
                return 0;

            if (core.isVbFixed())   // In n doit bien ressortir par Out n dans VB-Matrix
                if (const int v = core.extOutSlotFor (speaker); juce::isPositiveAndBelow (v, AppCore::numVb))
                    core.setVbPatched (v, v, true);

            if (const int a = captureNew (AppCore::ExtInKind::Device, mic); a >= 0)
            {
                core.matrix.setGain (core.engine.sourceForExtIn (a, 0), destL(), 1.0f);
                core.matrix.setGain (core.engine.sourceForExtIn (a, 1), destR(), 1.0f);
                // le micro prend le nom de l'appli (VBMatrix fixe) pour qu'on la reconnaisse dans le groupe
                if (core.isVbFixed())
                    if (const int v = core.extOutSlotFor (speaker); juce::isPositiveAndBelow (v, AppCore::numVb) && core.getVbOutName (v).isEmpty())
                        core.setVbOutName (v, appName);
                refresh();
            }
            if (AppRouting::isSupported() && core.setAppOutput (appName, speaker).isEmpty())
                return 1;
            return -1;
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
        else if (r >= 4000 && r < 5000 && juce::isPositiveAndBelow (r - 4000, appNames.size()))
        {
            const auto name = appNames[r - 4000];
            // capture directe de l'appli (process loopback) : ne dépend ni de VB-Matrix ni de son horloge, et ne
            // consomme aucun VBMatrix (donc aucune boucle avec les VBMatrix In utilisés comme sorties de groupe)
            if (! AppCapture::isSupported() || core.firstFreeExtIn() < 0)
            {
                // repli : l'appli joue dans un VBMatrix In libre (réglé par Diligence) et arrive ici par le VBMatrix Out lié
                juce::String speaker;
                const int res = routeAppViaVirtual (name, speaker);
                if (res == 0)
                    juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, fr ("Ajouter une appli"),
                        fr ("Plus de VBMatrix libre pour « ") + name + fr (" » : les 8 sont déjà utilisés par des groupes ou d'autres applis."));
                else if (res < 0)
                    juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, fr ("Ajouter une appli"),
                        fr ("Windows a refusé de changer la sortie de « ") + name + fr (" ». Dans Son > Mélangeur de volume, mets-la sur « ")
                        + AppCore::shortName (speaker) + fr (" »."));
            }
            else if (const int a = captureNew (AppCore::ExtInKind::App, name); a >= 0)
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
        else if (r >= 8200 && r < 8200 + 8)
        {
            const auto dawIns = DawBridge::listDevices (true);
            if (juce::isPositiveAndBelow (r - 8200, dawIns.size()))
                if (const int a = captureNew (AppCore::ExtInKind::Device, dawIns[r - 8200]); a >= 0)
                    connectSource (en.sourceForExtIn (a, 0), en.sourceForExtIn (a, 1));
        }
        else if (r >= 8100 && r < 8100 + 64)
        {
            static const char* const vasioSlots[] = { "VASIO8", "VASIO32", "VASIO64A", "VASIO128" };
            const int v = (r - 8100) % 16, k = (r - 8100) / 16;
            if (v < AppCore::numVb && k < 4)
            {
                core.setMatrixSlotOnline (vasioSlots[k], true);
                core.setMatrixSlotOnline ("VAIO" + juce::String (v + 1), true);
                core.setMatrixPoints (vasioSlots[k], 1, "VAIO" + juce::String (v + 1), 1, 2, true);
                connectSource (en.sourceForExtIn (v, 0), en.sourceForExtIn (v, 1));
            }
        }
        else if (r >= 7800 && r < 7800 + AppCore::numVb)
        {
            const int a = core.routeDefaultAppsVia (r - 7800);
            if (a < 0)
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, AppCore::defaultAppsLabel(),
                    fr ("Plus d'entrée libre pour écouter la sortie par défaut. Libère une entrée dans la vue Grille."));
            else
                connectSource (en.sourceForExtIn (a, 0), en.sourceForExtIn (a, 1));
        }
        else if (r >= 7850 && r < 7900 && juce::isPositiveAndBelow (r - 7850, outDevices.size()))
        {
            const int a = core.routeDefaultAppsTo (outDevices[r - 7850]);
            if (a < 0)
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, AppCore::defaultAppsLabel(),
                    fr ("Plus d'entrée libre pour écouter la sortie par défaut. Libère une entrée dans la vue Grille."));
            else
                connectSource (en.sourceForExtIn (a, 0), en.sourceForExtIn (a, 1));
        }
        else if (r >= 7900 && r < 8000 && juce::isPositiveAndBelow (r - 7900, outDevices.size()))
        {
            if (const int a = captureNew (AppCore::ExtInKind::Loopback, outDevices[r - 7900]); a >= 0)
            {
                connectSource (en.sourceForExtIn (a, 0), en.sourceForExtIn (a, 1));
                core.migrateVaioLoopbacks();   // un VBMatrix In s'écoute par son VBMatrix Out (via VB-Matrix)
                refresh();
            }
        }
        else if (r == 7500)
        {
            if (const int a = captureNew (AppCore::ExtInKind::App, AppCore::systemSoundTarget()); a >= 0)
                connectSource (en.sourceForExtIn (a, 0), en.sourceForExtIn (a, 1));
        }
        else if (r == 7600)
        {
            const auto sysName = AppRouting::systemSoundsName();
            juce::String speaker;
            const int res = routeAppViaVirtual (sysName, speaker);
            if (res == 1)
                return;
            if (res == 0)
            {
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, fr ("Sons système de Windows"),
                    fr ("Aucun haut-parleur virtuel libre : tous les VBMatrix In (ou CABLE Input) sont déjà utilisés par un groupe ou une appli.\n\n"
                        "Libère-en un, ou choisis la sortie des sons système dans MATRICE → GRILLE (bandeau APPLIS WINDOWS)."));
                return;
            }
            // Windows a refusé le réglage automatique : l'utilisateur le fait une fois à la main
            const auto spk = AppCore::shortName (speaker);
            auto* w = new juce::AlertWindow (fr ("Sons système de Windows"),
                fr ("Windows a refusé le réglage automatique. Dernière étape, une seule fois :\n\n"
                    "1. Clique « Ouvrir les réglages Windows » (Son).\n"
                    "2. Dans « Sortie », choisis « ") + spk + fr (" » comme périphérique par défaut.\n\n"
                    "Windows ne permet pas d'envoyer les sons système ailleurs que sur la sortie par défaut. "
                    "Les applis que tu n'as mises dans aucun groupe arriveront aussi ici.")
                + (spk.startsWithIgnoreCase ("VBMatrix") ? fr ("\n\nVB-Matrix doit être lancé pour que ce haut-parleur virtuel laisse passer le son.") : juce::String()),
                juce::MessageBoxIconType::InfoIcon);
            w->addButton (fr ("Ouvrir les réglages Windows"), 1);
            w->addButton ("OK", 0);
            w->enterModalState (true, juce::ModalCallbackFunction::create ([] (int choice)
            {
                if (choice == 1)
                    juce::Process::openDocument ("ms-settings:sound", {});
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

    m.addSectionHeader (fr ("SORTIES DE L'INTERFACE"));
    const int pairs = core.engine.getNumOutputs() / 2;
    for (int p = 0; p < pairs; ++p)
        m.addItem (1 + p, "Out " + juce::String (p * 2 + 1) + "-" + juce::String (p * 2 + 2), true, core.isSourceSentToOutputPair (l, r, p));
    if (pairs == 0)
        m.addItem (-1, fr ("Interface audio non connectée"), false);

    // autres groupes (groupe → groupe), sauf ceux qui créeraient une boucle
    auto& en = core.engine;
    auto busFeeds = [&en, this] (int a, int b)
    {
        return core.matrix.isConnected (en.sourceForBus (a, 0), en.destForBus (b, 0))
            || core.matrix.isConnected (en.sourceForBus (a, 1), en.destForBus (b, 1));
    };
    auto reaches = [&] (int from, int to)   // `from` alimente-t-il `to`, directement ou par d'autres groupes ?
    {
        std::array<bool, (size_t) AudioEngine::numBuses> seen {};
        juce::Array<int> stack { from };
        while (! stack.isEmpty())
        {
            const int x = stack.removeAndReturn (stack.size() - 1);
            if (x == to) return true;
            if (seen[(size_t) x]) continue;
            seen[(size_t) x] = true;
            for (int y = 0; y < AudioEngine::numBuses; ++y)
                if (y != x && busFeeds (x, y)) stack.add (y);
        }
        return false;
    };
    if (bus >= 0)
    {
        juce::PopupMenu grpMenu;
        int listed = 0;
        for (int b = 0; b < AudioEngine::numBuses; ++b)
        {
            if (b == bus) continue;
            if (core.isBusHidden (b) && ! core.isBusUsed (b)) continue;
            const bool loop = reaches (b, bus);
            grpMenu.addItem (500 + b, en.getBusName (b) + (loop ? fr ("   (impossible : il envoie déjà vers ce groupe)") : juce::String()),
                             ! loop, busFeeds (bus, b));
            ++listed;
        }
        m.addSectionHeader (fr ("AUTRES GROUPES"));
        if (listed == 0)
            m.addItem (-1, fr ("Aucun autre groupe actif"), false);
        else if (listed <= 6)
        {
            for (int b = 0; b < AudioEngine::numBuses; ++b)
            {
                if (b == bus) continue;
                if (core.isBusHidden (b) && ! core.isBusUsed (b)) continue;
                const bool loop = reaches (b, bus);
                m.addItem (500 + b, en.getBusName (b) + (loop ? fr ("   (impossible : il envoie déjà vers ce groupe)") : juce::String()),
                           ! loop, busFeeds (bus, b));
            }
        }
        else
            m.addSubMenu (fr ("Envoyer vers un autre groupe (") + juce::String (listed) + ")", grpMenu);
    }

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

    m.addSectionHeader (fr ("CASQUES & SORTIES WINDOWS"));
    if (others.isEmpty())
        m.addItem (-1, fr ("Aucun autre périphérique de sortie"), false);
    else if (others.size() <= 6)
        for (int i = 0; i < others.size(); ++i)
            m.addItem (300 + i, AppCore::shortName (others[i]), true, core.isSourceSentToDevice (l, r, others[i]));
    else
    {
        juce::PopupMenu winOutMenu;
        for (int i = 0; i < others.size(); ++i)
            winOutMenu.addItem (300 + i, AppCore::shortName (others[i]), true, core.isSourceSentToDevice (l, r, others[i]));
        m.addSubMenu (fr ("Périphériques de sortie Windows (") + juce::String (others.size()) + ")", winOutMenu);
    }

    const bool showVb = fixed && Modules::isEnabled (Modules::vbMatrix);
    if (showVb || ! virtuals.isEmpty())
        m.addSectionHeader (fr ("MICROS & SORTIES VIRTUELLES (Discord, OBS, jeux…)"));
    if (showVb)
    {
        auto listensToVbOut = [&] (int o)
        {
            return core.matrix.isConnected (en.sourceForExtIn (o, 0), destL()) || core.matrix.isConnected (en.sourceForExtIn (o, 1), destR())
                || core.matrix.isConnected (en.sourceForExtIn (o, 0), destR()) || core.matrix.isConnected (en.sourceForExtIn (o, 1), destL());
        };
        auto inLoops = [&] (int v)
        {
            for (int a = 0; a < AudioEngine::numExtIns; ++a)
                if (core.getExtInKind (a) == AppCore::ExtInKind::Loopback && core.getExtInTarget (a) == vbIns[v]
                    && (core.matrix.isConnected (en.sourceForExtIn (a, 0), destL()) || core.matrix.isConnected (en.sourceForExtIn (a, 1), destR())))
                    return true;
            for (int o = 0; o < AppCore::numVb; ++o)
                if (core.isVbPatched (v, o) && listensToVbOut (o)) return true;
            return false;
        };

        juce::PopupMenu vbOutMenu, vbInMenu;
        for (int o = 0; o < AppCore::numVb; ++o)
        {
            const bool on = core.isSourceSentToDevice (l, r, vbIns[o]) && core.isVbPatched (o, o);
            const bool loop = listensToVbOut (o) && ! on;
            vbOutMenu.addItem (200 + o, core.vbOutLabel (o) + (loop ? fr ("   (impossible : boucle, ce groupe l'écoute déjà)")
                                                                    : fr ("   (par In ") + juce::String (o + 1) + ")"),
                               vbIns[o].isNotEmpty() && ! loop, on);
        }
        for (int v = 0; v < AppCore::numVb; ++v)
        {
            juce::StringArray to;
            for (int o = 0; o < AppCore::numVb; ++o)
                if (core.isVbPatched (v, o)) to.add ("Out " + juce::String (o + 1));
            const bool loop = inLoops (v) && ! core.isSourceSentToDevice (l, r, vbIns[v]);
            vbInMenu.addItem (100 + v, core.vbInLabel (v) + (loop ? fr ("   (impossible : boucle, ce groupe écoute déjà ce VBMatrix)")
                                                                  : to.isEmpty() ? fr ("   (relié à rien)") : fr ("   → ") + to.joinIntoString (", ")),
                              vbIns[v].isNotEmpty() && ! loop, core.isSourceSentToDevice (l, r, vbIns[v]));
        }
        m.addSubMenu (fr ("VBMatrix Out — micros virtuels (Discord, OBS, jeux)"), vbOutMenu);
        m.addSubMenu (fr ("VBMatrix In — haut-parleurs virtuels (grille VB-Matrix)"), vbInMenu);
    }

    if (! virtuals.isEmpty() || ! fixed)
    {
        if (virtuals.isEmpty())
            m.addItem (-1, fr ("Aucun périphérique virtuel installé (VB-Matrix, VB-Cable…)"), false);
        else if (virtuals.size() <= 4)
            for (int i = 0; i < virtuals.size(); ++i)
            {
                const auto mic = AppCore::micForVirtualOutput (virtuals[i]);
                m.addItem (400 + i, AppCore::shortName (virtuals[i]) + (mic.isNotEmpty() ? fr ("   → micro « ") + mic + fr (" »") : juce::String()),
                           true, core.isSourceSentToDevice (l, r, virtuals[i]));
            }
        else
        {
            juce::PopupMenu virtMenu;
            for (int i = 0; i < virtuals.size(); ++i)
            {
                const auto mic = AppCore::micForVirtualOutput (virtuals[i]);
                virtMenu.addItem (400 + i, AppCore::shortName (virtuals[i]) + (mic.isNotEmpty() ? fr ("   → micro « ") + mic + fr (" »") : juce::String()),
                                  true, core.isSourceSentToDevice (l, r, virtuals[i]));
            }
            m.addSubMenu (fr ("Autres périphériques virtuels (") + juce::String (virtuals.size()) + ")", virtMenu);
        }
    }

    if (bus >= 0 && bus < (int) busshare::maxBuses && Modules::isEnabled (Modules::obs))
    {
        m.addSectionHeader (fr ("OBS STUDIO (plugin Diligence)"));
        m.addItem (700,
                   fr ("OBS Studio  —  piste ") + juce::String (bus + 1) + " (« " + core.engine.getBusName (bus) + " »)"
                       + (core.isObsShareActive() ? juce::String() : fr ("  [pont inactif]")),
                   true, core.engine.isBusSentToObs (bus));
    }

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
        else if (res >= 400 && res < 500 && juce::isPositiveAndBelow (res - 400, virtuals.size()))
            toggle (virtuals[res - 400]);
        else if (res >= 500 && res < 500 + AudioEngine::numBuses && bus >= 0)
        {
            auto& e = core.engine;
            const int to = res - 500;
            const bool on = ! (core.matrix.isConnected (e.sourceForBus (bus, 0), e.destForBus (to, 0)));
            core.matrix.setGain (e.sourceForBus (bus, 0), e.destForBus (to, 0), on ? 1.0f : 0.0f);
            core.matrix.setGain (e.sourceForBus (bus, 1), e.destForBus (to, 1), on ? 1.0f : 0.0f);
        }
        else if (res == 700 && bus >= 0)
        {
            core.engine.setBusSendToObs (bus, ! core.engine.isBusSentToObs (bus));
        }
        if (err.isNotEmpty())
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, fr ("Ajouter une destination"), err);
        refresh();
    });
}

void GroupCard::updateMeters()
{
    const bool isMuted = bus >= 0 ? core.engine.getBusMute (bus).isOn() : core.engine.masterMute.isOn();
    meterL.setMuted (isMuted);
    meterR.setMuted (isMuted);

    float pkL = 0.0f, pkR = 0.0f;
    if (bus >= 0)
    {
        pkL = core.engine.getBusPeak (bus, 0);
        pkR = core.engine.getBusPeak (bus, 1);
        fxSlots->refresh();
    }
    else
    {
        pkL = core.engine.getMasterPeak (0);
        pkR = core.engine.getMasterPeak (1);
    }

    meterL.pushPeak (pkL);
    meterR.pushPeak (pkR);

    const float prev = livePeak;
    livePeak = juce::jmax (juce::jmax (pkL, pkR), livePeak * 0.85f);
    if ((prev > 0.002f) != (livePeak > 0.002f))
        repaint();
}

//==============================================================================
FlowView::FlowView (AppCore& c) : core (c)
{
    cards.add (new GroupCard (core, -1));
    for (int b = 0; b < AudioEngine::numBuses; ++b)
        cards.add (new GroupCard (core, b));
    for (auto* card : cards)
    {
        card->onLayoutChanged = [this] { layout(); };
        card->onDeleteRequested = [this] (int busIdx)
        {
            auto performDelete = [this, busIdx]
            {
                core.deleteBus (busIdx);
                revealed[(size_t) busIdx] = false;
                refresh();
                layout();
                repaint();
            };

            if (! core.isBusUsed (busIdx))
            {
                performDelete();
                return;
            }

            auto* w = new juce::AlertWindow (fr ("Supprimer le groupe"),
                fr ("Supprimer le groupe « ") + core.engine.getBusName (busIdx)
                + fr (" » ?\n\nTous ses branchements (entrées / sorties) et ses effets seront retirés."),
                juce::MessageBoxIconType::WarningIcon);
            w->addButton (fr ("Supprimer"), 1);
            w->addButton (fr ("Annuler"), 0);
            w->enterModalState (true, juce::ModalCallbackFunction::create ([performDelete] (int choice)
            {
                if (choice == 1)
                    performDelete();
            }), true);
        };
        addChildComponent (card);
    }

    newGroup.setColour (juce::TextButton::buttonColourId, Colours::accent);
    newGroup.setTooltip (fr ("Créer un nouveau groupe (Discord, Stream, Casque, Jeu, Musique…)"));
    newGroup.onClick = [this]
    {
        GroupCard* created = nullptr;
        for (auto* card : cards)
            if (card->getBus() >= 0 && ! card->isUsed() && ! revealed[(size_t) card->getBus()])
            {
                const int b = card->getBus();
                revealed[(size_t) b] = true;
                core.setBusHidden (b, false);
                created = card;
                break;
            }
        layout();
        if (created != nullptr)
        {
            if (auto* vp = findParentComponentOfClass<juce::Viewport>())
                vp->setViewPosition (juce::jmax (0, created->getRight() - vp->getWidth() + 24), vp->getViewPositionY());
        }
    };
    addAndMakeVisible (newGroup);

    toggleAllCollapse.setTooltip (fr ("Réduire tous les groupes en tranches compactes ou tout déplier"));
    toggleAllCollapse.onClick = [this]
    {
        bool anyExpanded = false;
        for (auto* card : cards)
            if (card->isVisible() && ! card->isCollapsed())
                anyExpanded = true;
        for (auto* card : cards)
            if (card->isVisible())
                card->setCollapsed (anyExpanded);
        layout();
    };
    addAndMakeVisible (toggleAllCollapse);

    toggleDiagram.setClickingTogglesState (true);
    toggleDiagram.setToggleState (showDiagram, juce::dontSendNotification);
    toggleDiagram.setColour (juce::TextButton::buttonOnColourId, Colours::bus);
    toggleDiagram.setTooltip (fr ("Afficher ou masquer le schéma visuel des câbles (Sources → Groupes → Sorties)"));
    toggleDiagram.onClick = [this]
    {
        showDiagram = toggleDiagram.getToggleState();
        layout();
        repaint();
    };
    addAndMakeVisible (toggleDiagram);

    layout();
}

void FlowView::refresh()
{
    bool changed = false;
    for (auto* card : cards)
        changed = card->refresh() || changed;
    if (changed)
    {
        layout();
        repaint();
    }
}

void FlowView::updateMeters()
{
    for (auto* card : cards)
        if (card->isVisible())
            card->updateMeters();
    if (showDiagram && ! diagramBounds.isEmpty())
        repaint (diagramBounds);
}

void FlowView::layout()
{
    constexpr int toolbarH = 38;
    const int diagramH = showDiagram ? 156 : 0;
    const int cardsTop = 10 + toolbarH + (showDiagram ? diagramH + 10 : 0);

    int x = 12, maxH = 0, visibleBuses = 0;
    bool anyHidden = false, anyExpanded = false;
    for (auto* card : cards)
    {
        const bool show = card->getBus() < 0 || card->isUsed() || revealed[(size_t) card->getBus()];
        card->setVisible (show);
        if (card->getBus() >= 0 && show) ++visibleBuses;
        anyHidden = anyHidden || ! show;
        if (show)
        {
            anyExpanded = anyExpanded || ! card->isCollapsed();
            maxH = juce::jmax (maxH, card->isCollapsed() ? 260 : card->getIdealHeight());
        }
    }

    newGroup.setButtonText (fr ("+  Nouveau groupe (") + juce::String (visibleBuses) + ")");
    newGroup.setEnabled (anyHidden);
    toggleAllCollapse.setButtonText (anyExpanded ? fr ("Tout réduire") : fr ("Tout déplier"));

    auto bar = juce::Rectangle<int> (12, 10, 680, 30);
    newGroup.setBounds (bar.removeFromLeft (214));
    bar.removeFromLeft (10);
    toggleAllCollapse.setBounds (bar.removeFromLeft (134));
    bar.removeFromLeft (10);
    toggleDiagram.setBounds (bar.removeFromLeft (156));

    const int h = juce::jmax (maxH, minHeight - cardsTop - 16);
    for (auto* card : cards)
        if (card->isVisible())
        {
            const int cw = card->getCardWidth();
            card->setBounds (x, cardsTop, cw, h);
            x += cw + 12;
        }

    const int totalW = juce::jmax (x + 12, 760);
    diagramBounds = showDiagram ? juce::Rectangle<int> (12, 10 + toolbarH, juce::jmin (totalW - 24, 1240), diagramH)
                                : juce::Rectangle<int>();
    setSize (totalW, cardsTop + h + 16);
}

void FlowView::resized() {}

void FlowView::paintCableDiagram (juce::Graphics& g, juce::Rectangle<int> area)
{
    g.setColour (Colours::panel);
    g.fillRoundedRectangle (area.toFloat(), 7.0f);
    g.setColour (Colours::border);
    g.drawRoundedRectangle (area.toFloat().reduced (0.5f), 7.0f, 1.0f);

    auto inner = area.reduced (12, 8);
    auto hdr = inner.removeFromTop (18);
    const int colW = juce::jmin (220, (inner.getWidth() - 160) / 3);
    const int leftX = inner.getX();
    const int midX  = inner.getCentreX() - colW / 2;
    const int rightX = inner.getRight() - colW;

    g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
    g.setColour (Colours::textDim);
    g.drawText ("SOURCES ACTIVES", leftX, hdr.getY(), colW, hdr.getHeight(), juce::Justification::centredLeft);
    g.drawText ("GROUPES / BUS",   midX,  hdr.getY(), colW, hdr.getHeight(), juce::Justification::centred);
    g.drawText ("SORTIES / OBS / WINDOWS", rightX, hdr.getY(), colW, hdr.getHeight(), juce::Justification::centredRight);

    auto& e = core.engine;
    auto& m = core.matrix;

    struct Node { int id; juce::String label; juce::Colour colour; bool muted = false; bool hot = false; juce::Rectangle<float> box; };
    std::vector<Node> srcNodes, busNodes, dstNodes;
    std::vector<std::pair<int, int>> srcToBus, busToDst, busToBus;

    auto findOrAdd = [] (std::vector<Node>& list, int id, const juce::String& label, juce::Colour col) -> int
    {
        for (int i = 0; i < (int) list.size(); ++i)
            if (list[(size_t) i].id == id)
                return i;
        list.push_back ({ id, label, col, false, false, {} });
        return (int) list.size() - 1;
    };

    // Collect active groups (Master + active buses)
    for (auto* card : cards)
    {
        if (! card->isVisible())
            continue;
        const int b = card->getBus();
        const bool isMuted = b >= 0 ? e.getBusMute (b).isOn() : e.masterMute.isOn();
        const float pk = b >= 0 ? juce::jmax (e.getBusPeak (b, 0), e.getBusPeak (b, 1))
                                : juce::jmax (e.getMasterPeak (0), e.getMasterPeak (1));
        const juce::String name = b >= 0 ? e.getBusName (b) : "MASTER";
        busNodes.push_back ({ b, name, b < 0 ? Colours::master : Colours::bus, isMuted, ! isMuted && pk > 0.002f, {} });
    }

    // Collect source -> bus and bus -> bus links
    for (int bi = 0; bi < (int) busNodes.size(); ++bi)
    {
        const int b = busNodes[(size_t) bi].id;
        if (b < 0)
            continue;
        const int dL = e.destForBus (b, 0), dR = e.destForBus (b, 1);

        // Master -> Bus
        if (m.isConnected (e.sourceForMaster (0), dL) || m.isConnected (e.sourceForMaster (1), dR))
        {
            const int si = findOrAdd (srcNodes, -1, "Master Console", Colours::master);
            srcToBus.push_back ({ si, bi });
        }
        // ExtIn -> Bus
        for (int a = 0; a < AudioEngine::numExtIns; ++a)
            if (m.isConnected (e.sourceForExtIn (a, 0), dL) || m.isConnected (e.sourceForExtIn (a, 1), dR))
            {
                const int si = findOrAdd (srcNodes, 100 + a, e.getExtInName (a), Colours::ext);
                srcToBus.push_back ({ si, bi });
            }
        // Channels (strips or raw inputs) -> Bus
        for (int ch = 0; ch < e.getNumChannels(); ++ch)
        {
            const bool stripOn = m.isConnected (e.sourceForStrip (ch), dL) || m.isConnected (e.sourceForStrip (ch), dR);
            const bool rawOn   = m.isConnected (e.sourceForInput (ch), dL) || m.isConnected (e.sourceForInput (ch), dR);
            if (stripOn || rawOn)
            {
                const int si = findOrAdd (srcNodes, 200 + ch, e.getChannelName (ch), Colours::mic);
                srcToBus.push_back ({ si, bi });
            }
        }
        // Bus -> Bus
        for (int bi2 = 0; bi2 < (int) busNodes.size(); ++bi2)
        {
            const int fromB = busNodes[(size_t) bi2].id;
            if (fromB >= 0 && fromB != b && (m.isConnected (e.sourceForBus (fromB, 0), dL) || m.isConnected (e.sourceForBus (fromB, 1), dR)))
                busToBus.push_back ({ bi2, bi });
        }
    }

    // Collect bus/master -> destinations
    for (int bi = 0; bi < (int) busNodes.size(); ++bi)
    {
        const int b = busNodes[(size_t) bi].id;
        const int sL = b < 0 ? e.sourceForMaster (0) : e.sourceForBus (b, 0);
        const int sR = b < 0 ? e.sourceForMaster (1) : e.sourceForBus (b, 1);

        for (int p = 0; p * 2 + 1 < e.getNumOutputs(); ++p)
            if (m.isConnected (sL, e.destForOutput (p * 2)) || m.isConnected (sR, e.destForOutput (p * 2 + 1)))
            {
                const auto label = e.getDestinationName (e.destForOutput (p * 2)) + " / " + e.getDestinationName (e.destForOutput (p * 2 + 1));
                const int di = findOrAdd (dstNodes, p, label, Colours::on);
                busToDst.push_back ({ bi, di });
            }
        for (int v = 0; v < AudioEngine::numExtOuts; ++v)
            if (m.isConnected (sL, e.destForExtOut (v, 0)) || m.isConnected (sR, e.destForExtOut (v, 1)))
            {
                const int di = findOrAdd (dstNodes, 100 + v, e.getExtOutName (v), Colours::ext);
                busToDst.push_back ({ bi, di });
            }
        if (b >= 0 && b < (int) busshare::maxBuses && e.isBusSentToObs (b) && Modules::isEnabled (Modules::obs))
        {
            const int di = findOrAdd (dstNodes, 999, "OBS Studio", Colours::accent);
            busToDst.push_back ({ bi, di });
        }
    }

    auto layoutColumn = [&] (std::vector<Node>& nodes, int xPos)
    {
        if (nodes.empty()) return;
        const int maxShow = juce::jmin ((int) nodes.size(), 10);
        const float slotH = (float) inner.getHeight() / (float) maxShow;
        const float boxH = juce::jmin (20.0f, juce::jmax (13.0f, slotH - 2.0f));
        for (int i = 0; i < maxShow; ++i)
        {
            const float cy = (float) inner.getY() + ((float) i + 0.5f) * slotH;
            nodes[(size_t) i].box = { (float) xPos, cy - boxH * 0.5f, (float) colW, boxH };
        }
    };
    layoutColumn (srcNodes, leftX);
    layoutColumn (busNodes, midX);
    layoutColumn (dstNodes, rightX);

    auto drawCable = [&] (juce::Point<float> p1, juce::Point<float> p2, juce::Colour col, bool hot, bool muted)
    {
        juce::Path path;
        const float dx = (p2.x - p1.x) * 0.45f;
        path.startNewSubPath (p1);
        path.cubicTo (p1.x + dx, p1.y, p2.x - dx, p2.y, p2.x, p2.y);
        g.setColour (muted ? Colours::mute.withAlpha (0.35f) : col.withAlpha (hot ? 0.92f : 0.42f));
        g.strokePath (path, juce::PathStrokeType (hot ? 2.4f : 1.5f));
    };

    for (auto [si, bi] : srcToBus)
        if (! srcNodes[(size_t) si].box.isEmpty() && ! busNodes[(size_t) bi].box.isEmpty())
            drawCable ({ srcNodes[(size_t) si].box.getRight(), srcNodes[(size_t) si].box.getCentreY() },
                       { busNodes[(size_t) bi].box.getX(),     busNodes[(size_t) bi].box.getCentreY() },
                       srcNodes[(size_t) si].colour, busNodes[(size_t) bi].hot, busNodes[(size_t) bi].muted);

    for (auto [bi, di] : busToDst)
        if (! busNodes[(size_t) bi].box.isEmpty() && ! dstNodes[(size_t) di].box.isEmpty())
            drawCable ({ busNodes[(size_t) bi].box.getRight(), busNodes[(size_t) bi].box.getCentreY() },
                       { dstNodes[(size_t) di].box.getX(),     dstNodes[(size_t) di].box.getCentreY() },
                       busNodes[(size_t) bi].colour, busNodes[(size_t) bi].hot, busNodes[(size_t) bi].muted);

    for (auto [b1, b2] : busToBus)
        if (! busNodes[(size_t) b1].box.isEmpty() && ! busNodes[(size_t) b2].box.isEmpty())
        {
            const auto p1 = juce::Point<float> (busNodes[(size_t) b1].box.getCentreX(), busNodes[(size_t) b1].box.getBottom());
            const auto p2 = juce::Point<float> (busNodes[(size_t) b2].box.getCentreX(), busNodes[(size_t) b2].box.getY());
            g.setColour (Colours::bus.withAlpha (0.75f));
            g.drawLine (p1.x, p1.y, p2.x, p2.y, 1.8f);
        }

    auto drawNodes = [&] (const std::vector<Node>& nodes)
    {
        for (auto& n : nodes)
        {
            if (n.box.isEmpty()) continue;
            g.setColour (Colours::panelLight);
            g.fillRoundedRectangle (n.box, 4.0f);
            g.setColour (n.muted ? Colours::mute : (n.hot ? Colours::on : n.colour.withAlpha (0.75f)));
            g.drawRoundedRectangle (n.box, 4.0f, n.hot ? 1.5f : 1.0f);
            g.fillRect (n.box.withWidth (3.5f));
            g.setColour (Colours::text);
            g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
            g.drawText (n.label, n.box.reduced (7.0f, 0.0f), juce::Justification::centredLeft, true);
        }
    };
    drawNodes (srcNodes);
    drawNodes (busNodes);
    drawNodes (dstNodes);
}

void FlowView::paint (juce::Graphics& g)
{
    g.fillAll (Colours::background);
    if (showDiagram && ! diagramBounds.isEmpty())
        paintCableDiagram (g, diagramBounds);
}

} // namespace diligence
