#include "PluginEditor.h"
#include "Help.h"

namespace col
{
    const juce::Colour bg      { 0xff0e0f10 };
    const juce::Colour panel   { 0xff1a1c1e };
    const juce::Colour panelHi { 0xff23262a };
    const juce::Colour line    { 0xff34383d };
    const juce::Colour text    { 0xffd8d4cc };
    const juce::Colour dim     { 0xff7d7a74 };
    const juce::Colour amber   { 0xffe0a25a };
    const juce::Colour teal    { 0xff5fa8a0 };
    const juce::Colour rose    { 0xffc0707a };
    const juce::Colour violet  { 0xff9a8ac8 };
}

static constexpr int kHeader = 64, kKnob = 72, kBig = 92, kPad = 10, kModTitle = 40, kJackRow = 44, kLabelH = 18;
static int rowHeight() { return kModTitle + 2 * (kKnob + kLabelH) + kJackRow; }
static int performHeight() { return kModTitle + kBig + kLabelH + 12; }

// ---------------------------------------------------------------------------
BrumaLookAndFeel::BrumaLookAndFeel()
{
    setColour (juce::ComboBox::backgroundColourId, col::panel);
    setColour (juce::ComboBox::outlineColourId, col::line);
    setColour (juce::ComboBox::textColourId, col::text);
    setColour (juce::ComboBox::arrowColourId, col::amber);
    setColour (juce::PopupMenu::backgroundColourId, col::panel);
    setColour (juce::PopupMenu::textColourId, col::text);
    setColour (juce::PopupMenu::headerTextColourId, col::amber);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, col::amber.withAlpha (0.25f));
    setColour (juce::PopupMenu::highlightedTextColourId, col::text);
    setColour (juce::Label::textColourId, col::dim);
    setColour (juce::Slider::textBoxTextColourId, col::text);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::TooltipWindow::backgroundColourId, col::panelHi);
    setColour (juce::TooltipWindow::textColourId, col::text);
    setColour (juce::TooltipWindow::outlineColourId, col::amber.withAlpha (0.6f));
    setColour (juce::TextButton::textColourOffId, col::dim);
    setColour (juce::TextButton::textColourOnId, col::amber);
}

void BrumaLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                         float a0, float a1, juce::Slider& s)
{
    const auto area = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (6.0f);
    const float r = juce::jmin (area.getWidth(), area.getHeight()) * 0.5f;
    const auto c = area.getCentre();
    const float ang = a0 + pos * (a1 - a0);
    const auto accent = s.findColour (juce::Slider::rotarySliderFillColourId);
    const bool bipolar = s.getProperties().getWithDefault ("bipolar", false);
    const float stroke = r > 30.0f ? 3.5f : 2.5f;

    juce::Path track; track.addCentredArc (c.x, c.y, r, r, 0, a0, a1, true);
    g.setColour (col::line);
    g.strokePath (track, juce::PathStrokeType (stroke, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    // las macros dibujan el arco desde el centro (neutro)
    const float from = bipolar ? (a0 + a1) * 0.5f : a0;
    juce::Path val; val.addCentredArc (c.x, c.y, r, r, 0, juce::jmin (from, ang), juce::jmax (from, ang), true);
    g.setColour (accent);
    g.strokePath (val, juce::PathStrokeType (stroke, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    if (bipolar)
    {
        const auto tick = c.getPointOnCircumference (r + 5.0f, (a0 + a1) * 0.5f);
        g.setColour (col::dim); g.fillEllipse (tick.x - 1.5f, tick.y - 1.5f, 3.0f, 3.0f);
    }

    const float kr = r * 0.72f;
    g.setGradientFill (juce::ColourGradient (col::panelHi.brighter (0.15f), c.x, c.y - kr, col::bg, c.x, c.y + kr, false));
    g.fillEllipse (c.x - kr, c.y - kr, kr * 2, kr * 2);
    g.setColour (s.isMouseOverOrDragging() ? accent.withAlpha (0.7f) : col::line.brighter (0.2f));
    g.drawEllipse (c.x - kr, c.y - kr, kr * 2, kr * 2, 1.0f);

    const juce::Point<float> p1 = c.getPointOnCircumference (kr * 0.25f, ang);
    const juce::Point<float> p2 = c.getPointOnCircumference (kr * 0.92f, ang);
    g.setColour (col::text);
    g.drawLine ({ p1, p2 }, r > 30.0f ? 2.5f : 2.0f);
}

void BrumaLookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float minPos, float maxPos,
                                         juce::Slider::SliderStyle style, juce::Slider& s)
{
    if (style != juce::Slider::LinearBar) { LookAndFeel_V4::drawLinearSlider (g, x, y, w, h, pos, minPos, maxPos, style, s); return; }
    auto r = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (1.0f, 3.0f);
    g.setColour (col::bg); g.fillRoundedRectangle (r, 3.0f);
    const float mid = r.getCentreX();
    const float px = juce::jlimit (r.getX(), r.getRight(), pos);
    const auto fill = juce::Rectangle<float>::leftTopRightBottom (juce::jmin (mid, px), r.getY(), juce::jmax (mid, px), r.getBottom());
    g.setColour ((px >= mid ? col::violet : col::rose).withAlpha (0.8f)); g.fillRect (fill);
    g.setColour (col::line); g.drawRoundedRectangle (r, 3.0f, 1.0f);
    g.drawVerticalLine ((int) mid, r.getY(), r.getBottom());
    g.setColour (col::text); g.setFont (juce::FontOptions (10.0f));
    g.drawText (juce::String (juce::roundToInt (s.getValue() * 100.0)), r, juce::Justification::centred);
}

void BrumaLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool hi, bool)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    const bool on = b.getToggleState();
    g.setColour (on ? col::amber.withAlpha (0.22f) : col::panel);
    g.fillRoundedRectangle (r, 4.0f);
    g.setColour (on ? col::amber : (hi ? col::dim : col::line));
    g.drawRoundedRectangle (r, 4.0f, 1.0f);
    g.setColour (on ? col::amber : col::dim);
    g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
    g.drawText (b.getButtonText(), r, juce::Justification::centred);
}

void BrumaLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool hi, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    const bool on = b.getToggleState();
    g.setColour (down ? col::panelHi : (on ? col::amber.withAlpha (0.22f) : col::panel));
    g.fillRoundedRectangle (r, 4.0f);
    g.setColour (on ? col::amber : (hi ? col::dim : col::line));
    g.drawRoundedRectangle (r, 4.0f, 1.0f);
}

// Mayúsculas con tildes y eñes (toUpperCase de JUCE no las convierte en todas las plataformas)
static juce::String upperEs (const juce::String& s)
{
    return s.toUpperCase().replaceCharacters (juce::String::fromUTF8 ("áéíóúñü"), juce::String::fromUTF8 ("ÁÉÍÓÚÑÜ"));
}

// ---------------------------------------------------------------------------
void BrumaEditor::attachHelp (juce::Component& c, const juce::String& id)
{
    if (auto* tc = dynamic_cast<juce::SettableTooltipClient*> (&c))
        tc->setTooltip (juce::String::fromUTF8 (brumaHelpFor (id.toStdString())));
}

BrumaEditor::BrumaEditor (BrumaProcessor& p) : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&lnf);

   #if BRUMA_FX
    modules = {
        { "MACROS",  "el preset tal cual en el centro", -1, 4, { "mCharacter", "mMotion", "mSpace", "mTexture" }, false, true },
        { "ESCALA",  "acorde de los resonadores",      -1, 2, { "c:scaleRoot", "c:scaleMode" } },
        { "ENTRADA", "afinación del rack",  0, 2, { "root", "dry" } },
        { "POLVO",   "resonadores",         0, 2, { "texture", "ring", "inharm" } },
        { "COLOR",   "ladder + torsión",    0, 2, { "tone", "reso", "twist" } },
        { "DERIVA",  "random + pulso",      0, 2, { "drift", "width", "pulse", "c:pulseDiv" } },
        { "GRANOS",  "nube granular",       1, 2, { "grains", "grainSize", "spray" } },
        { "ECO",     "dub de cinta",        1, 2, { "echo", "dub", "murk", "c:echoDiv" } },
        { "BRUMA",   "reverb FDN",          1, 2, { "haze", "space", "breath" } },
        { "SALIDA",  "",                    1, 2, { "drive", "output", "age" } },
        { "S&H",     "muestreo",            2, 1, { "shSlew", "c:shDiv" } },
        { "DISPARO", "reloj + azar",        2, 2, { "trigProb", "c:trigDiv", "c:trigLogic" } },
        { "FUNCIÓN", "rampa",     2, 1, { "fRise", "fFall" } },
        { "MATRIZ",  "fuente > destino",    2, 4, {}, true },
    };
   #else
    modules = {
        { "MACROS",  "el preset tal cual en el centro", -1, 4, { "mCharacter", "mMotion", "mSpace", "mTexture" }, false, true },
        { "ESCALA",  "tónica + modo",       -1, 4, { "c:scaleRoot", "c:scaleMode", "t:snapMidi|AJUSTAR MIDI", "t:quantMod|CUANTIZAR", "t:dustScale|POLVO EN ESCALA" } },
        { "OSC",     "seno, sub, capas, FM", 0, 4, { "glide", "punch", "fold", "sub", "thick", "twist", "fm", "xmod" } },
        { "POLVO",   "resonadores modales",  0, 3, { "texture", "dust", "ring", "inharm", "air" } },
        { "LPG",     "vactrol + ladder",     0, 3, { "attack", "decay", "sustain", "tone", "reso", "t:mono|MONO" } },
        { "DERIVA",  "random + pulso",       1, 2, { "drift", "width", "pulse", "c:pulseDiv" } },
        { "GRANOS",  "nube granular",        1, 2, { "grains", "grainSize", "spray" } },
        { "ECO",     "dub de cinta",         1, 2, { "echo", "dub", "murk", "c:echoDiv" } },
        { "BRUMA",   "reverb FDN",           1, 2, { "haze", "space", "breath" } },
        { "SALIDA",  "",                     1, 2, { "drive", "output", "age", "t:hq|HQ x2" } },
        { "S&H",     "muestreo",             2, 1, { "shSlew", "c:shDiv" } },
        { "DISPARO", "reloj + azar",         2, 2, { "trigProb", "c:trigDiv", "c:trigLogic" } },
        { "FUNCIÓN", "rampa",      2, 1, { "fRise", "fFall" } },
        { "MATRIZ",  "fuente > destino",     2, 4, {}, true },
    };
   #endif

    auto accentFor = [] (const juce::String m)
    {
        if (m == "POLVO" || m == "DERIVA" || m == "GRANOS") return col::teal;
        if (m == "ECO" || m == "BRUMA") return col::rose;
        if (m == "S&H" || m == "DISPARO" || m.startsWith ("FUNCI") || m == "MACROS") return col::violet;
        return col::amber;
    };

    std::map<juce::String, const BrumaParamDef*> defById;
    for (auto& d : brumaParamDefs()) defById[d.id] = &d;
    std::map<juce::String, const BrumaChoiceDef*> choiceById;
    for (auto& d : brumaChoiceDefs()) choiceById[d.id] = &d;
    const bruma::Params defaults = BRUMA_FX ? bruma::fxPresets().front().p : bruma::Params{};

    for (auto& m : modules)
        for (auto& item : m.items)
        {
            if (item.startsWith ("c:"))
            {
                const auto id = item.substring (2);
                const auto* d = choiceById.at (id);
                auto c = std::make_unique<Combo>();
                for (int i = 0; i < d->count; ++i) c->box.addItem (juce::String::fromUTF8 (d->names[i]), i + 1);
                c->att = std::make_unique<ComboAtt> (proc.apvts, id, c->box);
                c->label.setText (upperEs (juce::String::fromUTF8 (d->name).fromFirstOccurrenceOf (" ", false, false)), juce::dontSendNotification);
                c->label.setJustificationType (juce::Justification::centred);
                c->label.setFont (juce::FontOptions (10.5f, juce::Font::bold));
                attachHelp (c->box, id);
                addAndMakeVisible (c->box); addAndMakeVisible (c->label);
                combos[id] = std::move (c);
            }
            else if (item.startsWith ("t:"))
            {
                const auto id = item.substring (2).upToFirstOccurrenceOf ("|", false, false);
                auto t = std::make_unique<Toggle>();
                t->button.setButtonText (juce::String::fromUTF8 (item.fromFirstOccurrenceOf ("|", false, false).toRawUTF8()));
                t->att = std::make_unique<ButtonAtt> (proc.apvts, id, t->button);
                attachHelp (t->button, id);
                addAndMakeVisible (t->button);
                toggles[id] = std::move (t);
            }
            else
            {
                const auto* d = defById.at (item);
                auto k = std::make_unique<Knob>();
                k->slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
                k->slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
                k->slider.setPopupDisplayEnabled (true, true, this);
                k->slider.setColour (juce::Slider::rotarySliderFillColourId, accentFor (juce::String::fromUTF8 (m.name)));
                k->slider.setDoubleClickReturnValue (true, (double) (defaults.*(d->member)));
                if (m.big) k->slider.getProperties().set ("bipolar", true);
                k->label.setText (upperEs (juce::String::fromUTF8 (d->name)), juce::dontSendNotification);
                k->label.setJustificationType (juce::Justification::centred);
                k->label.setFont (juce::FontOptions (m.big ? 12.0f : 10.5f, juce::Font::bold));
                k->att = std::make_unique<SliderAtt> (proc.apvts, item, k->slider);
                attachHelp (k->slider, item);
                addAndMakeVisible (k->slider); addAndMakeVisible (k->label);
                knobs[item] = std::move (k);
            }
        }

    for (int i = 0; i < bruma::kSlots; ++i)
    {
        auto r = std::make_unique<MatrixRow>();
        for (int s = 0; s < bruma::kNumSrc; ++s) r->src.addItem (juce::String::fromUTF8 (bruma::kModSrcNames[s]), s + 1);
        for (int d = 0; d < bruma::kNumDst; ++d) r->dst.addItem (juce::String::fromUTF8 (bruma::kModDstNames[d]), d + 1);
        r->amt.setSliderStyle (juce::Slider::LinearBar);
        r->amt.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        r->amt.setDoubleClickReturnValue (true, 0.0);
        r->srcAtt = std::make_unique<ComboAtt> (proc.apvts, slotId ("mSrc", i), r->src);
        r->dstAtt = std::make_unique<ComboAtt> (proc.apvts, slotId ("mDst", i), r->dst);
        r->amtAtt = std::make_unique<SliderAtt> (proc.apvts, slotId ("mAmt", i), r->amt);
        attachHelp (r->src, "matrix"); attachHelp (r->dst, "matrix"); attachHelp (r->amt, "matrix");
        addChildComponent (r->src); addChildComponent (r->dst); addChildComponent (r->amt);
        matrixRows.push_back (std::move (r));
    }

    buildPresetMenu();
    presetBox.onChange = [this] { if (presetBox.getSelectedId() > 0) proc.setCurrentProgram (presetBox.getSelectedId() - 1); };
    addAndMakeVisible (presetBox);
    prevButton.onClick = [this] {
        const int n = proc.getNumPrograms(); proc.setCurrentProgram ((proc.getCurrentProgram() + n - 1) % n);
        presetBox.setSelectedId (proc.getCurrentProgram() + 1, juce::dontSendNotification); };
    nextButton.onClick = [this] {
        const int n = proc.getNumPrograms(); proc.setCurrentProgram ((proc.getCurrentProgram() + 1) % n);
        presetBox.setSelectedId (proc.getCurrentProgram() + 1, juce::dontSendNotification); };
    addAndMakeVisible (prevButton); addAndMakeVisible (nextButton);

    showPatch = proc.apvts.state.getProperty ("showPatch", false);
    patchButton.setClickingTogglesState (true);
    patchButton.setToggleState (showPatch, juce::dontSendNotification);
    attachHelp (patchButton, "patch");
    patchButton.onClick = [this] {
        showPatch = patchButton.getToggleState();
        proc.apvts.state.setProperty ("showPatch", showPatch, nullptr);
        updatePatchVisibility();
        setSize (contentWidth(), totalHeight()); };
    addAndMakeVisible (patchButton);

    updatePatchVisibility();
    setSize (contentWidth(), totalHeight());
}

BrumaEditor::~BrumaEditor() { setLookAndFeel (nullptr); }

void BrumaEditor::buildPresetMenu()
{
    // presets agrupados por categoría, en el orden en que aparece cada categoría
    juce::StringArray cats;
    for (int i = 0; i < proc.getNumPrograms(); ++i)
        cats.addIfNotAlreadyThere (juce::String::fromUTF8 (bruma::presetCategory (proc.getProgramName (i).toRawUTF8())));
    for (auto& c : cats)
    {
        presetBox.addSectionHeading (c);
        for (int i = 0; i < proc.getNumPrograms(); ++i)
            if (juce::String::fromUTF8 (bruma::presetCategory (proc.getProgramName (i).toRawUTF8())) == c)
                presetBox.addItem (proc.getProgramName (i), i + 1);
    }
    presetBox.setSelectedId (proc.getCurrentProgram() + 1, juce::dontSendNotification);
}

void BrumaEditor::updatePatchVisibility()
{
    for (auto& m : modules)
    {
        if (m.row != 2) continue;
        for (auto& item : m.items)
        {
            if (item.startsWith ("c:")) { auto& c = *combos.at (item.substring (2)); c.box.setVisible (showPatch); c.label.setVisible (showPatch); }
            else if (! item.startsWith ("t:")) { auto& k = *knobs.at (item); k.slider.setVisible (showPatch); k.label.setVisible (showPatch); }
        }
    }
    for (auto& r : matrixRows) { r->src.setVisible (showPatch); r->dst.setVisible (showPatch); r->amt.setVisible (showPatch); }
}

int BrumaEditor::contentWidth() const
{
    int w[4] = { kPad, kPad, kPad, kPad };
    for (auto& m : modules)
    {
        const int cell = m.big ? kBig : kKnob;
        w[m.row + 1] += m.cols * cell + 2 * kPad + kPad;
    }
    return juce::jmax (juce::jmax (w[0], w[1]), juce::jmax (w[2], w[3]), 760);
}

int BrumaEditor::totalHeight() const
{
    return kHeader + performHeight() + kPad + 2 * (rowHeight() + kPad) + (showPatch ? rowHeight() + kPad : 0) + 14;   // +14: pie con la ayuda
}

void BrumaEditor::resized()
{
    patchButton.setBounds (getWidth() - 86, 18, 72, 28);
    nextButton.setBounds (patchButton.getX() - 36, 18, 28, 28);
    prevButton.setBounds (nextButton.getX() - 30, 18, 28, 28);
    presetBox.setBounds (prevButton.getX() - 268, 18, 264, 28);

    jacks.clear();
    int x[4] = { kPad, kPad, kPad, kPad };

    for (auto& m : modules)
    {
        const int ri = m.row + 1;
        const int top = m.row < 0 ? kHeader : kHeader + performHeight() + kPad + m.row * (rowHeight() + kPad);
        const int cell = m.big ? kBig : kKnob;
        const int h = m.row < 0 ? performHeight() : rowHeight();
        int w = m.cols * cell + 2 * kPad;
        // el último módulo de cada fila se estira hasta el borde: el rack queda alineado
        const bool lastInRow = std::none_of (&m + 1, modules.data() + modules.size(), [&m] (const Module& o) { return o.row == m.row; });
        if (lastInRow) w = juce::jmax (w, getWidth() - x[ri] - kPad);
        m.bounds = { x[ri], top, w, h };

        if (m.matrix)
        {
            const int areaH = 2 * (kKnob + kLabelH);
            const int rh = areaH / bruma::kSlots;
            const int inner = w - 2 * kPad;
            const int cw = (int) (inner * 0.36f);
            for (int i = 0; i < bruma::kSlots; ++i)
            {
                auto& r = *matrixRows[(size_t) i];
                const int ry = top + kModTitle + i * rh;
                r.src.setBounds (x[ri] + kPad, ry + 1, cw - 2, rh - 2);
                r.dst.setBounds (x[ri] + kPad + cw, ry + 1, cw - 2, rh - 2);
                r.amt.setBounds (x[ri] + kPad + 2 * cw, ry, inner - 2 * cw, rh);
            }
        }

        if (m.row < 0 && ! m.big)
        {
            // ESCALA: selectores arriba, interruptores debajo
            int sx = x[ri] + kPad, tx = x[ri] + kPad;
            const int cy = top + kModTitle + 4;
            for (auto& item : m.items)
            {
                if (item.startsWith ("c:"))
                {
                    auto& cb = *combos.at (item.substring (2));
                    const int cw = item == "c:scaleMode" ? 150 : 70;
                    cb.box.setBounds (sx, cy, cw, 28);
                    cb.label.setBounds (sx, cy + 32, cw, 16);
                    sx += cw + 8;
                }
                else
                {
                    auto& t = *toggles.at (item.substring (2).upToFirstOccurrenceOf ("|", false, false));
                    const int tw = juce::jmax (90, t.button.getButtonText().length() * 8 + 16);
                    t.button.setBounds (tx, cy + 58, tw, 24);
                    tx += tw + 8;
                }
            }
        }
        else if (! m.matrix)
        {
            int slot = 0;
            for (auto& item : m.items)
            {
                const int c = slot % m.cols, r = slot / m.cols;
                const int sx = x[ri] + kPad + c * cell, sy = top + kModTitle + r * (cell + kLabelH);
                if (item.startsWith ("c:"))
                {
                    auto& cb = *combos.at (item.substring (2));
                    cb.box.setBounds (sx + 4, sy + (cell - 26) / 2, cell - 8, 24);
                    cb.label.setBounds (sx - 4, sy + cell - 12, cell + 8, 16);
                }
                else if (item.startsWith ("t:"))
                {
                    auto& t = *toggles.at (item.substring (2).upToFirstOccurrenceOf ("|", false, false));
                    t.button.setBounds (sx + 6, sy + (cell - 24) / 2, cell - 12, 24);
                }
                else
                {
                    auto& k = *knobs.at (item);
                    k.slider.setBounds (sx + 6, sy, cell - 12, cell - 12);
                    k.label.setBounds (sx - 4, sy + cell - 12, cell + 8, 16);
                }
                ++slot;
            }
        }

        if (m.row >= 0)
        {
            const float jy = (float) (top + h - kJackRow / 2);
            jacks.push_back ({ { (float) x[ri] + 22.0f, jy }, { (float) (x[ri] + w) - 22.0f, jy }, m.row });
        }
        x[ri] += w + kPad;
    }
}

void BrumaEditor::paint (juce::Graphics& g)
{
    g.fillAll (col::bg);

    g.setColour (col::text);
    g.setFont (juce::FontOptions (30.0f, juce::Font::bold));
    g.drawText (BRUMA_FX ? "BRUMA FX" : "BRUMA", kPad + 4, 12, 220, 40, juce::Justification::centredLeft);
    g.setColour (col::dim);
    g.setFont (juce::FontOptions (11.0f));
    g.drawText (BRUMA_FX ? "rack de procesado  //  v3.1" : "texturas y bajos  //  v3.1",
                kPad + (BRUMA_FX ? 190 : 140), 12, 260, 40, juce::Justification::centredLeft);

    for (auto& m : modules)
    {
        if (m.row == 2 && ! showPatch) continue;
        auto b = m.bounds.toFloat();
        g.setGradientFill (juce::ColourGradient (col::panelHi, b.getX(), b.getY(), col::panel, b.getX(), b.getBottom(), false));
        g.fillRoundedRectangle (b, 5.0f);
        g.setColour (m.row < 0 ? col::violet.withAlpha (0.35f) : col::line);
        g.drawRoundedRectangle (b.reduced (0.5f), 5.0f, 1.0f);

        g.setColour (col::bg.brighter (0.25f));
        for (auto sx : { b.getX() + 9.0f, b.getRight() - 9.0f })
            for (auto sy : { b.getY() + 9.0f, b.getBottom() - 9.0f })
                g.fillEllipse (sx - 3, sy - 3, 6, 6);

        g.setColour (col::text);
        g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
        g.drawText (juce::String::fromUTF8 (m.name), (int) b.getX() + 18, (int) b.getY() + 8, (int) b.getWidth() - 36, 16, juce::Justification::centredLeft);
        g.setColour (col::dim);
        g.setFont (juce::FontOptions (9.5f));
        g.drawText (juce::String::fromUTF8 (m.subtitle), (int) b.getX() + 18, (int) b.getY() + 22, (int) b.getWidth() - 36, 12, juce::Justification::centredLeft);

        if (m.row >= 0)
        {
            g.setColour (col::line);
            g.drawHorizontalLine ((int) b.getBottom() - kJackRow, b.getX() + 8, b.getRight() - 8);
        }
    }

    // pista para quien empieza: aparece solo con la fila de patch cerrada
    if (! showPatch)
    {
        g.setColour (col::dim.withAlpha (0.8f));
        g.setFont (juce::FontOptions (10.5f));
        g.drawText (juce::String::fromUTF8 ("Deja el ratón quieto sobre un mando para ver qué hace  ·  PATCH abre la modulación"),
                    0, getHeight() - 18, getWidth(), 14, juce::Justification::centred);
    }

    std::vector<juce::Point<float>> all;
    for (auto& jp : jacks) if (jp.row != 2 || showPatch) { all.push_back (jp.in); all.push_back (jp.out); }
    for (size_t i = 0; i < all.size(); ++i)
    {
        const auto j = all[i];
        g.setColour (col::bg);
        g.fillEllipse (j.x - 9, j.y - 9, 18, 18);
        g.setColour (col::line.brighter (0.4f));
        g.drawEllipse (j.x - 9, j.y - 9, 18, 18, 2.0f);
        g.setColour (juce::Colours::black);
        g.fillEllipse (j.x - 4, j.y - 4, 8, 8);
        g.setColour (col::dim);
        g.setFont (juce::FontOptions (8.0f));
        g.drawText ((i % 2) ? "OUT" : "IN", (int) j.x - 15, (int) j.y + 10, 30, 10, juce::Justification::centred);
    }
}

void BrumaEditor::paintOverChildren (juce::Graphics& g)
{
    const juce::Colour cables[] = { col::amber, col::teal, col::rose, col::violet, col::teal.darker (0.3f), col::rose.darker (0.2f) };
    auto drawCable = [&g] (juce::Point<float> a, juce::Point<float> b, juce::Colour c, float sag)
    {
        juce::Path p;
        p.startNewSubPath (a);
        const float mx = (a.x + b.x) * 0.5f;
        p.cubicTo ({ mx - (b.x - a.x) * 0.2f, a.y + sag }, { mx + (b.x - a.x) * 0.2f, b.y + sag }, b);
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.strokePath (p, juce::PathStrokeType (5.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded),
                      juce::AffineTransform::translation (0, 2));
        g.setColour (c.withAlpha (0.88f));
        g.strokePath (p, juce::PathStrokeType (3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.fillEllipse (a.x - 5, a.y - 5, 10, 10);
        g.fillEllipse (b.x - 5, b.y - 5, 10, 10);
    };
    for (size_t m = 0; m + 1 < jacks.size(); ++m)
        if (jacks[m].row == jacks[m + 1].row && (jacks[m].row != 2 || showPatch))
            drawCable (jacks[m].out, jacks[m + 1].in, cables[m % 6], 14.0f);
}
