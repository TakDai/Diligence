#include "FxView.h"

namespace diligence
{

namespace
{
    void paintGraphBackground (juce::Graphics& g, juce::Rectangle<float> r)
    {
        g.setColour (Colours::lcdBack);
        g.fillRect (r);
        g.setColour (Colours::border);
        g.drawRect (r, 1.0f);
    }

    std::unique_ptr<ParamSlider> makeKnob (juce::Component& owner, AppCore& core, Parameter* p, bool bipolar = false)
    {
        auto s = std::make_unique<ParamSlider> (core.midi, juce::Slider::RotaryHorizontalVerticalDrag);
        s->setTextBoxStyle (juce::Slider::TextBoxRight, false, 62, 18);
        s->setParameter (p);
        if (bipolar)
            setBipolar (*s);
        owner.addAndMakeVisible (*s);
        return s;
    }

    void paintCaptions (juce::Graphics& g, const std::vector<std::pair<juce::Rectangle<int>, juce::String>>& captions)
    {
        for (auto& [r, text] : captions)
        {
            const bool title = text.startsWith ("#");
            g.setColour (title ? Colours::text : Colours::textDim);
            g.setFont (juce::FontOptions (title ? 12.0f : 9.5f, juce::Font::bold));
            g.drawText (title ? text.substring (1) : text, r, title ? juce::Justification::centredLeft : juce::Justification::bottomLeft);
        }
    }

    juce::String kindLabel (const FxUnit& u)
    {
        switch (u.getKind())
        {
            case FxUnit::Kind::Eq:      return "EQ";
            case FxUnit::Kind::Comp:    return "COMP";
            case FxUnit::Kind::Plugin:  return "VST3";
            case FxUnit::Kind::Missing: return "?";
        }
        return {};
    }
}

//==============================================================================
void EqCurve::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    paintGraphBackground (g, r);
    r = r.reduced (1.0f);

    const double sr = core.engine.getSampleRate() > 0 ? core.engine.getSampleRate() : 48000.0;
    constexpr double fMin = 20.0, fMax = 20000.0, dbRange = 15.0;

    auto xForFreq = [&] (double f) { return r.getX() + (float) (std::log (f / fMin) / std::log (fMax / fMin)) * r.getWidth(); };
    auto yForDb = [&] (double db) { return r.getCentreY() - (float) (db / dbRange) * r.getHeight() * 0.5f; };

    g.setFont (juce::FontOptions (9.0f));
    for (double f : { 100.0, 1000.0, 10000.0 })
    {
        g.setColour (Colours::raised);
        g.drawVerticalLine ((int) xForFreq (f), r.getY(), r.getBottom());
        g.setColour (Colours::textDim);
        g.drawText (f >= 1000.0 ? juce::String ((int) (f / 1000.0)) + "k" : juce::String ((int) f),
                    (int) xForFreq (f) + 2, (int) r.getBottom() - 11, 30, 10, juce::Justification::left);
    }
    for (double db : { -12.0, -6.0, 0.0, 6.0, 12.0 })
    {
        g.setColour (juce::exactlyEqual (db, 0.0) ? Colours::textDim.withAlpha (0.6f) : Colours::raised);
        g.drawHorizontalLine ((int) yForDb (db), r.getX(), r.getRight());
    }

    juce::Path path;
    for (int x = 0; x <= (int) r.getWidth(); x += 2)
    {
        const double f = fMin * std::pow (fMax / fMin, x / (double) r.getWidth());
        const float y = yForDb (juce::jlimit (-dbRange, dbRange, EqUnit::responseDb (params, f, sr)));
        if (x == 0) path.startNewSubPath (r.getX(), y);
        else        path.lineTo (r.getX() + (float) x, y);
    }
    g.setColour (params.eqOn->isOn() ? Colours::lcd : Colours::textDim);
    g.strokePath (path, juce::PathStrokeType (1.8f));
}

void CompCurve::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    paintGraphBackground (g, r);
    r = r.reduced (1.0f);

    const auto& p = params;
    const float thr = p.compThreshold->get(), ratio = juce::jmax (1.0f, p.compRatio->get()), gain = p.compGain->get();
    constexpr float range = 48.0f;   // de -48 dB à 0 dB
    auto toX = [&] (float db) { return r.getX() + (db + range) / range * r.getWidth(); };
    auto toY = [&] (float db) { return r.getBottom() - (juce::jlimit (-range, 0.0f, db) + range) / range * r.getHeight(); };

    g.setColour (Colours::raised);
    for (float db : { -36.0f, -24.0f, -12.0f })
    {
        g.drawVerticalLine ((int) toX (db), r.getY(), r.getBottom());
        g.drawHorizontalLine ((int) toY (db), r.getX(), r.getRight());
    }

    juce::Path path;
    for (int i = 0; i <= 48; ++i)
    {
        const float in = -range + (float) i;
        const float out = (in > thr ? thr + (in - thr) / ratio : in) + gain;
        if (i == 0) path.startNewSubPath (toX (in), toY (out));
        else        path.lineTo (toX (in), toY (out));
    }
    g.setColour (p.compOn->isOn() ? Colours::lcd : Colours::textDim);
    g.strokePath (path, juce::PathStrokeType (1.8f));
}

//==============================================================================
EqEditor::EqEditor (AppCore& c, const ChannelParams& p)
    : core (c), curve (c, p)
{
    lowGain  = makeKnob (*this, core, p.lowGain, true);   lowFreq  = makeKnob (*this, core, p.lowFreq);
    lmGain   = makeKnob (*this, core, p.lmGain, true);    lmFreq   = makeKnob (*this, core, p.lmFreq);   lmQ = makeKnob (*this, core, p.lmQ);
    hmGain   = makeKnob (*this, core, p.hmGain, true);    hmFreq   = makeKnob (*this, core, p.hmFreq);   hmQ = makeKnob (*this, core, p.hmQ);
    highGain = makeKnob (*this, core, p.highGain, true);  highFreq = makeKnob (*this, core, p.highFreq);
    addAndMakeVisible (curve);
    setSize (640, 250);
}

void EqEditor::paint (juce::Graphics& g) { paintCaptions (g, captions); }

void EqEditor::resized()
{
    captions.clear();
    auto a = getLocalBounds();
    curve.setBounds (a.removeFromTop (juce::jmin (110, a.getHeight() / 2)));
    a.removeFromTop (8);

    const int knobW = 28, cellW = juce::jlimit (90, 112, (a.getWidth() - 80) / 3 - 10);
    const int rowH = juce::jmin (34, a.getHeight() / 4);
    struct Band { const char* name; ParamSlider* gain; ParamSlider* freq; ParamSlider* q; };
    const Band bands[] = { { "HIGH", highGain.get(), highFreq.get(), nullptr },
                           { "HIGH MID", hmGain.get(), hmFreq.get(), hmQ.get() },
                           { "LOW MID", lmGain.get(), lmFreq.get(), lmQ.get() },
                           { "LOW", lowGain.get(), lowFreq.get(), nullptr } };
    for (auto& b : bands)
    {
        auto row = a.removeFromTop (rowH);
        captions.push_back ({ row.removeFromLeft (80), juce::String ("#") + b.name });
        auto place = [&] (ParamSlider* s, const char* cap)
        {
            auto cell = row.removeFromLeft (cellW);
            row.removeFromLeft (10);
            if (s == nullptr) return;
            s->setTextBoxStyle (juce::Slider::TextBoxRight, false, juce::jmin (70, cellW - knobW - 4), 18);
            s->setBounds (cell.withHeight (rowH - 2));
            captions.push_back ({ cell.withTrimmedLeft (knobW + 2).withHeight (rowH - 20), cap });
        };
        place (b.gain, "GAIN dB");
        place (b.freq, "FREQ Hz");
        place (b.q, "Q");
    }
}

//==============================================================================
CompEditor::CompEditor (AppCore& c, CompUnit& u)
    : core (c), unit (u), curve (u.getParams())
{
    const auto& p = u.getParams();
    threshold = makeKnob (*this, core, p.compThreshold);
    ratio     = makeKnob (*this, core, p.compRatio);
    makeup    = makeKnob (*this, core, p.compGain);
    attack    = makeKnob (*this, core, p.compAttack);
    release   = makeKnob (*this, core, p.compRelease);
    addAndMakeVisible (curve);
    grMeter.gainReductionMode = true;
    grMeter.setTooltip (fr ("Réduction de gain : de combien le compresseur baisse le son en ce moment."));
    addAndMakeVisible (grMeter);
    setSize (560, 200);
    startTimerHz (30);
}

void CompEditor::paint (juce::Graphics& g) { paintCaptions (g, captions); }

void CompEditor::resized()
{
    captions.clear();
    auto a = getLocalBounds();
    const int graph = juce::jmin (a.getHeight(), 160);
    curve.setBounds (a.removeFromLeft (graph).withHeight (graph));
    a.removeFromLeft (4);
    grMeter.setBounds (a.removeFromLeft (8).withHeight (graph));
    a.removeFromLeft (16);

    const int cellW = juce::jlimit (100, 130, a.getWidth() / 3 - 14);
    const int rowH = juce::jmin (48, a.getHeight() / 2);
    struct Cell { ParamSlider* s; const char* cap; };
    const Cell rowsCells[2][3] = { { { threshold.get(), "SEUIL dB" }, { ratio.get(), "RATIO" }, { makeup.get(), "GAIN dB" } },
                                   { { attack.get(), "ATTAQUE ms" }, { release.get(), "RELEASE ms" }, { nullptr, "" } } };
    for (auto& rowCells : rowsCells)
    {
        auto row = a.removeFromTop (rowH);
        for (auto& c : rowCells)
        {
            auto cell = row.removeFromLeft (cellW);
            row.removeFromLeft (14);
            if (c.s == nullptr) continue;
            c.s->setTextBoxStyle (juce::Slider::TextBoxRight, false, juce::jmin (70, cellW - 32), 18);
            c.s->setBounds (cell.withTrimmedTop (rowH - 36));
            captions.push_back ({ cell.withTrimmedLeft (30).withHeight (rowH - 18), c.cap });
        }
    }
}

//==============================================================================
FxChainEditor::FxChainEditor (AppCore& c, int t)
    : core (c), target (t)
{
    addButton.onClick = [this]
    {
        showAddMenu (core, target, &addButton, [safe = juce::Component::SafePointer<FxChainEditor> (this)] (int newIndex)
        {
            if (safe != nullptr)
            {
                safe->lastSerial = -1;
                safe->timerCallback();
                safe->select (newIndex);
            }
        });
    };
    addAndMakeVisible (addButton);
    setSize (listWidth + 300, 320);
    timerCallback();
    startTimerHz (10);
}

FxChainEditor::~FxChainEditor()
{
    clearEditor();
}

void FxChainEditor::showAddMenu (AppCore& core, int target, juce::Component* anchor, std::function<void (int)> onAdded)
{
    bool hasEq = false, hasComp = false;
    for (auto& u : core.getFx (target))
    {
        hasEq   = hasEq   || u->getKind() == FxUnit::Kind::Eq;
        hasComp = hasComp || u->getKind() == FxUnit::Kind::Comp;
    }

    juce::PopupMenu m;
    m.addSectionHeader (fr ("EFFETS DE DILIGENCE"));
    m.addItem (1, fr ("Égaliseur 4 bandes") + (hasEq ? fr ("  (déjà sur cette piste)") : juce::String()), ! hasEq);
    m.addItem (2, fr ("Compresseur") + (hasComp ? fr ("  (déjà sur cette piste)") : juce::String()), ! hasComp);

    m.addSectionHeader (fr ("PLUGINS VST3"));
    auto& host = core.getPluginHost();
    const auto types = host.list.getTypes();
    if (types.isEmpty())
        m.addItem (-1, fr ("Aucun plugin connu pour l'instant"), false);
    else
        juce::KnownPluginList::addToMenu (m, types, juce::KnownPluginList::sortByManufacturer);
    m.addSeparator();
    m.addItem (3, fr ("Rechercher les plugins VST3…"));
    m.addItem (4, fr ("Ajouter un fichier .vst3…"));

    auto opts = juce::PopupMenu::Options();
    if (anchor != nullptr)
        opts = opts.withTargetComponent (anchor);

    m.showMenuAsync (opts, [&core, target, types, onAdded] (int r)
    {
        if (r == 0)
            return;

        juce::String err;
        if (r == 1)      err = core.addBuiltInFx (target, FxUnit::Kind::Eq);
        else if (r == 2) err = core.addBuiltInFx (target, FxUnit::Kind::Comp);
        else if (r == 3) { scanPluginsWithProgress (core); return; }
        else if (r == 4)
        {
            auto chooser = std::make_shared<juce::FileChooser> (fr ("Choisir un plugin VST3"), juce::File(), "*.vst3");
            chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles
                                      | juce::FileBrowserComponent::canSelectDirectories,
                                  [&core, chooser] (const juce::FileChooser& fc)
                                  {
                                      if (fc.getResult() == juce::File())
                                          return;
                                      const auto e = core.getPluginHost().addFile (fc.getResult());
                                      juce::AlertWindow::showMessageBoxAsync (e.isEmpty() ? juce::MessageBoxIconType::InfoIcon : juce::MessageBoxIconType::WarningIcon,
                                                                              "Plugins VST3", e.isEmpty() ? fr ("Plugin ajouté : il est maintenant dans le menu « Ajouter un effet ».") : e);
                                  });
            return;
        }
        else
        {
            const int idx = juce::KnownPluginList::getIndexChosenByMenu (types, r);
            if (! juce::isPositiveAndBelow (idx, types.size()))
                return;
            err = core.addPluginFx (target, types.getReference (idx));
        }

        if (err.isNotEmpty())
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, fr ("Ajouter un effet"), err);
        else if (onAdded)
            onAdded ((int) core.getFx (target).size() - 1);
    });
}

juce::Rectangle<int> FxChainEditor::rowBounds (int i) const
{
    return { 8, 52 + i * 30, listWidth - 16, 28 };
}

FxChainEditor::Hover FxChainEditor::hitRow (juce::Point<int> p) const
{
    const auto& chain = core.getFx (target);
    for (int i = 0; i < (int) chain.size(); ++i)
    {
        auto r = rowBounds (i);
        if (! r.contains (p))
            continue;
        if (p.x < r.getX() + 26)          return { i, 1 };
        if (p.x >= r.getRight() - 22)     return { i, 4 };
        if (p.x >= r.getRight() - 42)     return { i, 3 };
        if (p.x >= r.getRight() - 62)     return { i, 2 };
        return { i, 0 };
    }
    return {};
}

void FxChainEditor::paint (juce::Graphics& g)
{
    paintTexture (g, getLocalBounds(), Colours::background);

    // ---- colonne de gauche : la chaîne ----
    auto left = getLocalBounds().removeFromLeft (listWidth);
    paintTexture (g, left, Colours::panel);
    g.setColour (juce::Colours::black);
    g.drawVerticalLine (listWidth - 1, 0.0f, (float) getHeight());

    g.setColour (Colours::text);
    g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    g.drawText ("FX  " + juce::String (juce::CharPointer_UTF8 ("\xc2\xb7")) + "  " + core.getFxTargetName (target).toUpperCase(),
                10, 8, listWidth - 20, 18, juce::Justification::centredLeft, true);
    g.setColour (Colours::textDim);
    g.setFont (juce::FontOptions (10.5f));
    g.drawText (fr ("Le son traverse les effets de haut en bas"), 10, 28, listWidth - 20, 14, juce::Justification::centredLeft, true);

    const auto& chain = core.getFx (target);
    if (chain.empty())
    {
        g.setColour (Colours::textDim);
        g.setFont (juce::FontOptions (12.0f));
        g.drawFittedText (fr ("Aucun effet sur cette piste.\nAjoute un égaliseur, un compresseur\nou un plugin VST3."),
                          rowBounds (0).withHeight (60), juce::Justification::centred, 3);
    }

    for (int i = 0; i < (int) chain.size(); ++i)
    {
        const auto& u = *chain[(size_t) i];
        auto r = rowBounds (i);
        const bool sel = i == selected;
        const bool active = ! u.isBypassed();

        g.setColour (sel ? Colours::accent.withAlpha (0.35f) : Colours::panelLight);
        g.fillRect (r);
        g.setColour (sel ? Colours::accent : juce::Colours::black);
        g.drawRect (r, 1);

        // case actif / contourné
        auto box = r.removeFromLeft (26).withSizeKeepingCentre (14, 14);
        g.setColour (Colours::lcdBack);
        g.fillRect (box);
        g.setColour (Colours::border);
        g.drawRect (box, 1);
        if (active)
        {
            g.setColour (Colours::on);
            g.fillRect (box.reduced (3));
        }

        // ✕, ▼, ▲
        auto drawIcon = [&] (juce::Rectangle<int> b, const char* utf8, int part, bool enabled)
        {
            const bool hot = hover.row == i && hover.part == part && enabled;
            g.setColour (! enabled ? Colours::raised : hot ? Colours::text : Colours::textDim);
            g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
            g.drawText (juce::String (juce::CharPointer_UTF8 (utf8)), b, juce::Justification::centred);
        };
        drawIcon (r.removeFromRight (22), "\xe2\x9c\x95", 4, true);
        drawIcon (r.removeFromRight (20), "\xe2\x96\xbc", 3, i < (int) chain.size() - 1);
        drawIcon (r.removeFromRight (20), "\xe2\x96\xb2", 2, i > 0);

        // type + nom
        g.setFont (juce::FontOptions (9.0f, juce::Font::bold));
        g.setColour (u.getKind() == FxUnit::Kind::Missing ? Colours::mute : Colours::lcd.withAlpha (active ? 1.0f : 0.5f));
        g.drawText (kindLabel (u), r.removeFromLeft (32), juce::Justification::centredLeft);
        g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        g.setColour (active ? Colours::text : Colours::textDim);
        g.drawText (u.getName(), r, juce::Justification::centredLeft, true);
    }

    // ---- à droite : titre de l'effet sélectionné ----
    if (shownUnit != nullptr && editorArea.getWidth() > 0)
    {
        g.setColour (Colours::text);
        g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
        g.drawText (shownUnit->getName().toUpperCase() + (shownUnit->isBypassed() ? fr ("   (contourné)") : juce::String()),
                    editorArea.getX(), 8, editorArea.getWidth(), 18, juce::Justification::centredLeft, true);
        g.setColour (Colours::accent);
        g.fillRect (editorArea.getX(), 30, editorArea.getWidth(), 2);
    }
    else if (shownUnit == nullptr)
    {
        g.setColour (Colours::textDim);
        g.setFont (juce::FontOptions (12.0f));
        g.drawFittedText (fr ("Choisis un effet à gauche pour le régler."), getLocalBounds().withTrimmedLeft (listWidth).reduced (20),
                          juce::Justification::centred, 2);
    }
}

void FxChainEditor::resized()
{
    const int n = (int) core.getFx (target).size();
    addButton.setBounds (rowBounds (juce::jmax (n, n == 0 ? 2 : 0)).withHeight (26).translated (0, 6));

    editorArea = getLocalBounds().withTrimmedLeft (listWidth + 12).withTrimmedTop (40).withTrimmedRight (12).withTrimmedBottom (12);
    if (editor != nullptr && ! resizingFromEditor)
    {
        if (dynamic_cast<juce::AudioProcessorEditor*> (editor.get()) != nullptr)
            editor->setTopLeftPosition (editorArea.getPosition());   // l'interface du plugin garde sa taille
        else
            editor->setBounds (editorArea);
    }
}

void FxChainEditor::resizeWindowToFit()
{
    int w = 640, h = 250;
    if (editor != nullptr)
    {
        w = editor->getWidth();
        h = editor->getHeight();
    }
    const int rowsH = rowBounds ((int) core.getFx (target).size()).getBottom() + 50;
    setSize (listWidth + 12 + juce::jmax (300, w) + 12, juce::jmax (rowsH, 40 + h + 12, 300));
}

void FxChainEditor::childBoundsChanged (juce::Component* child)
{
    if (child != nullptr && child == editor.get() && dynamic_cast<juce::AudioProcessorEditor*> (child) != nullptr && ! resizingFromEditor)
    {
        const juce::ScopedValueSetter<bool> svs (resizingFromEditor, true);
        resizeWindowToFit();
    }
}

void FxChainEditor::clearEditor()
{
    editor.reset();          // l'éditeur d'un plugin doit disparaître avant le plugin
    shownUnit.reset();
}

void FxChainEditor::rebuildEditor()
{
    const auto& chain = core.getFx (target);
    auto unit = juce::isPositiveAndBelow (selected, (int) chain.size()) ? chain[(size_t) selected] : nullptr;
    if (unit == shownUnit && (editor != nullptr || unit == nullptr))
        return;

    clearEditor();
    shownUnit = unit;
    if (unit != nullptr)
    {
        switch (unit->getKind())
        {
            case FxUnit::Kind::Eq:
                editor = std::make_unique<EqEditor> (core, static_cast<EqUnit&> (*unit).getParams());
                break;
            case FxUnit::Kind::Comp:
                editor = std::make_unique<CompEditor> (core, static_cast<CompUnit&> (*unit));
                break;
            case FxUnit::Kind::Plugin:
            {
                auto& inst = static_cast<PluginUnit&> (*unit).getInstance();
                juce::AudioProcessorEditor* ed = inst.hasEditor() ? inst.createEditorIfNeeded() : nullptr;
                if (ed == nullptr)
                    ed = new juce::GenericAudioProcessorEditor (inst);
                editor.reset (ed);
                break;
            }
            case FxUnit::Kind::Missing:
            {
                auto label = std::make_unique<juce::Label>();
                label->setText (fr ("Ce plugin n'a pas été trouvé sur ce PC.\nSes réglages sont gardés : réinstalle-le, "
                                    "lance « Rechercher les plugins VST3 », puis relance Diligence."), juce::dontSendNotification);
                label->setJustificationType (juce::Justification::centred);
                label->setColour (juce::Label::textColourId, Colours::textDim);
                label->setSize (420, 120);
                editor = std::move (label);
                break;
            }
        }
        if (editor != nullptr)
            addAndMakeVisible (*editor);
    }

    {
        const juce::ScopedValueSetter<bool> svs (resizingFromEditor, true);
        resizeWindowToFit();
    }
    resized();
    repaint();
}

void FxChainEditor::select (int index)
{
    selected = juce::jlimit (0, juce::jmax (0, (int) core.getFx (target).size() - 1), index);
    rebuildEditor();
    repaint();
}

void FxChainEditor::timerCallback()
{
    if (core.getFxSerial() == lastSerial)
        return;
    lastSerial = core.getFxSerial();

    // l'effet affiché a pu être retiré ou déplacé (autre fenêtre, session rechargée)
    const auto& chain = core.getFx (target);
    if (shownUnit != nullptr)
    {
        auto it = std::find (chain.begin(), chain.end(), shownUnit);
        if (it == chain.end())
            clearEditor();
        else
            selected = (int) std::distance (chain.begin(), it);
    }
    select (selected);
}

void FxChainEditor::mouseMove (const juce::MouseEvent& e)
{
    const auto h = hitRow (e.getPosition());
    if (h.row != hover.row || h.part != hover.part)
    {
        hover = h;
        repaint();
    }
}

void FxChainEditor::mouseUp (const juce::MouseEvent& e)
{
    const auto h = hitRow (e.getPosition());
    if (h.row < 0)
        return;
    const auto& chain = core.getFx (target);

    if (e.mods.isPopupMenu())
    {
        juce::PopupMenu m;
        const bool bypassed = chain[(size_t) h.row]->isBypassed();
        m.addItem (1, bypassed ? fr ("Activer") : fr ("Contourner (bypass)"), chain[(size_t) h.row]->getKind() != FxUnit::Kind::Missing);
        m.addItem (2, fr ("Retirer de la piste"));
        m.showMenuAsync ({}, [safe = juce::Component::SafePointer<FxChainEditor> (this), row = h.row, bypassed] (int r)
        {
            if (safe == nullptr) return;
            if (r == 1) safe->core.setFxBypassed (safe->target, row, ! bypassed);
            if (r == 2)
            {
                if (row == safe->selected) safe->clearEditor();
                safe->core.removeFx (safe->target, row);
            }
            safe->repaint();
        });
        return;
    }

    switch (h.part)
    {
        case 1: core.setFxBypassed (target, h.row, ! chain[(size_t) h.row]->isBypassed()); break;
        case 2: if (h.row > 0) { core.moveFx (target, h.row, h.row - 1); } break;
        case 3: if (h.row < (int) chain.size() - 1) { core.moveFx (target, h.row, h.row + 1); } break;
        case 4:
            if (h.row == selected) clearEditor();
            core.removeFx (target, h.row);
            break;
        default: select (h.row); break;
    }
    repaint();
}

juce::String FxChainEditor::getTooltip()
{
    const auto p = getMouseXYRelative();
    if (addButton.getBounds().contains (p))
        return fr ("Ajouter un effet à cette piste : égaliseur, compresseur, ou un plugin VST3 installé sur le PC.");
    switch (hitRow (p).part)
    {
        case 1:  return fr ("Case verte = effet actif. Clic pour le contourner (bypass) sans le retirer.");
        case 2:  return fr ("Monter l'effet : il traitera le son plus tôt dans la chaîne.");
        case 3:  return fr ("Descendre l'effet : il traitera le son plus tard dans la chaîne.");
        case 4:  return fr ("Retirer l'effet de la piste.");
        default: break;
    }
    if (hitRow (p).row >= 0)
        return fr ("Clic : afficher les réglages de cet effet à droite. Clic droit : contourner ou retirer.");
    if (p.x < listWidth)
        return fr ("Chaîne d'effets de la piste, comme le bouton FX de Reaper : le son passe dans chaque effet, de haut en bas.");
    return {};
}

//==============================================================================
namespace
{
    class PluginScanJob : public juce::ThreadWithProgressWindow
    {
    public:
        PluginScanJob (AppCore& c, std::function<void()> done)
            : ThreadWithProgressWindow (fr ("Recherche des plugins VST3"), true, true), core (c), onDone (std::move (done)) {}

        void run() override
        {
            setStatusMessage (fr ("Recherche dans les dossiers VST3…"));
            found = core.getPluginHost().scan ([this] (float p, const juce::String& file)
            {
                setProgress (p);
                setStatusMessage (juce::File (file).getFileName());
                return ! threadShouldExit();
            });
        }

        void threadComplete (bool cancelled) override
        {
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, "Plugins VST3",
                (cancelled ? fr ("Recherche interrompue. ") : juce::String())
                + juce::String (found) + fr (" plugin(s) connu(s). Ils sont dans le menu « Ajouter un effet » de chaque piste."));
            if (onDone)
                onDone();
            delete this;
        }

    private:
        AppCore& core;
        std::function<void()> onDone;
        int found = 0;
    };
}

void scanPluginsWithProgress (AppCore& core, std::function<void()> onDone)
{
    (new PluginScanJob (core, std::move (onDone)))->launchThread();
}

//==============================================================================
FxSlots::FxSlots (AppCore& c, std::function<int()> t, int n)
    : core (c), getTarget (std::move (t)), rows (n)
{
}

int FxSlots::rowAt (int y) const
{
    return juce::jlimit (0, rows - 1, y / 17);
}

void FxSlots::refresh()
{
    juce::String sig;
    const int target = getTarget();
    sig << target << ":" << core.getFxSerial();
    for (auto& u : core.getFx (target))
        sig << (u->isBypassed() ? "0" : "1");
    if (sig != signature)
    {
        signature = sig;
        repaint();
    }
}

void FxSlots::paint (juce::Graphics& g)
{
    const auto& chain = core.getFx (getTarget());
    for (int i = 0; i < rows; ++i)
    {
        juce::Rectangle<int> r (0, i * 17, getWidth(), 15);
        g.setColour (Colours::lcdBack);
        g.fillRect (r);
        g.setColour (juce::Colours::black);
        g.drawRect (r, 1);

        juce::String text;
        bool active = false, dim = false;
        if (i == rows - 1 && (int) chain.size() > rows)
        {
            text = "+" + juce::String ((int) chain.size() - rows + 1) + " FX";
            active = true;
        }
        else if (i < (int) chain.size())
        {
            const auto& u = *chain[(size_t) i];
            active = ! u.isBypassed();
            text = u.getKind() == FxUnit::Kind::Eq ? juce::String ("EQ")
                 : u.getKind() == FxUnit::Kind::Comp ? juce::String ("COMP")
                 : u.getName();
        }
        else if (i == (int) chain.size())
        {
            text = "FX +";
            dim = true;
        }

        if (active)
        {
            g.setColour (Colours::on);
            g.fillRect (r.getX() + 1, r.getY() + 1, 3, r.getHeight() - 2);
        }
        g.setColour (dim ? Colours::textDim.withAlpha (0.7f) : active ? Colours::lcd : Colours::textDim);
        g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
        g.drawFittedText (text, r.reduced (5, 0), juce::Justification::centred, 1, 0.7f);
    }
}

void FxSlots::mouseUp (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())
        return;   // le clic droit reste celui de la tranche
    const int target = getTarget();
    const int n = (int) core.getFx (target).size();
    const int row = rowAt (e.y);

    if (row < n && ! (row == rows - 1 && n > rows))
        FxWindow::show (core, target, row);
    else if (n == 0)
        FxChainEditor::showAddMenu (core, target, this, [this, target] (int idx) { FxWindow::show (core, target, idx); refresh(); });
    else
        FxWindow::show (core, target, juce::jmin (row, n - 1));
}

juce::String FxSlots::getTooltip()
{
    const auto& chain = core.getFx (getTarget());
    if (chain.empty())
        return fr ("Effets de la piste (FX) : aucun. Clic pour ajouter un égaliseur, un compresseur ou un plugin VST3.");
    juce::StringArray names;
    for (auto& u : chain)
        names.add (u->getName() + (u->isBypassed() ? fr (" (contourné)") : juce::String()));
    return fr ("Effets de la piste (FX), dans l'ordre : ") + names.joinIntoString (", ") + fr (". Clic pour les régler.");
}

//==============================================================================
namespace
{
    juce::Array<juce::Component::SafePointer<FxWindow>>& openWindows()
    {
        static juce::Array<juce::Component::SafePointer<FxWindow>> windows;
        return windows;
    }
}

FxWindow::FxWindow (AppCore& core, int target)
    : DocumentWindow ("FX - " + core.getFxTargetName (target), Colours::panel, juce::DocumentWindow::closeButton)
{
    setUsingNativeTitleBar (true);
    setContentOwned (new FxChainEditor (core, target), true);
    setResizable (false, false);
    centreWithSize (getWidth(), getHeight());
    setVisible (true);
}

void FxWindow::closeButtonPressed()
{
    openWindows().removeAllInstancesOf (this);
    delete this;
}

void FxWindow::show (AppCore& core, int target, int index)
{
    auto& windows = openWindows();
    windows.removeIf ([] (auto& w) { return w == nullptr; });
    for (auto& w : windows)
        if (w->getEditor().getTarget() == target)
        {
            if (index >= 0)
                w->getEditor().select (index);
            w->toFront (true);
            return;
        }

    auto* w = new FxWindow (core, target);
    windows.add (w);
    if (index >= 0)
        w->getEditor().select (index);
}

void FxWindow::closeAll()
{
    auto& windows = openWindows();
    for (auto& w : windows)
        delete w.getComponent();
    windows.clear();
}

} // namespace diligence
