#include "PluginEditor.h"
#include "BinaryData.h"

namespace
{
juce::Image loadFace() { return juce::ImageCache::getFromMemory (BinaryData::face_png, BinaryData::face_pngSize); }
juce::Image loadLogo() { return juce::ImageCache::getFromMemory (BinaryData::rbell_logo_png, BinaryData::rbell_logo_pngSize); }

constexpr int W = 1000, H = 770;     // top part (gate) is 1000 x 610, the effects row sits under it
constexpr int topH = 610;
}

RKostEditor::RKostEditor (RKostProcessor& p)
    : AudioProcessorEditor (&p), proc (p),
      face (loadFace()),
      grid (p.apvts),
      envView (p.apvts),
      presetBar (p.apvts,
                 [this] (int i) { loadPreset (i); },
                 [this] { return matchingPreset(); }),
      logoLink (loadLogo(), "https://soundcloud.com/rbellmusic")
{
    setLookAndFeel (&lnf);

    addAndMakeVisible (face);
    addAndMakeVisible (grid);
    addAndMakeVisible (envView);
    addAndMakeVisible (presetBar);
    addAndMakeVisible (logoLink);
    presetBar.setTooltip ("Presets: arrows step through them, click for the list");

    rateBox.addItemList (rateNames(), 1);
    rateBox.setTooltip ("Step length, synced to the host tempo (T = triplet)");
    addAndMakeVisible (rateBox);
    rateAttach = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (p.apvts, ids::rate, rateBox);
    rateLabel.setText ("RATE", juce::dontSendNotification);
    rateLabel.setJustificationType (juce::Justification::centred);
    rateLabel.setFont (theme::font (12.0f, true));
    rateLabel.setColour (juce::Label::textColourId, theme::textDim);
    addAndMakeVisible (rateLabel);

    addKnob (steps,   ids::numSteps, "STEPS",   "How many steps the pattern loops over (1-32)");
    addKnob (length,  ids::length,   "LENGTH",  "How long the gate stays open in each step, before the release starts");
    addKnob (swing,   ids::swing,    "SWING",   "Delays every second step (100% = triplet shuffle)");
    addKnob (depth,   ids::depth,    "DEPTH",   "How far the gate closes (100% = full silence between steps)");
    addKnob (attack,  ids::attack,   "ATTACK",  "Fade-in time of each step");
    addKnob (decay,   ids::decay,    "DECAY",   "Time to fall from the peak to the sustain level");
    addKnob (sustain, ids::sustain,  "SUSTAIN", "Level held while the step is open (100% = no decay)");
    addKnob (release, ids::release,  "RELEASE", "Fade-out time after the step closes");
    addKnob (stereo,  ids::stereo,   "STEREO",  "Right channel runs behind the left by up to one step (ping-pong gate)");
    addKnob (mix,     ids::mix,      "MIX",     "Dry / gated balance");
    addKnob (output,  ids::output,   "OUTPUT",  "Output level");

    tieButton.setClickingTogglesState (true);
    tieButton.setTooltip ("Tie: neighbouring open steps merge into one long note (no retrigger)");
    tieAttach = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, ids::tie, tieButton);
    addAndMakeVisible (tieButton);

    bypassButton.setClickingTogglesState (true);
    bypassAttach = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, ids::bypass, bypassButton);
    addAndMakeVisible (bypassButton);

    int k = 0;
    for (auto* b : { &toolRandom, &toolInvert, &toolLeft, &toolRight, &toolClear })
    {
        const int which = k++;
        b->onClick = [this, which] { patternTool (which); };
        addAndMakeVisible (*b);
    }
    toolRandom.setTooltip ("Roll a new pattern (downbeats more likely)");
    toolInvert.setTooltip ("Swap open and closed steps");
    toolLeft.setTooltip ("Shift the pattern one step earlier");
    toolRight.setTooltip ("Shift the pattern one step later");
    toolClear.setTooltip ("Close every step");

    using KS = FxModule::KnobSpec;
    formantFx = std::make_unique<FxModule> (p.apvts, "FORMANT", ids::formantOn, std::initializer_list<KS> {
        { ids::vowel, "VOWEL", "Vowel: A, E, I, O, U (in between = morph)" },
        { ids::formantSweep, "SWEEP", "How far each gate step moves the vowel: the gate 'talks'" },
        { ids::formantMix, "MIX", "Dry / formant balance" } }, "the mouth makes the vowel's shape");
    phaserFx = std::make_unique<FxModule> (p.apvts, "PHASER", ids::phaserOn, std::initializer_list<KS> {
        { ids::phaserRate, "RATE", "Sweep speed" },
        { ids::phaserDepth, "DEPTH", "Sweep width" },
        { ids::phaserFeedback, "FDBK", "Feedback: sharper, whistling notches" },
        { ids::phaserMix, "MIX", "Dry / phaser balance" } }, "hypnotic spiral eyes");
    flangerFx = std::make_unique<FxModule> (p.apvts, "FLANGER", ids::flangerOn, std::initializer_list<KS> {
        { ids::flangerRate, "RATE", "Sweep speed" },
        { ids::flangerDepth, "DEPTH", "Sweep width" },
        { ids::flangerFeedback, "FDBK", "Feedback: more metallic 'jet'" },
        { ids::flangerMix, "MIX", "Dry / flanger balance" } }, "comb stripes and a sliding double image");
    delayFx = std::make_unique<FxModule> (p.apvts, "DELAY", ids::delayOn, std::initializer_list<KS> {
        { ids::delayTime, "TIME", "Echo time, synced to the host tempo" },
        { ids::delayFeedback, "FDBK", "How many echoes" },
        { ids::delayMix, "MIX", "Echo level" } }, "echoes of the head bounce left and right");
    reverbFx = std::make_unique<FxModule> (p.apvts, "REVERB", ids::reverbOn, std::initializer_list<KS> {
        { ids::reverbSize, "SIZE", "Room size and decay time" },
        { ids::reverbTone, "TONE", "Dark to bright" },
        { ids::reverbMix, "MIX", "Reverb level" } }, "a glowing haze around the face");
    for (auto* m : { formantFx.get(), phaserFx.get(), flangerFx.get(), delayFx.get(), reverbFx.get() })
        addAndMakeVisible (*m);

    sizeButton.setTooltip ("Plugin size (you can also drag the bottom-right corner)");
    sizeButton.onClick = [this] { showSizeMenu(); };
    addAndMakeVisible (sizeButton);

    // resizable, keeping the shape; the size is saved with the project
    // (read the saved size first: setResizeLimits resizes the window, which would overwrite it)
    const double saved = juce::jlimit (0.6, 2.0, (double) p.apvts.state.getProperty ("uiScale", 1.0));
    setResizable (true, true);
    setResizeLimits (juce::roundToInt (W * 0.6), juce::roundToInt (H * 0.6), W * 2, H * 2);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) W / (double) H);
    setSize (juce::roundToInt (W * saved), juce::roundToInt (H * saved));
    startTimerHz (60);
}

RKostEditor::~RKostEditor() { setLookAndFeel (nullptr); }

void RKostEditor::addKnob (Knob& k, const char* paramId, const juce::String& name, const juce::String& tip)
{
    k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 16);
    k.slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    k.slider.setTooltip (tip);
    addAndMakeVisible (k.slider);
    k.attach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, paramId, k.slider);
    k.label.setText (name, juce::dontSendNotification);
    k.label.setJustificationType (juce::Justification::centred);
    k.label.setFont (theme::font (12.0f, true));
    k.label.setColour (juce::Label::textColourId, theme::textDim);
    addAndMakeVisible (k.label);
}

void RKostEditor::placeKnob (Knob& k, juce::Rectangle<int> r)
{
    k.label.setBounds (r.removeFromTop (16));
    k.slider.setBounds (r);
}

float RKostEditor::scale() const { return (float) getWidth() / (float) W; }

void RKostEditor::showSizeMenu()
{
    juce::PopupMenu menu;
    const int current = juce::roundToInt (scale() * 100.0f);
    for (int pct : { 75, 100, 125, 150, 175, 200 })
        menu.addItem (pct, juce::String (pct) + "%", true, std::abs (current - pct) <= 1);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&sizeButton),
        [safe = juce::Component::SafePointer<RKostEditor> (this)] (int pct)
        {
            if (safe != nullptr && pct > 0)
                safe->setSize (juce::roundToInt (W * pct / 100.0), juce::roundToInt (H * pct / 100.0));
        });
}

void RKostEditor::paint (juce::Graphics& g)
{
    using namespace juce;
    g.fillAll (theme::bg);
    g.addTransform (AffineTransform::scale (scale()));   // everything below is drawn at 100% coordinates

    auto section = [&] (Rectangle<int> r, const String& title)
    {
        g.setColour (theme::panel);
        g.fillRoundedRectangle (r.toFloat(), 10.0f);
        g.setColour (theme::lime.withAlpha (0.12f));
        g.drawRoundedRectangle (r.toFloat().reduced (0.5f), 10.0f, 1.0f);
        g.setColour (theme::teal);
        g.setFont (theme::font (12.0f, true));
        g.drawText (title, r.reduced (12, 6).removeFromTop (16), Justification::topLeft);
    };
    section (patternArea, "PATTERN");
    section (rhythmArea,  "RHYTHM");
    section (envArea,     "ENVELOPE");
    section (outArea,     "OUTPUT");

    // title
    auto title = Rectangle<int> (faceArea.getRight() + 20, 18, 220, 52);
    g.setGradientFill (ColourGradient (theme::lime, (float) title.getX(), 0.0f, theme::teal, (float) title.getRight(), 0.0f, false));
    g.setFont (theme::font (38.0f, true));
    g.drawText ("R-KOST", title.removeFromTop (38), Justification::centredLeft);
    g.setColour (theme::textDim);
    g.setFont (theme::font (11.0f));
    g.drawText ("TRANCE GATE  by R-Bell", title, Justification::topLeft);
}

void RKostEditor::resized()
{
    // Layout happens at 100% (W x H); every control is then scaled by the same factor.
    auto r = juce::Rectangle<int> (0, 0, W, topH).reduced (18);
    faceArea = r.removeFromLeft (406);
    face.setBounds (faceArea.withSizeKeepingCentre (406, juce::roundToInt (406.0f * 459.0f / 328.0f)).constrainedWithin (faceArea));
    r.removeFromLeft (20);

    auto header = r.removeFromTop (58);
    sizeButton.setBounds (header.removeFromRight (56).withSizeKeepingCentre (56, 30));
    header.removeFromRight (8);
    bypassButton.setBounds (header.removeFromRight (80).withSizeKeepingCentre (80, 30));
    header.removeFromRight (12);
    presetBar.setBounds (header.removeFromRight (230).withSizeKeepingCentre (230, 46));
    r.removeFromTop (10);

    patternArea = r.removeFromTop (128);
    {
        auto a = patternArea.reduced (12, 8);
        auto tools = a.removeFromTop (22);
        tools.removeFromLeft (80);
        for (auto* b : { &toolClear, &toolRight, &toolLeft, &toolInvert, &toolRandom })
        {
            b->setBounds (tools.removeFromRight (b == &toolLeft || b == &toolRight ? 36 : 66));
            tools.removeFromRight (6);
        }
        a.removeFromTop (8);
        grid.setBounds (a);
    }
    r.removeFromTop (10);

    rhythmArea = r.removeFromTop (124);
    {
        auto a = rhythmArea.reduced (12, 8);
        a.removeFromTop (14);
        const int w = a.getWidth() / 5;
        auto rateCol = a.removeFromLeft (w);
        rateLabel.setBounds (rateCol.removeFromTop (16));
        rateBox.setBounds (rateCol.withSizeKeepingCentre (w - 16, 30));
        for (auto* k : { &steps, &length, &swing, &depth })
            placeKnob (*k, a.removeFromLeft (w));
    }
    r.removeFromTop (10);

    outArea = r.removeFromBottom (110);
    r.removeFromBottom (10);
    envArea = r;
    {
        auto a = envArea.reduced (12, 8);
        a.removeFromTop (14);
        envView.setBounds (a.removeFromLeft (190).reduced (0, 4));
        a.removeFromLeft (8);
        auto tieCol = a.removeFromRight (56);
        tieButton.setBounds (tieCol.withSizeKeepingCentre (52, 28));
        const int w = a.getWidth() / 4;
        for (auto* k : { &attack, &decay, &sustain, &release })
            placeKnob (*k, a.removeFromLeft (w));
    }
    {
        auto a = outArea.reduced (12, 8);
        a.removeFromTop (14);
        const int w = a.getWidth() / 5;
        for (auto* k : { &stereo, &mix, &output })
            placeKnob (*k, a.removeFromLeft (w));
        logoLink.setBounds (a.withSizeKeepingCentre (juce::jmin (a.getWidth(), 190), 74));
    }

    // effects row: formant, phaser, flanger (4 knobs) are wider than delay and reverb (3 knobs)
    {
        auto fxRow = juce::Rectangle<int> (18, topH - 4, W - 36, H - topH - 14);
        const int gap = 10;
        const int unit = (fxRow.getWidth() - gap * 4) / (3 + 4 + 4 + 3 + 3);
        for (auto [m, units] : { std::pair (formantFx.get(), 3), std::pair (phaserFx.get(), 4), std::pair (flangerFx.get(), 4),
                                 std::pair (delayFx.get(), 3), std::pair (reverbFx.get(), 3) })
        {
            m->setBounds (m == reverbFx.get() ? fxRow : fxRow.removeFromLeft (unit * units));
            fxRow.removeFromLeft (gap);
        }
    }

    const float k = scale();
    for (auto* child : getChildren())
        if (dynamic_cast<juce::ResizableCornerComponent*> (child) == nullptr)
            child->setTransform (juce::AffineTransform::scale (k));
    sizeButton.setButtonText (juce::String (juce::roundToInt (k * 100.0f)) + "%");
    proc.apvts.state.setProperty ("uiScale", (double) k, nullptr);
}

void RKostEditor::timerCallback()
{
    // mouth: opens fast with the gate, closes a little slower so it reads as "talking"
    const bool bypassed = proc.apvts.getRawParameterValue (ids::bypass)->load() > 0.5f;
    const float target = bypassed ? 0.0f : proc.uiEnv.load (std::memory_order_relaxed);
    mouth += (target - mouth) * (target > mouth ? 0.75f : 0.45f);
    face.setOpen (mouth);

    grid.setPlayingStep (proc.uiStep.load (std::memory_order_relaxed));
    grid.repaint();
    envView.setBpm (proc.uiBpm.load (std::memory_order_relaxed));
    envView.setLevel (mouth);
    envView.repaint();
    if (++slowTick % 6 == 0) presetBar.refresh();

    envHistory[(size_t) envPos] = bypassed ? 0.0f : target;
    envPos = (envPos + 1) % (int) envHistory.size();
    updateFaceFx();
}

void RKostEditor::updateFaceFx()
{
    auto v = [this] (const char* id) { return proc.apvts.getRawParameterValue (id)->load(); };
    const bool bypassed = v (ids::bypass) > 0.5f;
    FaceView::Fx f;
    f.time = (float) (juce::Time::getMillisecondCounterHiRes() * 0.001);
    if (! bypassed)
    {
        if (v (ids::formantOn) > 0.5f) { f.formant = 0.4f + 0.6f * v (ids::formantMix); f.vowel = proc.uiVowel.load(); }
        if (v (ids::phaserOn) > 0.5f)  { f.phaser = 0.5f + 0.5f * v (ids::phaserMix) * v (ids::phaserDepth); f.phaserPhase = proc.uiPhaserLfo.load(); }
        if (v (ids::flangerOn) > 0.5f) { f.flanger = 0.4f + 0.6f * v (ids::flangerMix) * v (ids::flangerDepth); f.flangerPhase = proc.uiFlangerLfo.load(); }
        if (v (ids::reverbOn) > 0.5f)  { f.reverb = 0.3f + 0.7f * v (ids::reverbMix); f.reverbSize = v (ids::reverbSize); }
        if (v (ids::delayOn) > 0.5f)
        {
            // echo k shows the gate as it was k delay-times ago, fainter with every bounce
            const double bpm = juce::jmax (20.0, proc.uiBpm.load());
            const double delaySec = rkost::FxParams::delayBeats ((int) v (ids::delayTime)) * 60.0 / bpm;
            const float amount = 0.35f + 0.65f * v (ids::delayMix), fb = v (ids::delayFeedback);
            float level = amount;
            for (int k = 1; k <= (int) f.echoes.size(); ++k)
            {
                const int back = juce::jmin ((int) envHistory.size() - 1, juce::roundToInt (k * delaySec * 60.0));
                const int idx = (envPos - 1 - back + (int) envHistory.size() * 2) % (int) envHistory.size();
                f.echoes[(size_t) k - 1] = level * (0.25f + 0.75f * envHistory[(size_t) idx]);
                level *= juce::jmax (0.15f, fb);
            }
        }
    }
    for (auto* m : { formantFx.get(), phaserFx.get(), flangerFx.get(), delayFx.get(), reverbFx.get() })
        m->refresh();
    face.setFx (f);
}

void RKostEditor::loadPreset (int index) { proc.setCurrentProgram (index); }

int RKostEditor::matchingPreset() const
{
    const auto& list = factoryPresets();
    const int cur = proc.currentPresetUi.load();
    if (! juce::isPositiveAndBelow (cur, (int) list.size())) return -1;
    const auto& pr = list[(size_t) cur];
    auto val = [this] (const juce::String& id) { return proc.apvts.getRawParameterValue (id)->load(); };
    auto near = [] (float a, float b) { return std::abs (a - b) <= 0.001f + 0.002f * std::abs (b); };

    const int n = juce::jlimit (1, rkost::maxSteps, (int) std::strlen (pr.pattern));
    if ((int) val (ids::numSteps) != n) return -1;
    for (int i = 0; i < n; ++i)
        if ((val (ids::step (i)) > 0.5f) != (pr.pattern[i] == 'x')) return -1;
    if ((int) val (ids::rate) != pr.rate) return -1;
    if (! near (val (ids::length), pr.length) || ! near (val (ids::attack), pr.attackMs) || ! near (val (ids::decay), pr.decayMs)
        || ! near (val (ids::sustain), pr.sustain) || ! near (val (ids::release), pr.releaseMs) || ! near (val (ids::depth), pr.depth)
        || ! near (val (ids::swing), pr.swing) || ! near (val (ids::stereo), pr.stereo) || ! near (val (ids::mix), pr.mix)
        || (val (ids::tie) > 0.5f) != pr.tie)
        return -1;
    return cur;
}

void RKostEditor::patternTool (int which)
{
    const int n = (int) proc.apvts.getRawParameterValue (ids::numSteps)->load();
    std::array<bool, rkost::maxSteps> s {};
    for (int i = 0; i < rkost::maxSteps; ++i) s[(size_t) i] = proc.apvts.getRawParameterValue (ids::step (i))->load() > 0.5f;
    auto next = s;
    auto& rnd = juce::Random::getSystemRandom();

    for (int i = 0; i < n; ++i)
    {
        switch (which)
        {
            case 0: next[(size_t) i] = i == 0 || rnd.nextFloat() < (i % 4 == 0 ? 0.85f : 0.55f); break;
            case 1: next[(size_t) i] = ! s[(size_t) i]; break;
            case 2: next[(size_t) i] = s[(size_t) ((i + 1) % n)]; break;
            case 3: next[(size_t) i] = s[(size_t) ((i + n - 1) % n)]; break;
            case 4: next[(size_t) i] = false; break;
            default: break;
        }
    }
    for (int i = 0; i < n; ++i)
        if (next[(size_t) i] != s[(size_t) i])
            if (auto* p = proc.apvts.getParameter (ids::step (i)))
            {
                p->beginChangeGesture();
                p->setValueNotifyingHost (next[(size_t) i] ? 1.0f : 0.0f);
                p->endChangeGesture();
            }
}
