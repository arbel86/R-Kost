// R-Kost — gate engine tests. Plain C++: build target RKostTests and run it.
#include "DSP/GateEngine.h"
#include <cstdio>
#include <vector>
#include <string>

static int failures = 0;
#define CHECK(cond, msg) do { if (! (cond)) { std::printf ("FAIL: %s  (%s:%d)\n", msg, __FILE__, __LINE__); ++failures; } } while (0)

using namespace rkost;

static GateParams patternParams (const char* pat)
{
    GateParams p;
    p.numSteps = (int) std::string (pat).size();
    for (int i = 0; i < p.numSteps; ++i) p.steps[(size_t) i] = pat[i] == 'x';
    return p;
}

// runs one bar of a constant 1.0 signal and returns the gain curve (mono)
static std::vector<float> render (const GateParams& p, double sr, double bpm, int beats, double startPpq = 0.0, std::vector<float>* right = nullptr)
{
    GateEngine e; e.prepare (sr);
    const double ppqPerSample = bpm / (60.0 * sr);
    const int total = (int) (beats / ppqPerSample);
    std::vector<float> l ((size_t) total, 1.0f), r ((size_t) total, 1.0f);
    const int block = 256;
    for (int i = 0; i < total; i += block)
    {
        const int n = std::min (block, total - i);
        float* ch[2] { l.data() + i, r.data() + i };
        e.process (ch, 2, n, startPpq + ppqPerSample * i, ppqPerSample, p);
    }
    if (right) *right = r;
    return l;
}

static float at (const std::vector<float>& v, double sr, double bpm, double ppq)
{
    const size_t i = (size_t) (ppq * 60.0 / bpm * sr);
    return v[std::min (i, v.size() - 1)];
}

int main()
{
    const double sr = 48000.0, bpm = 140.0;

    {   // open steps are open, closed steps are silent (Trance pattern, 1/16)
        auto p = patternParams ("x.x.x.x.x.x.x.x.");
        auto g = render (p, sr, bpm, 4);
        CHECK (at (g, sr, bpm, 0.10) > 0.95f, "step 1 open");
        CHECK (at (g, sr, bpm, 0.25 + 0.20) < 0.01f, "step 2 closed");
        CHECK (at (g, sr, bpm, 0.50 + 0.10) > 0.95f, "step 3 open");
    }
    {   // length: the gate releases after 50% of the step
        auto p = patternParams ("xxxxxxxxxxxxxxxx");
        p.length = 0.5f; p.releaseMs = 1.0f;
        auto g = render (p, sr, bpm, 4);
        CHECK (at (g, sr, bpm, 0.05) > 0.95f, "open in first half");
        CHECK (at (g, sr, bpm, 0.24) < 0.02f, "closed late in step");
    }
    {   // depth 0 = no gating at all
        auto p = patternParams ("x.x.x.x.x.x.x.x.");
        p.depth = 0.0f;
        auto g = render (p, sr, bpm, 4);
        float mn = 1.0f; for (auto v : g) mn = std::min (mn, v);
        CHECK (mn > 0.999f, "depth 0 passes audio");
    }
    {   // attack: slow attack is still rising early in the step
        auto p = patternParams ("x...");
        p.rate = 0; p.attackMs = 200.0f; p.length = 1.0f;
        auto g = render (p, sr, bpm, 4);
        const float early = at (g, sr, bpm, 0.10);   // ~43 ms into a 200 ms attack
        CHECK (early > 0.1f && early < 0.4f, "attack ramps");
    }
    {   // sustain: falls to the sustain level after decay
        auto p = patternParams ("x...");
        p.rate = 0; p.attackMs = 1.0f; p.decayMs = 50.0f; p.sustain = 0.3f; p.length = 1.0f;
        auto g = render (p, sr, bpm, 4);
        CHECK (std::abs (at (g, sr, bpm, 0.8) - 0.3f) < 0.02f, "sustain level");
    }
    {   // tie: neighbouring open steps stay open across the step boundary
        auto p = patternParams ("xx..");
        p.rate = 3; p.length = 0.5f; p.tie = true; p.releaseMs = 1.0f;
        auto g = render (p, sr, bpm, 2);
        CHECK (at (g, sr, bpm, 0.20) > 0.95f, "tied: still open at end of step 1");
        p.tie = false;
        auto g2 = render (p, sr, bpm, 2);
        CHECK (at (g2, sr, bpm, 0.20) < 0.05f, "not tied: closed at end of step 1");
    }
    {   // swing: second step of each pair starts later
        auto p = patternParams (".x");
        p.swing = 1.0f; p.length = 1.0f;
        auto g = render (p, sr, bpm, 2);
        // straight, step 2 would start at 0.25 ppq; with full swing at 0.25 * 4/3 = 0.333
        CHECK (at (g, sr, bpm, 0.29) < 0.05f, "swung step not started yet");
        CHECK (at (g, sr, bpm, 0.40) > 0.9f, "swung step open");
    }
    {   // stereo: right channel one step behind
        auto p = patternParams ("x.x.x.x.");
        p.stereo = 1.0f; p.length = 0.8f; p.releaseMs = 1.0f;
        std::vector<float> r;
        auto l = render (p, sr, bpm, 2, 0.0, &r);
        CHECK (at (l, sr, bpm, 0.30) < 0.05f && at (r, sr, bpm, 0.30) > 0.9f, "ping-pong");
    }
    {   // no clicks: largest sample jump stays small with zero attack/release
        auto p = patternParams ("x.x.xx..x.xxx.x.");
        p.attackMs = 0.0f; p.releaseMs = 1.0f;
        auto g = render (p, sr, bpm, 8);
        float jump = 0.0f; for (size_t i = 1; i < g.size(); ++i) jump = std::max (jump, std::abs (g[i] - g[i - 1]));
        CHECK (jump < 0.05f, "smoothed edges");
    }
    {   // 32 steps, 1/32 rate: step index wraps
        auto p = patternParams ("x...............................");
        p.rate = 5;
        StepPosition s = locate (4.0, p);   // 4 beats * 8 = step 32 -> index 0
        CHECK (s.index == 0, "wrap 32");
        s = locate (4.0 + 1.0 / 8.0 + 0.01, p);
        CHECK (s.index == 1, "next step");
    }

    if (failures == 0) std::printf ("All gate tests passed.\n");
    return failures == 0 ? 0 : 1;
}
