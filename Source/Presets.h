// R-Kost — factory presets.
//
// "R-SQUELCH" bank: the 11 gate patterns from R-Squelch's gate pattern picker (Source/UI/FxModules.h),
// copied step for step, at R-Squelch's gate defaults (1/16, length 70%, depth 100%) with a very fast
// ADSR that matches R-Squelch's 1.5 ms smoothing.
// The other banks are new for R-Kost.
#pragma once

#include "Parameters.h"

struct GatePreset
{
    const char* name;
    const char* bank;
    const char* pattern;     // 'x' = open; its length sets the step count (1..32)
    int   rate      = 3;     // 0 1/4  1 1/8  2 1/8T  3 1/16  4 1/16T  5 1/32
    float length    = 0.7f;
    float attackMs  = 1.5f;
    float decayMs   = 120.0f;
    float sustain   = 1.0f;
    float releaseMs = 1.5f;
    float depth     = 1.0f;
    float swing     = 0.0f;
    bool  tie       = false;
    float stereo    = 0.0f;
    float mix       = 1.0f;
};

inline const std::vector<GatePreset>& factoryPresets()
{
    static const std::vector<GatePreset> p {
        // ---- R-SQUELCH (exact patterns) ----
        { "Gallop",   "R-SQUELCH", "x.xxx.xxx.xxx.x." },
        { "Full",     "R-SQUELCH", "xxxxxxxxxxxxxxxx" },
        { "Trance",   "R-SQUELCH", "x.x.x.x.x.x.x.x." },
        { "Offbeat",  "R-SQUELCH", ".x.x.x.x.x.x.x.x" },
        { "Rolling",  "R-SQUELCH", "xxx.xxx.xxx.xxx." },
        { "Psy Gate", "R-SQUELCH", "x.xxx.xx.xxx.xxx" },
        { "Stutter",  "R-SQUELCH", "xxxx..x.xxxx..x." },
        { "Broken",   "R-SQUELCH", "x..x..x.x..x..x." },
        { "Morse",    "R-SQUELCH", "xx.x.xx..x.xx.x." },
        { "Half",     "R-SQUELCH", "xxxxxxxx........" },
        { "Build",    "R-SQUELCH", "x...x...x.x.xxxx" },

        // ---- Classic trance ----
        //  name                 bank       pattern                              rate len   A      D      S     R      depth swing tie    stereo mix
        { "16th Chop",          "Trance",  "xxxxxxxxxxxxxxxx",                   3, 0.5f,  1.0f,  120.0f, 1.0f, 12.0f },
        { "Uplifting",          "Trance",  "xx.x.xx.xx.x.xx.",                   3, 0.65f, 2.0f,  120.0f, 1.0f, 15.0f },
        { "Anthem Bounce",      "Trance",  "x.xxx.xxx.xxx.xxx.xx.xx.x.x.xxxx",   3, 0.6f,  2.0f,  120.0f, 1.0f, 10.0f, 1.0f, 0.0f, true },
        { "Triplet Gate",       "Trance",  "xx.xx.xx.xx.",                       4, 0.6f,  1.0f,  120.0f, 1.0f, 10.0f },
        { "Dotted Pulse",       "Trance",  "x..x..x..x..x.x.",                   3, 0.9f,  1.0f,  160.0f, 0.4f, 40.0f },
        { "Halftime Gallop",    "Trance",  "x.xxx.xxx.xxx.x.",                   1, 0.6f,  2.0f,  120.0f, 1.0f, 20.0f },

        // ---- Groove ----
        { "Swing Shuffle",      "Groove",  "xxxxxxxxxxxxxxxx",                   3, 0.55f, 1.0f,  120.0f, 1.0f, 10.0f, 1.0f, 0.6f },
        { "Tresillo Pluck",     "Groove",  "x..x..x...x..x..",                   3, 1.0f,  1.0f,  140.0f, 0.0f, 60.0f },
        { "Offbeat Pluck",      "Groove",  ".x.x.x.x.x.x.x.x",                   3, 1.0f,  1.0f,  90.0f,  0.0f, 40.0f },
        { "Stereo Ping-Pong",   "Groove",  "x.x.x.x.x.x.x.x.",                   3, 0.8f,  1.0f,  120.0f, 1.0f, 10.0f, 1.0f, 0.0f, false, 1.0f },

        // ---- Pump & swell ----
        { "Sidechain Pump",     "Pump",    "xxxx",                               0, 0.9f,  180.0f, 50.0f, 1.0f, 40.0f, 0.9f },
        { "Eighth Pump",        "Pump",    "xxxxxxxx",                           1, 0.85f, 90.0f,  50.0f, 1.0f, 25.0f, 0.85f },
        { "Pad Swell",          "Pump",    "x.x.x.x.x.x.x.x.",                   1, 0.8f,  120.0f, 200.0f, 0.7f, 250.0f, 0.9f },
        { "Tidal",              "Pump",    "xxxxxxxx",                           1, 0.5f,  90.0f,  50.0f, 1.0f, 140.0f, 0.8f },

        // ---- FX ----
        { "Glitch 32nds",       "FX",      "xxxx.x.xx..xxx.xxxxxxxxx.x.x.x.x",   5, 0.6f,  0.5f,  60.0f,  1.0f, 4.0f },
        { "Riser Build",        "FX",      "x.......x...x...x.x.x.x.xxxxxxxx",   3, 0.6f,  1.0f,  120.0f, 1.0f, 8.0f },
        { "Cut Ending",         "FX",      "xxxxxxxxxxxx....",                   3, 0.75f, 1.0f,  120.0f, 1.0f, 10.0f },
        { "Soft Chop (50%)",    "FX",      "xxxxxxxxxxxxxxxx",                   3, 0.5f,  4.0f,  120.0f, 1.0f, 20.0f, 0.5f },
    };
    return p;
}

// Writes a preset into the plugin's parameters (as host-visible changes).
inline void applyPreset (juce::AudioProcessorValueTreeState& state, const GatePreset& pr)
{
    auto set = [&state] (const juce::String& id, float realValue)
    {
        if (auto* p = state.getParameter (id))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->convertTo0to1 (realValue));
            p->endChangeGesture();
        }
    };

    const int n = juce::jlimit (1, rkost::maxSteps, (int) std::strlen (pr.pattern));
    set (ids::numSteps, (float) n);
    for (int i = 0; i < rkost::maxSteps; ++i)
        set (ids::step (i), pr.pattern[i % n] == 'x' ? 1.0f : 0.0f);   // beyond the step count: repeat the pattern

    set (ids::rate,    (float) pr.rate);
    set (ids::length,  pr.length);
    set (ids::attack,  pr.attackMs);
    set (ids::decay,   pr.decayMs);
    set (ids::sustain, pr.sustain);
    set (ids::release, pr.releaseMs);
    set (ids::depth,   pr.depth);
    set (ids::swing,   pr.swing);
    set (ids::tie,     pr.tie ? 1.0f : 0.0f);
    set (ids::stereo,  pr.stereo);
    set (ids::mix,     pr.mix);
}
