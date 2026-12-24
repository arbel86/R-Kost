// R-Kost — effects after the gate: Formant -> Phaser -> Flanger -> Ping-pong Delay -> Reverb.
// Plain C++ (no JUCE) so the tests can use it. All buffers are allocated in prepare().
//
// Formant, delay and reverb are ported from R-Squelch (Source/DSP/Effects.h); phaser and flanger are new.
// The formant's SWEEP knob lets the gate envelope move the vowel, so every gate step "talks".
#pragma once

#include <array>
#include <cmath>
#include <vector>
#include <algorithm>

namespace rkost
{
namespace fx
{
constexpr float kPi = 3.14159265358979323846f;
constexpr float kTwoPi = 2.0f * kPi;
inline float clampf (float x, float lo, float hi) { return std::min (hi, std::max (lo, x)); }
inline float undenormalise (float x) { return std::abs (x) < 1.0e-15f ? 0.0f : x; }
inline float fastTanh (float x)
{
    x = clampf (x, -3.0f, 3.0f);
    const float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}
}

struct FxParams
{
    bool  formantOn = false;
    float vowel = 1.0f;          // 0..4: A E I O U (in between = morph)
    float formantSweep = 0.5f;   // 0..1: how far the gate envelope moves the vowel (up to 2 vowels)
    float formantMix = 0.7f;

    bool  phaserOn = false;
    float phaserRate = 0.4f;     // Hz
    float phaserDepth = 0.7f;    // 0..1
    float phaserFeedback = 0.5f; // 0..0.9
    float phaserMix = 0.8f;

    bool  flangerOn = false;
    float flangerRate = 0.2f;    // Hz
    float flangerDepth = 0.6f;   // 0..1
    float flangerFeedback = 0.5f;// 0..0.9
    float flangerMix = 0.7f;

    bool  delayOn = false;
    int   delayTime = 2;         // index into delayBeats()
    float delayFeedback = 0.4f;
    float delayMix = 0.3f;

    bool  reverbOn = false;
    float reverbSize = 0.55f;
    float reverbTone = 0.6f;
    float reverbMix = 0.25f;

    static constexpr int numDelayTimes = 8;
    static float delayBeats (int index)   // 1/16 1/8T 1/8 3/16 1/4T 1/4 3/8 1/2
    {
        constexpr float beats[numDelayTimes] = { 0.25f, 1.0f / 3.0f, 0.5f, 0.75f, 2.0f / 3.0f, 1.0f, 1.5f, 2.0f };
        return beats[std::clamp (index, 0, numDelayTimes - 1)];
    }
};

//==============================================================================
// Zero-delay-feedback state-variable filter with a saturated band state (from R-Squelch).
struct Svf
{
    float ic1eq = 0.0f, ic2eq = 0.0f;
    void reset() { ic1eq = ic2eq = 0.0f; }
    float band (float v0, float g, float k)
    {
        const float a1 = 1.0f / (1.0f + g * (g + k));
        const float a2 = g * a1, a3 = g * a2;
        const float v3 = v0 - ic2eq;
        const float v1 = a1 * ic1eq + a2 * v3;
        const float v2 = ic2eq + a2 * ic1eq + a3 * v3;
        ic1eq = fx::undenormalise (fx::fastTanh (2.0f * v1 - ic1eq));
        ic2eq = fx::undenormalise (2.0f * v2 - ic2eq);
        return v1;
    }
};

//==============================================================================
class FormantFilter
{
public:
    void prepare (float sr)
    {
        sampleRate = sr;
        for (auto& f : bandsL) f.reset();
        for (auto& f : bandsR) f.reset();
        powCoeff = std::exp (-1.0f / (0.15f * sr));
        gainCoeff = std::exp (-1.0f / (0.05f * sr));
        inPow = outPow = 0.0f;
        makeup = 1.0f;
    }

    static void formantsFor (float vowel, float out[3])
    {
        static constexpr float table[5][3] = {
            { 730.0f, 1090.0f, 2440.0f },   // A
            { 530.0f, 1840.0f, 2480.0f },   // E
            { 270.0f, 2290.0f, 3010.0f },   // I
            { 570.0f,  840.0f, 2410.0f },   // O
            { 300.0f,  870.0f, 2240.0f } }; // U
        vowel = fx::clampf (vowel, 0.0f, 4.0f);
        const int i0 = std::min (3, (int) vowel);
        const float t = vowel - (float) i0;
        for (int k = 0; k < 3; ++k)
            out[k] = std::exp (std::log (table[i0][k]) * (1.0f - t) + std::log (table[i0 + 1][k]) * t);
    }

    void process (float& l, float& r, float vowel, float mix)
    {
        float f[3];
        formantsFor (vowel, f);
        static constexpr float gains[3] = { 1.0f, 0.6f, 0.35f };
        constexpr float k = 0.12f;
        float wl = 0.0f, wr = 0.0f;
        for (int i = 0; i < 3; ++i)
        {
            const float g = std::tan (fx::kPi * std::min (f[i], sampleRate * 0.45f) / sampleRate);
            wl += bandsL[(size_t) i].band (l * kIn, g, k) * k * gains[i];
            wr += bandsR[(size_t) i].band (r * kIn, g, k) * k * gains[i];
        }
        wl *= kOut; wr *= kOut;

        // automatic make-up gain: changes the colour, not the volume
        const float pin = 0.5f * (l * l + r * r), pout = 0.5f * (wl * wl + wr * wr);
        inPow = pin + powCoeff * (inPow - pin);
        outPow = pout + powCoeff * (outPow - pout);
        const float target = fx::clampf (std::sqrt ((inPow + 1.0e-9f) / (outPow + 1.0e-9f)), 0.5f, 8.0f);
        makeup = target + gainCoeff * (makeup - target);
        wl *= makeup; wr *= makeup;

        const float m = fx::clampf (mix, 0.0f, 1.0f);
        const float dryG = 0.5f * ((1.0f - m) + std::cos (m * fx::kPi * 0.5f));
        const float wetG = 0.5f * (m + std::sin (m * fx::kPi * 0.5f));
        l = l * dryG + wl * wetG;
        r = r * dryG + wr * wetG;
    }

private:
    static constexpr float kIn = 0.25f, kOut = 4.0f * 2.6f;
    float sampleRate = 44100.0f;
    std::array<Svf, 3> bandsL, bandsR;
    float powCoeff = 0.0f, gainCoeff = 0.0f, inPow = 0.0f, outPow = 0.0f, makeup = 1.0f;
};

//==============================================================================
// 6 first-order all-pass stages with feedback, swept by a sine LFO.
class PhaserChannel
{
public:
    void reset() { z.fill (0.0f); last = 0.0f; }

    float process (float x, float freq, float sr, float feedback)
    {
        const float t = std::tan (fx::kPi * fx::clampf (freq, 20.0f, sr * 0.45f) / sr);
        const float a = (t - 1.0f) / (t + 1.0f);
        float y = x + feedback * last;
        for (auto& s : z)
        {
            const float out = a * y + s;
            s = fx::undenormalise (y - a * out);
            y = out;
        }
        last = fx::undenormalise (fx::fastTanh (y));
        return y;
    }

private:
    std::array<float, 6> z {};
    float last = 0.0f;
};

//==============================================================================
// Short modulated delay with feedback (the "jet" sweep).
class FlangerChannel
{
public:
    void prepare (float sr) { buf.assign ((size_t) (sr * 0.02f) + 4, 0.0f); write = 0; }

    float process (float x, float delaySamples, float feedback)
    {
        const int size = (int) buf.size();
        delaySamples = fx::clampf (delaySamples, 1.0f, (float) size - 3.0f);
        float pos = (float) write - delaySamples;
        while (pos < 0.0f) pos += (float) size;
        const int i0 = (int) pos, i1 = (i0 + 1) % size;
        const float t = pos - (float) i0;
        const float d = buf[(size_t) i0] + t * (buf[(size_t) i1] - buf[(size_t) i0]);
        buf[(size_t) write] = fx::undenormalise (fx::fastTanh (x + feedback * d));
        if (++write >= size) write = 0;
        return d;
    }

private:
    std::vector<float> buf;
    int write = 0;
};

//==============================================================================
class PingPongDelay
{
public:
    void prepare (float sr)
    {
        sampleRate = sr;
        size = (int) (sr * 4.1f) + 4;
        bufL.assign ((size_t) size, 0.0f);
        bufR.assign ((size_t) size, 0.0f);
        write = 0;
        lpL = lpR = hpL = hpR = 0.0f;
        smoothedDelay = -1.0f;
        lpCoeff = std::exp (-fx::kTwoPi * 5500.0f / sr);
        hpCoeff = std::exp (-fx::kTwoPi * 160.0f / sr);
    }

    void process (float& l, float& r, float delaySamples, float feedback, float mix)
    {
        delaySamples = fx::clampf (delaySamples, 1.0f, (float) size - 3.0f);
        if (smoothedDelay < 0.0f) smoothedDelay = delaySamples;
        smoothedDelay += 0.0005f * (delaySamples - smoothedDelay);
        const float dl = read (bufL, smoothedDelay), dr = read (bufR, smoothedDelay);
        const float fbk = fx::clampf (feedback, 0.0f, 0.95f);
        float inL = (l + r) * 0.5f + dr * fbk;
        float inR = dl * fbk;
        inL = tone (inL, lpL, hpL);
        inR = tone (inR, lpR, hpR);
        bufL[(size_t) write] = fx::undenormalise (fx::fastTanh (inL));
        bufR[(size_t) write] = fx::undenormalise (fx::fastTanh (inR));
        if (++write >= size) write = 0;
        l = l * (1.0f - mix * 0.5f) + dl * mix;
        r = r * (1.0f - mix * 0.5f) + dr * mix;
    }

private:
    float read (const std::vector<float>& buf, float delay) const
    {
        float pos = (float) write - delay;
        while (pos < 0.0f) pos += (float) size;
        const int i0 = (int) pos, i1 = (i0 + 1) % size;
        const float t = pos - (float) i0;
        return buf[(size_t) i0] + t * (buf[(size_t) i1] - buf[(size_t) i0]);
    }
    float tone (float x, float& lp, float& hp) const
    {
        lp = x + lpCoeff * (lp - x);
        hp = lp + hpCoeff * (hp - lp);
        return lp - hp;
    }

    float sampleRate = 44100.0f, smoothedDelay = -1.0f, lpCoeff = 0.0f, hpCoeff = 0.0f;
    float lpL = 0.0f, lpR = 0.0f, hpL = 0.0f, hpR = 0.0f;
    std::vector<float> bufL, bufR;
    int size = 1, write = 0;
};

//==============================================================================
// 8-line feedback delay network reverb (from R-Squelch).
class FdnReverb
{
public:
    void prepare (float sr)
    {
        sampleRate = sr;
        for (int i = 0; i < kLines; ++i)
        {
            lines[(size_t) i].assign ((size_t) (baseMs[i] * 0.001f * sr * 1.8f) + 4, 0.0f);
            pos[(size_t) i] = 0;
            damp[(size_t) i] = 0.0f;
        }
        static constexpr float apMs[kDiff] = { 4.7f, 3.6f, 12.7f, 9.3f };
        for (int i = 0; i < kDiff; ++i)
        {
            diff[(size_t) i].assign ((size_t) (apMs[i] * 0.001f * sr) + 1, 0.0f);
            diffPos[(size_t) i] = 0;
        }
        preDelay.assign ((size_t) (0.02f * sr) + 1, 0.0f);
        prePos = 0;
        setParams (0.5f, 0.5f);
    }

    void setParams (float size01, float tone01)
    {
        size01 = fx::clampf (size01, 0.0f, 1.0f);
        tone01 = fx::clampf (tone01, 0.0f, 1.0f);
        const float scale = 0.6f + 1.2f * size01;
        const float rt60 = 0.4f + 7.0f * size01 * size01;
        dampCoeff = std::exp (-fx::kTwoPi * (1500.0f + 12000.0f * tone01 * tone01) / sampleRate);
        for (int i = 0; i < kLines; ++i)
        {
            len[(size_t) i] = std::min ((int) lines[(size_t) i].size() - 1, (int) (baseMs[i] * 0.001f * sampleRate * scale));
            gain[(size_t) i] = std::pow (10.0f, -3.0f * (float) len[(size_t) i] / (rt60 * sampleRate));
        }
    }

    void process (float& l, float& r, float mix)
    {
        float x = (l + r) * 0.5f;
        const float pd = preDelay[(size_t) prePos];
        preDelay[(size_t) prePos] = x;
        if (++prePos >= (int) preDelay.size()) prePos = 0;
        x = pd;
        for (int i = 0; i < kDiff; ++i)
        {
            auto& buf = diff[(size_t) i];
            const float d = buf[(size_t) diffPos[(size_t) i]];
            const float v = x + 0.6f * d;
            buf[(size_t) diffPos[(size_t) i]] = fx::undenormalise (v);
            x = d - 0.6f * v;
            if (++diffPos[(size_t) i] >= (int) buf.size()) diffPos[(size_t) i] = 0;
        }
        std::array<float, kLines> out {};
        for (int i = 0; i < kLines; ++i)
        {
            auto& buf = lines[(size_t) i];
            int rp = pos[(size_t) i] - len[(size_t) i];
            if (rp < 0) rp += (int) buf.size();
            const float y = buf[(size_t) rp] * gain[(size_t) i];
            damp[(size_t) i] = y + dampCoeff * (damp[(size_t) i] - y);
            out[(size_t) i] = damp[(size_t) i];
        }
        std::array<float, kLines> m = out;
        for (int h = 1; h < kLines; h <<= 1)
            for (int i = 0; i < kLines; i += h * 2)
                for (int j = i; j < i + h; ++j)
                {
                    const float a = m[(size_t) j], b = m[(size_t) j + (size_t) h];
                    m[(size_t) j] = a + b;
                    m[(size_t) j + (size_t) h] = a - b;
                }
        const float norm = 1.0f / std::sqrt ((float) kLines);
        for (int i = 0; i < kLines; ++i)
        {
            auto& buf = lines[(size_t) i];
            buf[(size_t) pos[(size_t) i]] = fx::undenormalise (m[(size_t) i] * norm + x * ((i & 1) ? -0.5f : 0.5f));
            if (++pos[(size_t) i] >= (int) buf.size()) pos[(size_t) i] = 0;
        }
        const float wl = (out[0] + out[2] + out[4] + out[6]) * 0.5f;
        const float wr = (out[1] + out[3] + out[5] + out[7]) * 0.5f;
        l = l * (1.0f - mix * 0.5f) + wl * mix;
        r = r * (1.0f - mix * 0.5f) + wr * mix;
    }

private:
    static constexpr int kLines = 8, kDiff = 4;
    static constexpr float baseMs[kLines] = { 31.3f, 37.9f, 41.7f, 46.1f, 53.9f, 59.3f, 67.1f, 73.7f };
    float sampleRate = 44100.0f;
    std::array<std::vector<float>, kLines> lines;
    std::array<int, kLines> pos {}, len {};
    std::array<float, kLines> damp {}, gain {};
    float dampCoeff = 0.0f;
    std::array<std::vector<float>, kDiff> diff;
    std::array<int, kDiff> diffPos {};
    std::vector<float> preDelay;
    int prePos = 0;
};

//==============================================================================
class FxEngine
{
public:
    void prepare (double sr)
    {
        sampleRate = (float) sr;
        formant.prepare (sampleRate);
        phL.reset(); phR.reset();
        flL.prepare (sampleRate); flR.prepare (sampleRate);
        delay.prepare (sampleRate);
        reverb.prepare (sampleRate);
        phaserPhase = flangerPhase = 0.0;
    }

    // env: the gate envelope per sample (0..1), used by the formant SWEEP; may be null
    void process (float* const* ch, int numChannels, int n, const float* env, double bpm, const FxParams& p)
    {
        if (numChannels < 1) return;
        float* L = ch[0];
        float* R = numChannels > 1 ? ch[1] : ch[0];
        const bool stereo = numChannels > 1;

        if (p.reverbOn) reverb.setParams (p.reverbSize, p.reverbTone);
        const float delaySamples = (float) (FxParams::delayBeats (p.delayTime) * 60.0 / std::max (20.0, bpm) * sampleRate);
        const double phInc = (double) p.phaserRate / sampleRate, flInc = (double) p.flangerRate / sampleRate;
        float vowelNow = p.vowel;

        for (int i = 0; i < n; ++i)
        {
            float l = L[i], r = stereo ? R[i] : L[i];

            if (p.formantOn)
            {
                const float e = env != nullptr ? env[i] : 0.0f;
                vowelNow = fx::clampf (p.vowel + p.formantSweep * 2.0f * e, 0.0f, 4.0f);
                formant.process (l, r, vowelNow, p.formantMix);
            }
            if (p.phaserOn)
            {
                auto sweep = [&] (double ph)
                {
                    const float s = 0.5f + 0.5f * std::sin (fx::kTwoPi * (float) ph);
                    return 180.0f * std::exp2 (s * 5.5f * fx::clampf (p.phaserDepth, 0.0f, 1.0f));
                };
                const float fb = fx::clampf (p.phaserFeedback, 0.0f, 0.9f);
                const float m = fx::clampf (p.phaserMix, 0.0f, 1.0f) * 0.5f;
                const float pl = phL.process (l, sweep (phaserPhase), sampleRate, fb);
                const float pr = phR.process (r, sweep (phaserPhase + 0.25), sampleRate, fb);
                l = l * (1.0f - m) + pl * m;
                r = r * (1.0f - m) + pr * m;
            }
            phaserPhase += phInc; if (phaserPhase >= 1.0) phaserPhase -= 1.0;

            if (p.flangerOn)
            {
                auto dly = [&] (double ph)
                {
                    const float s = 0.5f + 0.5f * std::sin (fx::kTwoPi * (float) ph);
                    return (0.0006f + 0.0065f * fx::clampf (p.flangerDepth, 0.0f, 1.0f) * s) * sampleRate;
                };
                const float fb = fx::clampf (p.flangerFeedback, 0.0f, 0.9f);
                const float m = fx::clampf (p.flangerMix, 0.0f, 1.0f) * 0.5f;
                const float dl = flL.process (l, dly (flangerPhase), fb);
                const float dr = flR.process (r, dly (flangerPhase + 0.5), fb);
                l = l * (1.0f - m) + dl * m;
                r = r * (1.0f - m) + dr * m;
            }
            flangerPhase += flInc; if (flangerPhase >= 1.0) flangerPhase -= 1.0;

            if (p.delayOn)  delay.process (l, r, delaySamples, p.delayFeedback, p.delayMix);
            if (p.reverbOn) reverb.process (l, r, p.reverbMix);

            L[i] = l;
            if (stereo) R[i] = r;
        }
        lastVowel = vowelNow;
    }

    float phaserLfo() const  { return (float) phaserPhase; }    // 0..1, for the eyes
    float flangerLfo() const { return (float) flangerPhase; }   // 0..1
    float vowel() const      { return lastVowel; }

private:
    float sampleRate = 44100.0f;
    FormantFilter formant;
    PhaserChannel phL, phR;
    FlangerChannel flL, flR;
    PingPongDelay delay;
    FdnReverb reverb;
    double phaserPhase = 0.0, flangerPhase = 0.0;
    float lastVowel = 1.0f;
};
} // namespace rkost
