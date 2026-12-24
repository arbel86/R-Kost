// R-Kost — parameter IDs and layout.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "DSP/GateEngine.h"
#include "DSP/FxEngine.h"

namespace ids
{
inline constexpr const char* rate      = "rate";
inline constexpr const char* numSteps  = "numSteps";
inline constexpr const char* length    = "length";
inline constexpr const char* attack    = "attack";
inline constexpr const char* decay     = "decay";
inline constexpr const char* sustain   = "sustain";
inline constexpr const char* release   = "release";
inline constexpr const char* depth     = "depth";
inline constexpr const char* swing     = "swing";
inline constexpr const char* tie       = "tie";
inline constexpr const char* stereo    = "stereo";
inline constexpr const char* mix       = "mix";
inline constexpr const char* output    = "output";
inline constexpr const char* bypass    = "bypass";

// effects
inline constexpr const char* formantOn = "formantOn";  inline constexpr const char* vowel = "vowel";
inline constexpr const char* formantSweep = "formantSweep"; inline constexpr const char* formantMix = "formantMix";
inline constexpr const char* phaserOn = "phaserOn";    inline constexpr const char* phaserRate = "phaserRate";
inline constexpr const char* phaserDepth = "phaserDepth"; inline constexpr const char* phaserFeedback = "phaserFeedback";
inline constexpr const char* phaserMix = "phaserMix";
inline constexpr const char* flangerOn = "flangerOn";  inline constexpr const char* flangerRate = "flangerRate";
inline constexpr const char* flangerDepth = "flangerDepth"; inline constexpr const char* flangerFeedback = "flangerFeedback";
inline constexpr const char* flangerMix = "flangerMix";
inline constexpr const char* delayOn = "delayOn";      inline constexpr const char* delayTime = "delayTime";
inline constexpr const char* delayFeedback = "delayFeedback"; inline constexpr const char* delayMix = "delayMix";
inline constexpr const char* reverbOn = "reverbOn";    inline constexpr const char* reverbSize = "reverbSize";
inline constexpr const char* reverbTone = "reverbTone"; inline constexpr const char* reverbMix = "reverbMix";

// "step1" .. "step32"
inline juce::String step (int index0) { return "step" + juce::String (index0 + 1); }
}

inline const juce::StringArray& rateNames()
{
    static const juce::StringArray n { "1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32" };
    return n;
}

inline const juce::StringArray& delayTimeNames()
{
    static const juce::StringArray n { "1/16", "1/8T", "1/8", "3/16", "1/4T", "1/4", "3/8", "1/2" };
    return n;
}

inline const juce::StringArray& vowelNames()
{
    static const juce::StringArray n { "A", "E", "I", "O", "U" };
    return n;
}

inline juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    using namespace juce;
    using APF = AudioParameterFloat;
    using APB = AudioParameterBool;
    using APC = AudioParameterChoice;
    using API = AudioParameterInt;

    auto pid = [] (const char* id) { return ParameterID { id, 1 }; };
    auto pct = AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v * 100.0f)) + " %"; });
    auto ms  = AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int)
        { return v < 10.0f ? String (v, 1) + " ms" : (v < 1000.0f ? String (roundToInt (v)) + " ms" : String (v / 1000.0f, 2) + " s"); });
    auto db  = AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (v, 1) + " dB"; });

    auto msRange = [] (float lo, float hi, float centre)
    {
        NormalisableRange<float> r (lo, hi);
        r.setSkewForCentre (centre);
        return r;
    };

    const rkost::GateParams d;
    AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add (std::make_unique<APC> (pid (ids::rate), "Rate", rateNames(), d.rate));
    layout.add (std::make_unique<API> (pid (ids::numSteps), "Steps", 1, rkost::maxSteps, d.numSteps));
    layout.add (std::make_unique<APF> (pid (ids::length),  "Length",  NormalisableRange<float> (0.05f, 1.0f), d.length, pct));
    layout.add (std::make_unique<APF> (pid (ids::attack),  "Attack",  msRange (0.0f, 1000.0f, 60.0f),  d.attackMs, ms));
    layout.add (std::make_unique<APF> (pid (ids::decay),   "Decay",   msRange (1.0f, 2000.0f, 150.0f), d.decayMs, ms));
    layout.add (std::make_unique<APF> (pid (ids::sustain), "Sustain", NormalisableRange<float> (0.0f, 1.0f), d.sustain, pct));
    layout.add (std::make_unique<APF> (pid (ids::release), "Release", msRange (1.0f, 2000.0f, 120.0f), d.releaseMs, ms));
    layout.add (std::make_unique<APF> (pid (ids::depth),   "Depth",   NormalisableRange<float> (0.0f, 1.0f), d.depth, pct));
    layout.add (std::make_unique<APF> (pid (ids::swing),   "Swing",   NormalisableRange<float> (0.0f, 1.0f), d.swing, pct));
    layout.add (std::make_unique<APB> (pid (ids::tie),     "Tie", d.tie));
    layout.add (std::make_unique<APF> (pid (ids::stereo),  "Stereo",  NormalisableRange<float> (0.0f, 1.0f), d.stereo, pct));
    layout.add (std::make_unique<APF> (pid (ids::mix),     "Mix",     NormalisableRange<float> (0.0f, 1.0f), d.mix, pct));
    layout.add (std::make_unique<APF> (pid (ids::output),  "Output",  NormalisableRange<float> (-24.0f, 12.0f), 0.0f, db));
    layout.add (std::make_unique<APB> (pid (ids::bypass),  "Bypass", false));

    // ---- effects (all off by default) ----
    const rkost::FxParams f;
    auto hz = AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (v, v < 1.0f ? 2 : 1) + " Hz"; });
    auto vowelAttr = AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int)
    {
        const int i = jlimit (0, 4, roundToInt (v));
        return std::abs (v - (float) i) < 0.08f ? vowelNames()[i] : vowelNames()[jmin (3, (int) v)] + ">" + vowelNames()[jmin (4, (int) v + 1)];
    });
    auto rateRange = [] (float lo, float hi, float centre) { NormalisableRange<float> r (lo, hi); r.setSkewForCentre (centre); return r; };

    layout.add (std::make_unique<APB> (pid (ids::formantOn), "Formant On", f.formantOn));
    layout.add (std::make_unique<APF> (pid (ids::vowel), "Formant Vowel", NormalisableRange<float> (0.0f, 4.0f), f.vowel, vowelAttr));
    layout.add (std::make_unique<APF> (pid (ids::formantSweep), "Formant Sweep", NormalisableRange<float> (0.0f, 1.0f), f.formantSweep, pct));
    layout.add (std::make_unique<APF> (pid (ids::formantMix), "Formant Mix", NormalisableRange<float> (0.0f, 1.0f), f.formantMix, pct));

    layout.add (std::make_unique<APB> (pid (ids::phaserOn), "Phaser On", f.phaserOn));
    layout.add (std::make_unique<APF> (pid (ids::phaserRate), "Phaser Rate", rateRange (0.02f, 8.0f, 0.5f), f.phaserRate, hz));
    layout.add (std::make_unique<APF> (pid (ids::phaserDepth), "Phaser Depth", NormalisableRange<float> (0.0f, 1.0f), f.phaserDepth, pct));
    layout.add (std::make_unique<APF> (pid (ids::phaserFeedback), "Phaser Feedback", NormalisableRange<float> (0.0f, 0.9f), f.phaserFeedback, pct));
    layout.add (std::make_unique<APF> (pid (ids::phaserMix), "Phaser Mix", NormalisableRange<float> (0.0f, 1.0f), f.phaserMix, pct));

    layout.add (std::make_unique<APB> (pid (ids::flangerOn), "Flanger On", f.flangerOn));
    layout.add (std::make_unique<APF> (pid (ids::flangerRate), "Flanger Rate", rateRange (0.02f, 5.0f, 0.3f), f.flangerRate, hz));
    layout.add (std::make_unique<APF> (pid (ids::flangerDepth), "Flanger Depth", NormalisableRange<float> (0.0f, 1.0f), f.flangerDepth, pct));
    layout.add (std::make_unique<APF> (pid (ids::flangerFeedback), "Flanger Feedback", NormalisableRange<float> (0.0f, 0.9f), f.flangerFeedback, pct));
    layout.add (std::make_unique<APF> (pid (ids::flangerMix), "Flanger Mix", NormalisableRange<float> (0.0f, 1.0f), f.flangerMix, pct));

    layout.add (std::make_unique<APB> (pid (ids::delayOn), "Delay On", f.delayOn));
    layout.add (std::make_unique<APC> (pid (ids::delayTime), "Delay Time", delayTimeNames(), f.delayTime));
    layout.add (std::make_unique<APF> (pid (ids::delayFeedback), "Delay Feedback", NormalisableRange<float> (0.0f, 0.9f), f.delayFeedback, pct));
    layout.add (std::make_unique<APF> (pid (ids::delayMix), "Delay Mix", NormalisableRange<float> (0.0f, 1.0f), f.delayMix, pct));

    layout.add (std::make_unique<APB> (pid (ids::reverbOn), "Reverb On", f.reverbOn));
    layout.add (std::make_unique<APF> (pid (ids::reverbSize), "Reverb Size", NormalisableRange<float> (0.0f, 1.0f), f.reverbSize, pct));
    layout.add (std::make_unique<APF> (pid (ids::reverbTone), "Reverb Tone", NormalisableRange<float> (0.0f, 1.0f), f.reverbTone, pct));
    layout.add (std::make_unique<APF> (pid (ids::reverbMix), "Reverb Mix", NormalisableRange<float> (0.0f, 1.0f), f.reverbMix, pct));

    // default pattern: R-Squelch's "Gallop"
    const char* gallop = "x.xxx.xxx.xxx.x.";
    for (int i = 0; i < rkost::maxSteps; ++i)
        layout.add (std::make_unique<APB> (ParameterID { ids::step (i), 1 }, "Step " + String (i + 1), gallop[i % 16] == 'x'));

    return layout;
}
