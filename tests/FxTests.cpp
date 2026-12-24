// R-Kost — effects tests (plain C++). Build target RKostFxTests and run it.
#include "DSP/FxEngine.h"
#include <cstdio>
#include <vector>
#include <cmath>

static int failures = 0;
#define CHECK(cond, msg) do { if (! (cond)) { std::printf ("FAIL: %s  (%s:%d)\n", msg, __FILE__, __LINE__); ++failures; } } while (0)
using namespace rkost;

static float rms (const std::vector<float>& v, size_t from, size_t to)
{
    double s = 0; for (size_t i = from; i < to; ++i) s += (double) v[i] * v[i];
    return (float) std::sqrt (s / (double) (to - from));
}

// renders `seconds` of input (impulse or noise burst) through the chain, returns left channel
static std::vector<float> run (FxParams p, double sr, float seconds, bool noise, std::vector<float>* rightOut = nullptr)
{
    FxEngine e; e.prepare (sr);
    const int total = (int) (seconds * sr);
    std::vector<float> l ((size_t) total, 0.0f), r ((size_t) total, 0.0f), env ((size_t) total, 1.0f);
    unsigned seed = 1;
    for (int i = 0; i < total; ++i)
    {
        float x = 0.0f;
        if (noise) { seed = seed * 1664525u + 1013904223u; x = ((float) (seed >> 9) / 4194304.0f - 1.0f) * 0.3f; }
        else if (i == 0) x = 1.0f;
        l[(size_t) i] = r[(size_t) i] = x;
    }
    for (int i = 0; i < total; i += 256)
    {
        const int n = std::min (256, total - i);
        float* ch[2] { l.data() + i, r.data() + i };
        e.process (ch, 2, n, env.data() + i, 120.0, p);
    }
    if (rightOut) *rightOut = r;
    return l;
}

static bool finite (const std::vector<float>& v) { for (float x : v) if (! std::isfinite (x) || std::abs (x) > 10.0f) return false; return true; }

int main()
{
    const double sr = 48000.0;

    {   // everything off = untouched
        FxParams p;
        auto out = run (p, sr, 0.5f, true);
        auto ref = run (p, sr, 0.5f, true);
        CHECK (out == ref && rms (out, 0, out.size()) > 0.1f, "all off passes audio");
    }
    {   // delay: at 120 BPM a 1/8 echo lands 0.25 s later on the left, then bounces to the right (ping-pong)
        FxParams p; p.delayOn = true; p.delayTime = 2; p.delayFeedback = 0.5f; p.delayMix = 1.0f;
        std::vector<float> r;
        auto l = run (p, sr, 1.0f, false, &r);
        auto peak = [] (const std::vector<float>& v, size_t a, size_t b) { float m = 0; for (size_t i = a; i < b; ++i) m = std::max (m, std::abs (v[i])); return m; };
        const size_t e1 = (size_t) (0.25 * sr), e2 = (size_t) (0.5 * sr);
        CHECK (peak (l, e1 - 200, e1 + 400) > 0.05f, "first echo on the left at 1/8");
        CHECK (peak (l, 1000, e1 - 2000) < 0.01f && peak (r, 1000, e1 - 2000) < 0.01f, "silence before the echo");
        CHECK (peak (r, e2 - 200, e2 + 400) > 0.01f, "second echo on the right");
    }
    {   // reverb: a tail exists after the impulse and decays
        FxParams p; p.reverbOn = true; p.reverbMix = 1.0f; p.reverbSize = 0.5f;
        auto l = run (p, sr, 3.0f, false);
        const float early = rms (l, (size_t) (0.1 * sr), (size_t) (0.3 * sr));
        const float late  = rms (l, (size_t) (2.5 * sr), (size_t) (3.0 * sr));
        CHECK (early > 1.0e-4f, "reverb tail");
        CHECK (late < early * 0.5f, "reverb decays");
        CHECK (finite (l), "reverb stable");
    }
    {   // phaser, flanger, formant: change the sound, stay stable and keep a sane level
        for (int which = 0; which < 3; ++which)
        {
            FxParams p;
            if (which == 0) { p.phaserOn = true; p.phaserFeedback = 0.9f; p.phaserDepth = 1.0f; p.phaserMix = 1.0f; }
            if (which == 1) { p.flangerOn = true; p.flangerFeedback = 0.9f; p.flangerDepth = 1.0f; p.flangerMix = 1.0f; }
            if (which == 2) { p.formantOn = true; p.formantMix = 1.0f; }
            auto dry = run (FxParams(), sr, 2.0f, true);
            auto wet = run (p, sr, 2.0f, true);
            const char* names[] { "phaser", "flanger", "formant" };
            float diff = 0; for (size_t i = 0; i < wet.size(); ++i) diff += std::abs (wet[i] - dry[i]);
            CHECK (diff / (float) wet.size() > 0.01f, names[which]);
            CHECK (finite (wet), names[which]);
            const float ratio = rms (wet, (size_t) (0.5 * sr), wet.size()) / rms (dry, (size_t) (0.5 * sr), dry.size());
            if (ratio < 0.3f || ratio > 3.0f) { std::printf ("%s level ratio %.2f\n", names[which], ratio); }
            CHECK (ratio > 0.3f && ratio < 3.0f, "level stays sane");
        }
    }
    {   // all on at full feedback: no blow-up
        FxParams p; p.formantOn = p.phaserOn = p.flangerOn = p.delayOn = p.reverbOn = true;
        p.phaserFeedback = p.flangerFeedback = p.delayFeedback = 0.9f; p.reverbSize = 1.0f;
        auto l = run (p, sr, 4.0f, true);
        CHECK (finite (l), "full chain stable");
    }

    if (failures == 0) std::printf ("All effects tests passed.\n");
    return failures == 0 ? 0 : 1;
}
