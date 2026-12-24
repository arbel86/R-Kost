// R-Kost — step grid, envelope display, preset bar.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "Theme.h"
#include "../Parameters.h"
#include "../Presets.h"

//==============================================================================
// 32 steps in two rows of 16. Click toggles, drag paints. Steps past the step count are dimmed.
class StepGrid final : public juce::Component
{
public:
    explicit StepGrid (juce::AudioProcessorValueTreeState& s) : state (s)
    {
        for (int i = 0; i < rkost::maxSteps; ++i) steps[(size_t) i] = s.getParameter (ids::step (i));
        numSteps = s.getRawParameterValue (ids::numSteps);
    }

    void setPlayingStep (int s) { if (s != playing) { playing = s; repaint(); } }

    void paint (juce::Graphics& g) override
    {
        const int n = (int) numSteps->load();
        for (int i = 0; i < rkost::maxSteps; ++i)
        {
            auto r = cell (i).reduced (2.0f);
            const bool on = steps[(size_t) i]->getValue() > 0.5f;
            const bool active = i < n;
            const bool beat = i % 4 == 0;
            juce::Colour c = on ? (beat ? theme::lime : theme::lime.interpolatedWith (theme::teal, 0.45f)) : theme::panelHi;
            if (! active) c = c.withMultipliedAlpha (0.22f);
            g.setColour (c);
            g.fillRoundedRectangle (r, 4.0f);
            if (i == playing)
            {
                g.setColour (juce::Colours::white.withAlpha (on ? 0.85f : 0.35f));
                g.drawRoundedRectangle (r.expanded (1.0f), 5.0f, 2.0f);
            }
            if (beat && active && ! on)
            {
                g.setColour (theme::textDim.withAlpha (0.5f));
                g.drawRoundedRectangle (r, 4.0f, 1.0f);
            }
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const int i = indexAt (e.position);
        if (i < 0) return;
        paintValue = steps[(size_t) i]->getValue() < 0.5f;
        set (i);
    }
    void mouseDrag (const juce::MouseEvent& e) override { const int i = indexAt (e.position); if (i >= 0) set (i); }

private:
    juce::Rectangle<float> cell (int i) const
    {
        const float w = (float) getWidth() / 16.0f, h = (float) getHeight() / 2.0f;
        return { (float) (i % 16) * w, (float) (i / 16) * h, w, h };
    }
    int indexAt (juce::Point<float> p) const
    {
        for (int i = 0; i < rkost::maxSteps; ++i) if (cell (i).contains (p)) return i;
        return -1;
    }
    void set (int i)
    {
        auto* p = steps[(size_t) i];
        if ((p->getValue() > 0.5f) == paintValue) return;
        p->beginChangeGesture();
        p->setValueNotifyingHost (paintValue ? 1.0f : 0.0f);
        p->endChangeGesture();
        repaint();
    }

    juce::AudioProcessorValueTreeState& state;
    std::array<juce::RangedAudioParameter*, rkost::maxSteps> steps {};
    std::atomic<float>* numSteps = nullptr;
    int playing = -1;
    bool paintValue = true;
};

//==============================================================================
// Shape of one gate step: attack, decay to sustain, hold until LENGTH, release. Shown over a 2-step window.
class EnvelopeView final : public juce::Component
{
public:
    explicit EnvelopeView (juce::AudioProcessorValueTreeState& s)
        : a (s.getRawParameterValue (ids::attack)), d (s.getRawParameterValue (ids::decay)),
          su (s.getRawParameterValue (ids::sustain)), r (s.getRawParameterValue (ids::release)),
          len (s.getRawParameterValue (ids::length)), rate (s.getRawParameterValue (ids::rate)),
          depth (s.getRawParameterValue (ids::depth)) {}

    void setBpm (double b) { bpm = b; }
    void setLevel (float l) { if (std::abs (l - level) > 0.01f) { level = l; repaint(); } }

    void paint (juce::Graphics& g) override
    {
        using namespace juce;
        auto b = getLocalBounds().toFloat();
        g.setColour (theme::bg);
        g.fillRoundedRectangle (b, 8.0f);
        g.setColour (theme::lime.withAlpha (0.25f));
        g.drawRoundedRectangle (b.reduced (0.5f), 8.0f, 1.0f);
        auto plot = b.reduced (10.0f, 12.0f);

        const double stepMs = 60000.0 / bpm / rkost::stepsPerBeatFor ((int) rate->load());
        const double windowMs = stepMs * 2.0;
        const double holdMs = stepMs * len->load();
        auto xFor = [&] (double ms) { return plot.getX() + (float) (ms / windowMs) * plot.getWidth(); };

        // step boundaries
        g.setColour (theme::textDim.withAlpha (0.25f));
        for (int k = 0; k <= 2; ++k) g.drawVerticalLine ((int) xFor (stepMs * k), plot.getY(), plot.getBottom());

        // simulate the same envelope the engine runs
        rkost::GateParams p;
        p.attackMs = a->load(); p.decayMs = d->load(); p.sustain = su->load(); p.releaseMs = r->load();
        const double sr = 2000.0;   // enough for a drawing
        rkost::Adsr env; env.prepare (sr);
        env.noteOn();
        const float floorGain = 1.0f - depth->load();
        Path curve;
        const int total = (int) (windowMs * sr / 1000.0);
        for (int i = 0; i <= total; ++i)
        {
            const double ms = i * 1000.0 / sr;
            if (ms >= holdMs && env.getStage() != rkost::Adsr::Release && env.getStage() != rkost::Adsr::Idle) env.noteOff();
            const float v = floorGain + (1.0f - floorGain) * env.process (p);
            const Point<float> pt (xFor (ms), plot.getBottom() - v * plot.getHeight());
            if (i == 0) curve.startNewSubPath (pt.x, plot.getBottom()), curve.lineTo (pt);
            else curve.lineTo (pt);
        }
        Path fill (curve);
        fill.lineTo (plot.getRight(), plot.getBottom());
        fill.closeSubPath();
        g.setGradientFill (ColourGradient (theme::lime.withAlpha (0.25f + 0.3f * level), plot.getX(), plot.getY(),
                                           theme::teal.withAlpha (0.05f), plot.getX(), plot.getBottom(), false));
        g.fillPath (fill);
        g.setColour (theme::lime);
        g.strokePath (curve, PathStrokeType (2.0f));

        g.setColour (theme::textDim);
        g.setFont (theme::font (11.0f));
        g.drawText ("2 STEPS @ " + String (roundToInt (bpm)) + " BPM", b.reduced (8.0f, 3.0f), Justification::topRight);
    }

private:
    std::atomic<float>* a, * d, * su, * r, * len, * rate, * depth;
    double bpm = 140.0;
    float level = 0.0f;
};

//==============================================================================
// "<  BANK - NAME  >" : arrows step through the factory presets, click opens the list grouped by bank.
class PresetBar final : public juce::Component, public juce::SettableTooltipClient
{
public:
    PresetBar (juce::AudioProcessorValueTreeState& s, std::function<void (int)> onLoad, std::function<int()> current)
        : state (s), load (std::move (onLoad)), getCurrent (std::move (current))
    {
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }

    // called by the editor's timer: shows the loaded preset, or "Custom" once something was changed
    void refresh()
    {
        const int c = getCurrent();
        if (c != shown) { shown = c; repaint(); }
    }

    void paint (juce::Graphics& g) override
    {
        using namespace juce;
        auto r = getLocalBounds().toFloat().reduced (0.5f);
        g.setColour (theme::panelHi);
        g.fillRoundedRectangle (r, 6.0f);
        g.setColour (theme::lime.withAlpha (0.45f));
        g.drawRoundedRectangle (r, 6.0f, 1.0f);
        auto inner = r.reduced (6.0f, 2.0f);
        auto left = inner.removeFromLeft (18.0f), right = inner.removeFromRight (18.0f);
        g.setColour (theme::lime);
        for (auto [a, isLeft] : { std::pair (left, true), std::pair (right, false) })
        {
            Path p; const auto c = a.getCentre();
            if (isLeft) p.addTriangle (c.x + 4, c.y - 5, c.x + 4, c.y + 5, c.x - 4, c.y);
            else        p.addTriangle (c.x - 4, c.y - 5, c.x - 4, c.y + 5, c.x + 4, c.y);
            g.fillPath (p);
        }
        const auto& list = factoryPresets();
        const int cur = shown;
        g.setFont (theme::font (11.0f));
        g.setColour (theme::teal);
        g.drawText (isPositiveAndBelow (cur, (int) list.size()) ? String (list[(size_t) cur].bank) : String(),
                    inner.removeFromTop (inner.getHeight() * 0.4f), Justification::centredBottom);
        g.setFont (theme::font (16.0f, true));
        g.setColour (theme::text);
        g.drawText (isPositiveAndBelow (cur, (int) list.size()) ? String (list[(size_t) cur].name) : String ("Custom"),
                    inner, Justification::centredTop);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const auto& list = factoryPresets();
        const int n = (int) list.size();
        const int cur = juce::jmax (0, getCurrent());
        if (e.x < 26)               { load ((cur + n - 1) % n); return; }
        if (e.x > getWidth() - 26)  { load ((cur + 1) % n); return; }

        juce::PopupMenu menu;
        juce::String bank;
        for (int i = 0; i < n; ++i)
        {
            if (bank != list[(size_t) i].bank) { bank = list[(size_t) i].bank; menu.addSectionHeader (bank); }
            menu.addItem (i + 1, list[(size_t) i].name, true, i == cur);
        }
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this),
            [safe = juce::Component::SafePointer<PresetBar> (this)] (int id)
            {
                if (safe != nullptr && id > 0) safe->load (id - 1);
            });
    }

private:
    juce::AudioProcessorValueTreeState& state;
    std::function<void (int)> load;
    std::function<int()> getCurrent;
    int shown = -2;
};
