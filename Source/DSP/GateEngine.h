// R-Kost — trance gate engine (plain C++, no JUCE, so the tests can use it directly).
//
// Signal: in -> gain(t) -> mix with dry -> output gain.
// gain(t) = floor + (1 - floor) * ADSR(t), floor = 1 - depth.
// Each open step triggers the ADSR ("note on"); the gate holds for Length of the step, then releases
// ("note off"). With TIE on, consecutive open steps merge into one long note (no retrigger).
// Step clock follows the host beat position (ppq); swing delays every second step.
// The right channel can run a fraction of a step behind the left (STEREO), for a ping-pong gate.
#pragma once

#include <array>
#include <cmath>
#include <cstdint>
#include <algorithm>

namespace rkost
{
constexpr int maxSteps = 32;

inline float clampf (float v, float lo, float hi) { return std::min (hi, std::max (lo, v)); }

// Rate choices: index -> steps per quarter note
//   0 1/4   1 1/8   2 1/8T   3 1/16   4 1/16T   5 1/32
inline double stepsPerBeatFor (int rateIndex)
{
    static constexpr double spb[] { 1.0, 2.0, 3.0, 4.0, 6.0, 8.0 };
    return spb[std::clamp (rateIndex, 0, 5)];
}

struct GateParams
{
    std::array<bool, maxSteps> steps {};
    int   numSteps   = 16;     // 1..32
    int   rate       = 3;      // 1/16
    float length     = 0.7f;   // 0.05..1 of each step
    float attackMs   = 1.5f;
    float decayMs    = 120.0f;
    float sustain    = 1.0f;
    float releaseMs  = 8.0f;
    float depth      = 1.0f;   // 0..1
    float swing      = 0.0f;   // 0..1 (1 = triplet shuffle)
    bool  tie        = false;
    float stereo     = 0.0f;   // 0..1 step: right channel runs this far behind
    float mix        = 1.0f;   // 0..1
    float outGain    = 1.0f;   // linear
};

//==============================================================================
// Where we are in the pattern at a beat position.
struct StepPosition
{
    long long absStep = 0;   // step counter since ppq 0 (not wrapped)
    int   index = 0;         // step inside the pattern, 0..numSteps-1
    float within = 0.0f;     // time since the step started, in step units
    float stepLen = 1.0f;    // this step's length in step units (swing makes pairs uneven)
};

inline StepPosition locate (double ppq, const GateParams& p)
{
    const double pos = ppq * stepsPerBeatFor (p.rate);
    const double s = (double) clampf (p.swing, 0.0f, 1.0f) / 3.0;    // first step of a pair is 1+s long
    const double pairPos = pos * 0.5;
    const double k = std::floor (pairPos);
    const double f = (pairPos - k) * 2.0;                             // 0..2 inside the pair
    StepPosition r;
    if (f < 1.0 + s) { r.absStep = (long long) k * 2;     r.within = (float) f;             r.stepLen = (float) (1.0 + s); }
    else             { r.absStep = (long long) k * 2 + 1; r.within = (float) (f - 1.0 - s); r.stepLen = (float) (1.0 - s); }
    const int n = std::clamp (p.numSteps, 1, maxSteps);
    r.index = (int) (((r.absStep % n) + n) % n);
    return r;
}

//==============================================================================
// ADSR: linear attack from the current level (so a retrigger never clicks), exponential decay/release.
class Adsr
{
public:
    enum Stage { Idle, Attack, Decay, Sustain, Release };

    void prepare (double sr) { sampleRate = sr; level = 0.0f; stage = Idle; }

    void noteOn()  { stage = Attack; }
    void noteOff() { if (stage != Idle && stage != Release) stage = Release; }

    float process (const GateParams& p)
    {
        switch (stage)
        {
            case Idle: level = 0.0f; break;
            case Attack:
            {
                const float samples = std::max (1.0f, p.attackMs * 0.001f * (float) sampleRate);
                level += 1.0f / samples;
                if (level >= 1.0f) { level = 1.0f; stage = Decay; }
                break;
            }
            case Decay:
                level = p.sustain + coeff (p.decayMs) * (level - p.sustain);
                if (std::abs (level - p.sustain) < 1.0e-4f) { level = p.sustain; stage = Sustain; }
                break;
            case Sustain: level = p.sustain; break;
            case Release:
                level *= coeff (p.releaseMs);
                if (level < 1.0e-5f) { level = 0.0f; stage = Idle; }
                break;
        }
        return level;
    }

    float getLevel() const { return level; }
    Stage getStage() const { return stage; }

private:
    // one-pole that gets ~99% of the way in `ms`
    float coeff (float ms) const
    {
        const float samples = std::max (1.0f, ms * 0.001f * (float) sampleRate);
        return std::exp (-4.6f / samples);
    }

    double sampleRate = 44100.0;
    float level = 0.0f;
    Stage stage = Idle;
};

//==============================================================================
// One gate lane (one per channel, so the right one can be offset).
class GateLane
{
public:
    void prepare (double sr)
    {
        env.prepare (sr);
        lastAbsStep = INT64_MIN;
        held = false;
        smoothCoeff = std::exp (-1.0f / (0.0008f * (float) sr));   // ~0.8 ms anti-click
        smoothed = 1.0f;
    }

    float process (double ppq, const GateParams& p)
    {
        const auto pos = locate (ppq, p);
        const int n = std::clamp (p.numSteps, 1, maxSteps);
        const bool on     = p.steps[(size_t) pos.index];
        const bool prevOn = p.steps[(size_t) ((pos.index + n - 1) % n)];
        const bool nextOn = p.steps[(size_t) ((pos.index + 1) % n)];

        if (pos.absStep != lastAbsStep)
        {
            // a jump of more than one step (loop, relocate) always retriggers
            const bool contiguous = pos.absStep == lastAbsStep + 1;
            lastAbsStep = pos.absStep;
            if (on && ! (p.tie && prevOn && contiguous && held)) { env.noteOn(); held = true; }
        }

        const bool wantHeld = on && (pos.within < clampf (p.length, 0.05f, 1.0f) * pos.stepLen || (p.tie && nextOn));
        if (held && ! wantHeld) { env.noteOff(); held = false; }

        currentStep = pos.index;
        const float floorGain = 1.0f - clampf (p.depth, 0.0f, 1.0f);
        const float target = floorGain + (1.0f - floorGain) * env.process (p);
        smoothed = target + smoothCoeff * (smoothed - target);
        return smoothed;
    }

    float envLevel() const { return env.getLevel(); }
    int currentStep = 0;

private:
    Adsr env;
    long long lastAbsStep = INT64_MIN;
    bool held = false;
    float smoothCoeff = 0.0f, smoothed = 1.0f;
};

//==============================================================================
class GateEngine
{
public:
    void prepare (double sr) { sampleRate = sr; left.prepare (sr); right.prepare (sr); }

    // ppq = beat position of the first sample, ppqPerSample = beats advanced per sample
    void process (float* const* channels, int numChannels, int numSamples, double ppq, double ppqPerSample, const GateParams& p,
                  float* envOut = nullptr)   // optional: the left envelope per sample
    {
        const double spb = stepsPerBeatFor (p.rate);
        const double rightOffsetPpq = (double) clampf (p.stereo, 0.0f, 1.0f) / spb;
        const float wet = clampf (p.mix, 0.0f, 1.0f), dry = 1.0f - wet;

        for (int i = 0; i < numSamples; ++i)
        {
            const double t = ppq + ppqPerSample * i;
            const float gl = left.process (t, p);
            const float gr = numChannels > 1 ? right.process (t - rightOffsetPpq, p) : gl;
            if (envOut != nullptr) envOut[i] = left.envLevel();
            if (numChannels > 0) channels[0][i] *= (dry + wet * gl) * p.outGain;
            if (numChannels > 1) channels[1][i] *= (dry + wet * gr) * p.outGain;
            for (int c = 2; c < numChannels; ++c) channels[c][i] *= (dry + wet * gl) * p.outGain;
        }
        lastEnv = left.envLevel();
        lastEnvRight = right.envLevel();
    }

    int currentStep() const { return left.currentStep; }
    float envLeft() const { return lastEnv; }
    float envRight() const { return lastEnvRight; }

private:
    double sampleRate = 44100.0;
    GateLane left, right;
    float lastEnv = 0.0f, lastEnvRight = 0.0f;
};
} // namespace rkost
