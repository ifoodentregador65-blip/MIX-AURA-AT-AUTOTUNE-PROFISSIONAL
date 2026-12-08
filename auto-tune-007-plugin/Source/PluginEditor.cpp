#include "PluginEditor.h"
#include "Presets.h"

using namespace juce;

namespace
{
constexpr float baseW = 1240.0f, baseH = 900.0f;

String keyName (int key, int scale) { return noteNames()[key] + (scale == 2 ? " menor" : " Maior"); }
String noteWithOctave (int midi) { return midi < 0 ? String ("--") : noteNames()[midi % 12] + String (midi / 12 - 1); }

} // namespace

AutoTune007Editor::AutoTune007Editor (AutoTune007Processor& p) : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&lnf);
    auto& ap = proc.apvts;

    // ---- top bar
    for (const auto& pr : auraPresets) presetBox.addItem (String ("Preset: ") + pr.name, presetBox.getNumItems() + 1);
    presetBox.setTextWhenNothingSelected ("Preset: --");
    presetBox.onChange = [this] { if (presetBox.getSelectedItemIndex() >= 0) loadPreset (presetBox.getSelectedItemIndex()); };
    prevPreset.onClick = [this] { presetBox.setSelectedItemIndex ((jmax (0, presetBox.getSelectedItemIndex()) + presetBox.getNumItems() - 1) % presetBox.getNumItems()); };
    nextPreset.onClick = [this] { presetBox.setSelectedItemIndex ((presetBox.getSelectedItemIndex() + 1) % presetBox.getNumItems()); };
    for (auto* c : { (Component*) &presetBox, (Component*) &prevPreset, (Component*) &nextPreset }) addAndMakeVisible (c);
    setupToggle (bypassButton, ParamIDs::bypass, bypassAtt);

    // ---- correction panel (left)
    setupKnob (speed, "SPEED", ParamIDs::retune);
    setupKnob (transition, "NOTE TRANSITION", ParamIDs::transition);
    linkButton.setClickingTogglesState (true);
    linkButton.onClick = [this]
    {
        linkingSpeedTransition = linkButton.getToggleState();
        if (linkingSpeedTransition) linkOffsetMs = (float) transition.slider.getValue() - (float) speed.slider.getValue();
    };
    addAndMakeVisible (linkButton);
    speed.slider.onValueChange = [this]
    {
        if (! linkingSpeedTransition || linkAdjusting) return;
        linkAdjusting = true;
        setParam (ParamIDs::transition, jlimit (0.1f, 800.0f, (float) speed.slider.getValue() + linkOffsetMs));
        linkAdjusting = false;
    };
    transition.slider.onValueChange = [this]
    {
        if (! linkingSpeedTransition || linkAdjusting) return;
        linkAdjusting = true;
        setParam (ParamIDs::retune, jlimit (0.1f, 800.0f, (float) transition.slider.getValue() - linkOffsetMs));
        linkAdjusting = false;
    };
    setupKnob (tolCents, "TOLERANCE CENTS", ParamIDs::tolCents);
    setupKnob (tolTime, "TOLERANCE TIME", ParamIDs::tolTime);
    setupToggle (vibratoButton, ParamIDs::vibratoOn, vibratoAtt);
    setupKnob (vibDepth, "VIBRATO DEPTH", ParamIDs::vibrato);
    vibDepth.slider.setSliderStyle (Slider::LinearHorizontal);
    vibDepth.slider.setTextBoxStyle (Slider::TextBoxRight, false, 64, 22);
    vibDepth.label.setJustificationType (Justification::centredLeft);

    // ---- right panel
    setupToggle (correctionButton, ParamIDs::correction, correctionAtt);
    correctionButton.setButtonText ("CORRIGIR VOZ ON");
    correctionButton.setTooltip ("Corrige a voz em modo cromatico, aproximando-a do semitom mais proximo; a tonalidade nao restringe o destino.");
    setupKnob (humanize, "HUMANIZE", ParamIDs::humanize);
    setupKnob (flexTune, "FLEX-TUNE", ParamIDs::flexTune);
    setupKnob (formant, "FORMANT", ParamIDs::formant);
    setupKnob (transpose, "TRANSPOSE", ParamIDs::transpose);
    for (auto* k : { &humanize, &flexTune })
    {
        k->slider.setSliderStyle (Slider::LinearHorizontal);
        k->slider.setTextBoxStyle (Slider::TextBoxRight, false, 58, 20);
        k->label.setJustificationType (Justification::centredLeft);
    }
    makeLabel (lblFormant, "FORMANTS PRESERVADOS");

    // ---- header readouts + graph
    makeLabel (lblIn, "INPUT", true); makeLabel (lblNote, "DETECTED NOTE", true);
    makeLabel (lblCents, "CENTS", true); makeLabel (lblOut, "OUTPUT", true);
    for (auto* l : { &valIn, &valNote, &valCents, &valOut })
    {
        makeLabel (*l, "--");
        l->setJustificationType (Justification::centred);
        l->setColour (Label::textColourId, AuraColours::text);
    }
    valNote.setColour (Label::textColourId, AuraColours::neonLight);
    for (auto* l : { &lblIn, &lblNote, &lblCents, &lblOut }) l->setJustificationType (Justification::centred);
    addAndMakeVisible (graph);
    addAndMakeVisible (inMeter);
    addAndMakeVisible (outMeter);

    // ---- keyboard
    addAndMakeVisible (keyboard);
    keyboard.onNoteClicked = [this] (int pc) { onKeyboardNote (pc); };
    setupToggle (midiButton, ParamIDs::midiTarget, midiAtt);
    midiButton.setTooltip ("Notas MIDI tocadas definem as notas-alvo");

    // ---- compact selectors: vocal range, reference, root and scale
    makeLabel (hdrRange, "FAIXA VOCAL", true);
    rangeBox.addItemList (rangeNames(), 1);
    addAndMakeVisible (rangeBox);
    rangeAtt = std::make_unique<ComboAtt> (ap, ParamIDs::range, rangeBox);

    makeLabel (hdrRef, "REFERÊNCIA", true);
    setupKnob (a4, "A4", ParamIDs::a4);
    a4.slider.setDoubleClickReturnValue (true, 440.0);

    makeLabel (hdrRoot, "NOTA RAIZ", true);
    rootBox.addItemList (noteNames(), 1);
    addAndMakeVisible (rootBox);
    rootAtt = std::make_unique<ComboAtt> (ap, ParamIDs::key, rootBox);

    makeLabel (hdrScale, "ESCALA", true);
    scaleBox.addItemList (scaleNames(), 1);
    addAndMakeVisible (scaleBox);
    scaleAtt = std::make_unique<ComboAtt> (ap, ParamIDs::scale, scaleBox);
    scaleBox.setTooltip ("Escolha a escala que limita as notas-alvo da correção.");
    scaleBox.setEnabled (true);
    rootBox.setEnabled (true);
    resetScaleButton.setEnabled (false);
    rootBox.setTooltip ("Nota raiz usada junto com a escala para definir as notas-alvo da correcao.");
    resetScaleButton.onClick = [this] { onResetScale(); };
    addAndMakeVisible (resetScaleButton);

    makeLabel (hdrAutoKey, "AUTO KEY", true);
    listenButton.setTooltip ("Analisa a voz natural em tempo real, sem correcao de pitch durante a escuta.");
    applyKeyButton.setTooltip ("Confirma e aplica a tonalidade detectada imediatamente, mesmo com o transporte tocando.");
    listenButton.onClick = [this] { onListenKey(); };
    applyKeyButton.onClick = [this] { onApplyKey(); };
    applyKeyButton.setEnabled (false);
    applyKeyButton.setVisible (true);
    addAndMakeVisible (listenButton);
    addAndMakeVisible (applyKeyButton);
    makeLabel (autoKeyResult, "--");
    autoKeyResult.setFont (Font (FontOptions (17.0f, Font::bold)));
    autoKeyResult.setColour (Label::textColourId, AuraColours::text);
    makeLabel (autoKeyInfo, "Clique em AUTO KEY e toque a musica / voz por alguns segundos.");
    autoKeyInfo.setJustificationType (Justification::topLeft);
    autoKeyInfo.setFont (Font (FontOptions (11.5f)));

    makeLabel (hdrCorrection, "AJUSTE DE AFINAÇÃO", true);
    makeLabel (hdrCharacter, "CORREÇÃO VOCAL", true);
    makeLabel (statusLabel, "");
    statusLabel.setJustificationType (Justification::centredRight);


    // FL Studio-friendly editor footprint; preserve the full layout aspect ratio.
    setResizable (true, true);
    setResizeLimits ((int) (baseW * 0.70f), (int) (baseH * 0.70f), (int) baseW, (int) baseH);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio (baseW / baseH);
    // Initial VST3 client area: 880 x 639 (scaled proportionally by resized()).
    // Compact horizontal footprint for the FL Studio plugin slot; full layout remains visible.
    setSize (880, 639);
    startTimerHz (30);
}

AutoTune007Editor::~AutoTune007Editor()
{
    stopTimer();
    if (listening) proc.stopKeyListening();
    setLookAndFeel (nullptr);
}

Label& AutoTune007Editor::makeLabel (Label& l, const String& text, bool header)
{
    l.setText (text, dontSendNotification);
    l.setJustificationType (Justification::centredLeft);
    if (header)
    {
        l.setColour (Label::textColourId, AuraColours::neonLight);
        l.setFont (Font (FontOptions (13.0f, Font::bold)));
    }
    addAndMakeVisible (l);
    return l;
}

void AutoTune007Editor::setupToggle (TextButton& b, const char* id, std::unique_ptr<ButtonAtt>& att)
{
    b.setClickingTogglesState (true);
    addAndMakeVisible (b);
    att = std::make_unique<ButtonAtt> (proc.apvts, id, b);
}

void AutoTune007Editor::setupKnob (Knob& k, const String& title, const char* paramId, bool small)
{
    auto& s = k.slider;
    s.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    s.setTextBoxStyle (Slider::TextBoxBelow, false, small ? 70 : 90, 20);
    s.setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
    addAndMakeVisible (s);
    k.label.setText (title, dontSendNotification);
    k.label.setJustificationType (Justification::centred);
    addAndMakeVisible (k.label);
    k.att = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, paramId, s);
}

void AutoTune007Editor::setParam (const String& id, float plainValue)
{
    if (auto* p = proc.apvts.getParameter (id))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (plainValue));
        p->endChangeGesture();
    }
}

float AutoTune007Editor::getParam (const char* id) const { return proc.apvts.getRawParameterValue (id)->load(); }

void AutoTune007Editor::loadPreset (int index)
{
    const auto& p = auraPresets[jlimit (0, (int) std::size (auraPresets) - 1, index)];
    setParam (ParamIDs::retune, p.speed);
    setParam (ParamIDs::transition, p.transition);
    setParam (ParamIDs::tolCents, p.tolCents);
    setParam (ParamIDs::tolTime, p.tolTime);
    setParam (ParamIDs::vibratoOn, p.vibOn);
    setParam (ParamIDs::vibrato, p.vibDepth);
    setParam (ParamIDs::humanize, p.humanize);
    setParam (ParamIDs::flexTune, p.flexTune);
    if (p.key >= 0) setParam (ParamIDs::key, (float) p.key);
    if (p.scale >= 0) setParam (ParamIDs::scale, (float) p.scale);
    presetBox.setTooltip (String (p.category) + " - " + p.reference + "\n" + p.description);
}

void AutoTune007Editor::onKeyboardNote (int pc)
{
    const int scale = (int) getParam (ParamIDs::scale);
    bool current = getParam (ParamIDs::note (pc).toRawUTF8()) > 0.5f;

    if (scale != kManualScaleIndex) // start the custom set from the notes currently in use
    {
        const int bits = proc.telemetry.maskBits.load();
        for (int i = 0; i < 12; ++i) setParam (ParamIDs::note (i), ((bits >> i) & 1) ? 1.0f : 0.0f);
        setParam (ParamIDs::scale, (float) kManualScaleIndex);
        current = (bits >> pc) & 1;
    }
    setParam (ParamIDs::note (pc), current ? 0.0f : 1.0f);
}

void AutoTune007Editor::onResetScale()
{
    for (int i = 0; i < 12; ++i) setParam (ParamIDs::note (i), 1.0f);
    setParam (ParamIDs::scale, 0.0f); // Major on the current root
}

void AutoTune007Editor::onListenKey()
{
    listening = ! listening;
    if (listening)
    {
        proc.startKeyListening();
        applyKeyButton.setEnabled (false);
        applyKeyButton.setVisible (true);
        autoKeyResult.setText ("Ouvindo...", dontSendNotification);
        autoKeyResult.setColour (Label::textColourId, AuraColours::text);
        autoKeyInfo.setText ("BYPASS ATIVO: Auto-Key ouvindo a voz natural, sem correcao de pitch.", dontSendNotification);
    }
    else
    {
        proc.stopKeyListening();
    }
    listenButton.setToggleState (listening, dontSendNotification);
    listenButton.setButtonText (listening ? "PARAR" : "AUTO KEY");
    applyKeyButton.setButtonText (listening ? "CONFIRMAR LIVE" : "CONFIRMAR");
    applyKeyButton.setVisible (true);
    updateKeyReadout();
}

void AutoTune007Editor::onApplyKey()
{
    const auto e = proc.getKeyEstimate();
    if (e.seconds < 3.0f)
    {
        autoKeyInfo.setText ("Amostra insuficiente. Analise pelo menos 3 segundos de voz.", dontSendNotification);
        return;
    }

    // A low-confidence estimate is still useful as a suggestion. Do not make
    // the confirmation button appear broken: apply it, but disclose uncertainty.
    setParam (ParamIDs::key, (float) e.key);
    setParam (ParamIDs::scale, (float) (e.scale == 1 ? 0 : 1));
    autoKeyInfo.setText (e.reliable ? "Tonalidade aplicada; correcao retomada em tempo real." :
                         "Tonalidade aplicada com baixa confianca; confira a escala. Correcao retomada.",
                         dontSendNotification);
    if (listening) onListenKey();
}

void AutoTune007Editor::updateKeyReadout()
{
    const auto e = proc.getKeyEstimate();
    const float mono = proc.getMonophonyRatio();
    applyKeyButton.setEnabled (e.seconds >= 3.0f);

    if (e.seconds < 1.0f)
    {
        if (listening) autoKeyInfo.setText ("Analisando... toque varias frases (ideal: voz isolada, 8 s ou mais).", dontSendNotification);
        return;
    }

    std::array<float, 12> h {};
    for (size_t i = 0; i < 12; ++i) h[i] = proc.telemetry.histogram[i].load();
    const int predominant = (int) std::distance (h.begin(), std::max_element (h.begin(), h.end()));

    const int pct = (int) std::lround (e.confidence * 100.0f);
    autoKeyResult.setText (keyName (e.key, e.scale) + "   " + String (pct) + "%", dontSendNotification);
    autoKeyResult.setColour (Label::textColourId, e.reliable ? AuraColours::neonLight : Colour (0xffffb454));

    String info;
    info << (e.reliable ? "Confianca boa." : "BAIXA CONFIANCA - resultado provavel, nao confirmado.")
         << "  Alternativa: " << keyName (e.altKey, e.altScale)
         << "\nNota predominante: " << noteNames()[predominant] << "   |   " << String (e.seconds, 1) << " s analisados";

    const auto r = proc.getRecentKeyEstimate();
    if (r.reliable && e.reliable && (r.key != e.key || r.scale != e.scale))
        info << "\nPossivel mudanca de tom: trecho recente em " << keyName (r.key, r.scale);
    if (mono < 0.5f)
        info << "\nAviso: acompanhamento / acordes / varias vozes - deteccao limitada.";
    autoKeyInfo.setText (info, dontSendNotification);
}

void AutoTune007Editor::timerCallback()
{
    auto& t = proc.telemetry;
    const bool bypassed = getParam (ParamIDs::bypass) > 0.5f;
    const bool corrOn = getParam (ParamIDs::correction) > 0.5f;
    const bool voiced = t.voiced.load();
    const int target = t.target.load();
    const float midi = t.midi.load();
    const float cents = t.cents.load();
    const int mask = t.maskBits.load();

    const float inPk = t.inPeak.exchange (0.0f), outPk = t.outPeak.exchange (0.0f);
    inMeter.setPeak (inPk);
    outMeter.setPeak (outPk);
    auto follow = [] (float& db, float peak) { const float d = Decibels::gainToDecibels (peak, -60.0f); db = d > db ? d : db - 1.0f; };
    follow (inDb, inPk); follow (outDb, outPk);
    valIn.setText (inDb <= -59.0f ? "-inf dB" : String (inDb, 1) + " dB", dontSendNotification);
    valOut.setText (outDb <= -59.0f ? "-inf dB" : String (outDb, 1) + " dB", dontSendNotification);

    const int sung = voiced ? (int) std::lround (midi) : -1;
    valNote.setText (noteWithOctave (sung), dontSendNotification);
    const float dev = voiced ? (midi - (float) (target >= 0 ? target : sung)) * 100.0f : 0.0f;
    valCents.setText (voiced ? (dev >= 0 ? "+" : "") + String (dev, 1) : "--", dontSendNotification);

    keyboard.setState (sung, voiced ? target : -1, mask, t.midiBits.load());
    graph.push (voiced, midi, midi + (bypassed ? 0.0f : cents / 100.0f), target, mask);

    bypassButton.setButtonText (bypassed ? "BYPASSED" : "BYPASS");
    correctionButton.setButtonText (listening ? "AUTO KEY · VOZ NATURAL" : (corrOn ? "CORRIGIR VOZ ON" : "CORRIGIR VOZ OFF"));
    correctionButton.setEnabled (! listening);
    vibratoButton.setButtonText (getParam (ParamIDs::vibratoOn) > 0.5f ? "VIBRATO ON" : "VIBRATO OFF");
    vibDepth.slider.setEnabled (getParam (ParamIDs::vibratoOn) > 0.5f);



    statusLabel.setText ("TRACKING " + String ((int) std::lround (t.clarity.load() * 100.0f)) + "%   |   LATENCIA "
                         + String (proc.getLatencySamples() * 1000.0 / jmax (1.0, proc.getSampleRate()), 1) + " ms",
                         dontSendNotification);

    if (listening && ++keyTick % 15 == 0) updateKeyReadout();
}

void AutoTune007Editor::paint (Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    g.setGradientFill (ColourGradient (Colour (0xff17111f), b.getCentreX(), 0.0f, AuraColours::background, b.getCentreX(), b.getBottom(), false));
    g.fillAll();

    const float s = getWidth() / baseW;
    g.setColour (AuraColours::panel);
    g.fillRect (Rectangle<float> (0, 0, b.getWidth(), 76 * s));
    g.setColour (AuraColours::neon.withAlpha (0.4f));
    g.fillRect (Rectangle<float> (0, 76 * s - 1.5f, b.getWidth(), 1.5f));

    for (auto r : panels)
    {
        g.setColour (AuraColours::panel.withAlpha (0.88f));
        g.fillRoundedRectangle (r, 10.0f * s);
        g.setColour (AuraColours::neon.withAlpha (0.2f));
        g.drawRoundedRectangle (r, 10.0f * s, 1.0f);
    }

    // logo
    Path m;
    const float lx = 18 * s, ly = 16 * s, lw = 52 * s, lh = 42 * s;
    m.startNewSubPath (lx, ly + lh); m.lineTo (lx + lw * 0.22f, ly); m.lineTo (lx + lw * 0.5f, ly + lh * 0.6f);
    m.lineTo (lx + lw * 0.78f, ly); m.lineTo (lx + lw, ly + lh);
    g.setGradientFill (ColourGradient (AuraColours::neonLight, lx, ly, AuraColours::neon, lx + lw, ly + lh, false));
    g.strokePath (m, PathStrokeType (7.0f * s, PathStrokeType::mitered, PathStrokeType::square));

    g.setFont (Font (FontOptions (25.0f * s, Font::bold)));
    g.setColour (AuraColours::text);
    g.drawText ("MIX AURA", Rectangle<float> (82 * s, 10 * s, 220 * s, 28 * s), Justification::centredLeft);
    g.setColour (AuraColours::neonLight);
    g.drawText ("AUTO TUNE", Rectangle<float> (82 * s, 36 * s, 220 * s, 28 * s), Justification::centredLeft);
}

void AutoTune007Editor::resized()
{
    const float s = getWidth() / baseW;
    auto R = [s] (float x, float y, float w, float h) { return Rectangle<float> (x * s, y * s, w * s, h * s); };
    auto I = [&R] (float x, float y, float w, float h) { return R (x, y, w, h).toNearestInt(); };
    auto knob = [&I] (Knob& k, float x, float y, float w, float h)
    {
        k.label.setBounds (I (x, y, w, 16));
        k.slider.setBounds (I (x + (w - h * 0.85f) * 0.5f, y + 16, h * 0.85f, h - 16));
    };

    panels.clear();

    // ---- top bar (0..76)
    prevPreset.setBounds (I (300, 20, 36, 36));
    presetBox.setBounds (I (340, 20, 270, 36));
    nextPreset.setBounds (I (614, 20, 36, 36));
    statusLabel.setBounds (I (930, 6, 290, 16));
    bypassButton.setBounds (I (1090, 26, 132, 34));

    // ---- left: correction (12..312, 88..612)
    panels.add (R (12, 88, 300, 524));
    hdrCorrection.setBounds (I (24, 94, 180, 20));
    linkButton.setBounds (I (216, 92, 80, 24));
    knob (speed, 18, 120, 144, 150);      knob (transition, 162, 120, 144, 150);
    knob (tolCents, 18, 282, 144, 150);   knob (tolTime, 162, 282, 144, 150);
    vibratoButton.setBounds (I (28, 450, 268, 32));
    vibDepth.label.setBounds (I (28, 496, 268, 16));
    vibDepth.slider.setBounds (I (24, 516, 276, 30));

    // ---- centre: readouts + graph (322..918)
    panels.add (R (322, 88, 596, 524));
    const float cx = 332, cw = 576;
    lblIn.setBounds (I (cx, 96, 110, 18));          valIn.setBounds (I (cx, 116, 110, 30));
    lblNote.setBounds (I (cx + 130, 96, 170, 18));  valNote.setBounds (I (cx + 130, 112, 170, 54));
    lblCents.setBounds (I (cx + 310, 96, 130, 18)); valCents.setBounds (I (cx + 310, 116, 130, 36));
    lblOut.setBounds (I (cx + cw - 110, 96, 110, 18)); valOut.setBounds (I (cx + cw - 110, 116, 110, 30));
    valNote.setFont (Font (FontOptions (46.0f * s, Font::bold)));
    valCents.setFont (Font (FontOptions (30.0f * s, Font::bold)));
    valIn.setFont (Font (FontOptions (18.0f * s, Font::bold)));
    valOut.setFont (Font (FontOptions (18.0f * s, Font::bold)));
    inMeter.setBounds (I (332, 176, 30, 428));
    outMeter.setBounds (I (878, 176, 30, 428));
    graph.setBounds (I (368, 176, 504, 428));

    // ---- right: output & formant (928..1228)
    panels.add (R (928, 88, 300, 524));
    hdrCharacter.setBounds (I (940, 94, 200, 20));
    correctionButton.setBounds (I (944, 120, 268, 34));
    humanize.label.setBounds (I (944, 178, 268, 18));
    humanize.slider.setBounds (I (944, 198, 268, 26));
    flexTune.label.setBounds (I (944, 242, 268, 18));
    flexTune.slider.setBounds (I (944, 262, 268, 26));
    knob (formant, 936, 300, 140, 120);
    knob (transpose, 1080, 300, 140, 120);

    // ---- keyboard row (12..1228, 622..752)
    panels.add (R (12, 622, 1216, 130));
    keyboard.setBounds (I (20, 630, 1060, 116));
    midiButton.setBounds (I (1092, 650, 126, 32));
    resetScaleButton.setBounds (I (1092, 694, 126, 32));
    resetScaleButton.setVisible (false);

    // ---- bottom (762..888)
    panels.add (R (12, 762, 250, 128));
    hdrRange.setBounds (I (22, 766, 220, 18));
    rangeBox.setBounds (I (22, 790, 230, 34));

    panels.add (R (270, 762, 130, 128));
    hdrRef.setBounds (I (280, 766, 110, 18));
    knob (a4, 278, 782, 114, 106);

    panels.add (R (408, 762, 320, 128));
    hdrRoot.setBounds (I (420, 770, 120, 18)); rootBox.setBounds (I (420, 792, 138, 34));
    hdrScale.setBounds (I (570, 770, 120, 18)); scaleBox.setBounds (I (570, 792, 146, 34));
    hdrRoot.setVisible (true); rootBox.setVisible (true);
    hdrScale.setVisible (true); scaleBox.setVisible (true);

    panels.add (R (736, 762, 492, 128));
    hdrAutoKey.setBounds (I (748, 766, 100, 18));
    listenButton.setBounds (I (1000, 766, 100, 24));
    applyKeyButton.setBounds (I (1108, 766, 108, 24));
    autoKeyResult.setBounds (I (748, 794, 468, 24));
    autoKeyInfo.setBounds (I (748, 818, 468, 68));
}

