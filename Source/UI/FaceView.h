// R-Kost — the face. The jaw (below the lip line) is warped down by the gate envelope, and the gap
// is painted as the inside of a mouth (teeth on top, dark throat, tongue at the bottom).
//
// The face also reacts to the effects:
//   FORMANT - the mouth takes the vowel's shape (A open, E/I wide, O round, U small), and the vowel
//             floats next to the mouth as a glowing letter
//   PHASER  - the eyes turn into hypnotic spirals that spin with the phaser's LFO
//   FLANGER - the comb filter becomes moving comb stripes, plus a sliding double image ("jet" sweep)
//   DELAY   - echoes of the head bounce left and right (ping-pong), each one a beat later and fainter
//   REVERB  - a soft glow and haze around the face, bigger with SIZE
//
// All coordinates below are in the photo's own pixels (328 x 459). If the photo is replaced, only
// the constants in `Geometry` need to change.
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "Theme.h"

class FaceView final : public juce::Component
{
public:
    struct Geometry
    {
        float centreX   = 168.0f;   // middle of the mouth
        float lipLeft   = 120.0f;   // mouth corners (lip line ends)
        float lipRight  = 216.0f;
        float lipY      = 289.0f;   // lip line height at the corners ...
        float lipSag    = 4.0f;     // ... and how much lower it is in the middle
        float chinY     = 395.0f;   // jaw moves fully down to here, then fades out (neck stretches)
        float fadeEndY  = 445.0f;
        float jawHalfW  = 72.0f;    // half width of the jaw lower down
        float maxOpen   = 30.0f;    // pixels the jaw drops when fully open
        juce::Point<float> eyeL { 122.0f, 191.0f }, eyeR { 216.0f, 193.0f };   // iris centres
        float eyeRadius = 13.0f;
        juce::Point<float> headCentre { 165.0f, 215.0f };                      // head cut-out (ellipse)
        float headRx = 142.0f, headRy = 192.0f;
    };

    // what the effects are doing right now (set every frame by the editor)
    struct Fx
    {
        float formant = 0.0f, vowel = 1.0f;                       // amount 0..1, vowel 0..4 (A E I O U)
        float phaser = 0.0f, phaserPhase = 0.0f;                  // amount, LFO 0..1
        float flanger = 0.0f, flangerPhase = 0.0f;
        std::array<float, 4> echoes {};                           // alpha of each head echo
        float reverb = 0.0f, reverbSize = 0.5f;
        float time = 0.0f;                                        // seconds, for small animations
    };

    explicit FaceView (juce::Image photo)
    {
        src = photo.convertedToFormat (juce::Image::ARGB);
        out = src.createCopy();
        makeHeadMask();
        makeBlur();
        setInterceptsMouseClicks (false, false);
    }

    // 0 = closed, 1 = fully open
    void setOpen (float amount)
    {
        amount = juce::jlimit (0.0f, 1.0f, amount);
        if (std::abs (amount - open) < 0.004f) return;
        open = amount;
        dirty = true;
    }

    void setFx (const Fx& f)
    {
        // formant: the vowel shapes the mouth (width, height), and the mouth never fully closes
        float w = 1.0f, h = 1.0f;
        if (f.formant > 0.001f)
        {
            static constexpr float widths[5]  { 1.0f, 1.12f, 1.22f, 0.6f, 0.45f };    // A E I O U
            static constexpr float heights[5] { 1.15f, 0.5f, 0.3f, 1.4f, 0.95f };
            const float v = juce::jlimit (0.0f, 4.0f, f.vowel);
            const int i = juce::jmin (3, (int) v);
            const float t = v - (float) i;
            w = 1.0f + (juce::jmap (t, widths[i], widths[i + 1]) - 1.0f) * f.formant;
            h = 1.0f + (juce::jmap (t, heights[i], heights[i + 1]) - 1.0f) * f.formant;
        }
        const float minOpen = 0.18f * f.formant;
        if (std::abs (w - mouthW) > 0.01f || std::abs (h - mouthH) > 0.01f || std::abs (minOpen - mouthMin) > 0.01f)
        {
            mouthW = w; mouthH = h; mouthMin = minOpen;
            dirty = true;
        }
        fx = f;
        if (dirty) { render(); dirty = false; headDirty = true; }
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        using namespace juce;
        auto r = getLocalBounds().toFloat();
        auto ir = r.reduced (3.0f);
        Path clip;
        clip.addRoundedRectangle (ir, 14.0f);
        const float sx = ir.getWidth() / (float) src.getWidth(), sy = ir.getHeight() / (float) src.getHeight();
        auto toScreen = [&] (Point<float> p) { return Point<float> (ir.getX() + p.x * sx, ir.getY() + p.y * sy); };
        {
            Graphics::ScopedSaveState s (g);
            g.reduceClipRegion (clip);
            g.setImageResamplingQuality (Graphics::highResamplingQuality);
            g.drawImage (out, ir, RectanglePlacement::fillDestination);

            drawReverb (g, ir);
            drawEchoes (g, ir, sx, sy, toScreen);
            drawFlanger (g, ir);
            drawEyes (g, sx, toScreen);
            drawVowel (g, sx, toScreen);

            // neon glow at the bottom that pulses with the gate
            ColourGradient glow (theme::lime.withAlpha (0.28f * open), r.getCentreX(), r.getBottom(),
                                 Colours::transparentBlack, r.getCentreX(), r.getBottom() - r.getHeight() * 0.45f, false);
            g.setGradientFill (glow);
            g.fillRect (r);
        }
        ColourGradient frame (theme::lime, r.getX(), r.getY(), theme::teal, r.getRight(), r.getBottom(), false);
        g.setGradientFill (frame);
        g.strokePath (clip, PathStrokeType (2.5f));
    }

private:
    //==============================================================================
    // effect visuals
    void drawReverb (juce::Graphics& g, juce::Rectangle<float> ir)
    {
        using namespace juce;
        if (fx.reverb < 0.01f) return;
        // blurred, slightly bigger copy of the face, breathing slowly: the "tail"
        const float grow = 1.02f + 0.07f * fx.reverbSize + 0.01f * std::sin (fx.time * 1.3f);
        g.setOpacity (jlimit (0.0f, 1.0f, 0.45f * fx.reverb));
        g.drawImage (blurred, ir.withSizeKeepingCentre (ir.getWidth() * grow, ir.getHeight() * grow), RectanglePlacement::fillDestination);
        g.setOpacity (1.0f);
        // haze around the edges
        ColourGradient mist (Colours::transparentBlack, ir.getCentreX(), ir.getCentreY() - ir.getHeight() * 0.08f,
                             theme::teal.withAlpha (0.35f * fx.reverb), ir.getX(), ir.getY(), true);
        mist.addColour (0.55 - 0.25 * fx.reverbSize, Colours::transparentBlack);
        g.setGradientFill (mist);
        g.fillRect (ir);
    }

    template <typename ToScreen>
    void drawEchoes (juce::Graphics& g, juce::Rectangle<float> ir, float sx, float sy, ToScreen toScreen)
    {
        using namespace juce;
        float total = 0.0f;
        for (auto a : fx.echoes) total += a;
        if (total < 0.01f) return;
        if (headDirty) { makeHead(); headDirty = false; }

        const auto hc = toScreen (geo.headCentre);
        for (int k = (int) fx.echoes.size(); k >= 1; --k)          // farthest first
        {
            const float a = jlimit (0.0f, 1.0f, fx.echoes[(size_t) k - 1]);
            if (a < 0.01f) continue;
            const float side = (k % 2 == 1) ? -1.0f : 1.0f;         // ping-pong: left, right, left, right
            const int bounce = (k + 1) / 2;                          // 1, 1, 2, 2
            const float scale = 0.86f - 0.12f * (float) (k - 1);
            const float dist = (118.0f + 60.0f * (float) (bounce - 1)) * sx;
            const float lift = -14.0f * (float) bounce * sy;
            const auto t = AffineTransform::scale (sx * scale, sy * scale)
                               .translated (hc.x - geo.headCentre.x * sx * scale + side * dist, hc.y - geo.headCentre.y * sy * scale + lift);
            g.setOpacity (jmin (1.0f, a * 0.85f));
            g.drawImageTransformed (head, t);
            g.setColour ((k % 2 == 1 ? theme::teal : theme::lime).withAlpha (a * 0.5f));
            g.drawImageTransformed (head, t, true);                 // neon tint
        }
        g.setOpacity (1.0f);
        // the real head stays on top
        g.drawImageTransformed (head, AffineTransform::scale (sx, sy).translated (ir.getX(), ir.getY()));
    }

    void drawFlanger (juce::Graphics& g, juce::Rectangle<float> ir)
    {
        using namespace juce;
        if (fx.flanger < 0.01f) return;
        const float lfo = std::sin (MathConstants<float>::twoPi * fx.flangerPhase);
        // sliding double image
        const float shift = lfo * 9.0f * fx.flanger;
        g.setOpacity (0.32f * fx.flanger);
        g.drawImage (out, ir.translated (shift, 0.0f), RectanglePlacement::fillDestination);
        g.setOpacity (1.0f);
        // comb stripes: their spacing breathes with the sweep, like the notches moving
        const float spacing = 7.0f + 9.0f * (0.5f + 0.5f * lfo);
        const float offset = std::fmod (fx.time * 40.0f, spacing);
        int band = 0;
        for (float y = ir.getY() - spacing + offset; y < ir.getBottom(); y += spacing, ++band)
        {
            g.setColour ((band % 2 == 0 ? theme::lime : Colour (0xffd04cff)).withAlpha (0.10f * fx.flanger));
            g.fillRect (ir.getX(), y, ir.getWidth(), spacing * 0.35f);
        }
    }

    template <typename ToScreen>
    void drawEyes (juce::Graphics& g, float sx, ToScreen toScreen)
    {
        using namespace juce;
        if (fx.phaser < 0.01f) return;
        const float r = geo.eyeRadius * sx * (0.75f + 0.25f * fx.phaser);
        const float spin = -MathConstants<float>::twoPi * fx.phaserPhase * 3.0f;
        for (auto c : { geo.eyeL, geo.eyeR })
        {
            const auto p = toScreen (c);
            auto disc = Rectangle<float> (r * 2.0f, r * 2.0f).withCentre (p);
            g.setColour (Colour (0xffd04cff).withAlpha (0.35f * fx.phaser));    // glow
            g.fillEllipse (disc.expanded (r * 0.45f));
            Graphics::ScopedSaveState s (g);
            Path eye; eye.addEllipse (disc);
            g.reduceClipRegion (eye);
            g.setColour (Colour (0xff0b0712).withAlpha (fx.phaser));
            g.fillEllipse (disc);
            for (int arm = 0; arm < 2; ++arm)                                   // two-armed Archimedean spiral
            {
                Path sp;
                const int steps = 90;
                for (int i = 0; i <= steps; ++i)
                {
                    const float t = (float) i / (float) steps;
                    const float ang = spin + (float) arm * MathConstants<float>::pi + t * MathConstants<float>::twoPi * 2.5f;
                    const Point<float> q (p.x + std::cos (ang) * r * t, p.y + std::sin (ang) * r * t);
                    if (i == 0) sp.startNewSubPath (q); else sp.lineTo (q);
                }
                g.setColour ((arm == 0 ? theme::lime : Colour (0xffd04cff)).withAlpha (fx.phaser));
                g.strokePath (sp, PathStrokeType (jmax (1.2f, r * 0.2f), PathStrokeType::curved, PathStrokeType::rounded));
            }
        }
    }

    template <typename ToScreen>
    void drawVowel (juce::Graphics& g, float sx, ToScreen toScreen)
    {
        using namespace juce;
        if (fx.formant < 0.01f) return;
        static const char* names[] { "A", "E", "I", "O", "U" };
        const int i = jlimit (0, 4, roundToInt (fx.vowel));
        const auto p = toScreen ({ geo.lipRight + 62.0f, geo.lipY - 6.0f });
        const float size = (16.0f + 14.0f * open) * sx;
        const float a = fx.formant * (0.35f + 0.65f * jmax (open, mouthMin * 3.0f));
        auto box = Rectangle<float> (size * 1.6f, size * 1.6f).withCentre (p);
        g.setColour (theme::bg.withAlpha (0.55f * a));
        g.fillEllipse (box);
        g.setColour (theme::lime.withAlpha (a));
        g.drawEllipse (box, 1.5f);
        g.setFont (theme::font (size, true));
        g.drawText (names[i], box, Justification::centred);
    }

    //==============================================================================
    static float smoothstep (float a, float b, float x)
    {
        const float t = juce::jlimit (0.0f, 1.0f, (x - a) / (b - a));
        return t * t * (3.0f - 2.0f * t);
    }

    float lipYAt (float x) const
    {
        const float half = (geo.lipRight - geo.lipLeft) * 0.5f;
        const float u = juce::jlimit (-1.0f, 1.0f, (x - geo.centreX) / half);
        return geo.lipY + geo.lipSag * (1.0f - u * u);
    }

    float mouthHalf() const { return (geo.lipRight - geo.lipLeft) * 0.5f * mouthW; }

    // how much of the jaw drop applies at (x, y): a rounded lens at the lips, the jaw lower down
    float weight (float x, float y) const
    {
        const float dx = std::abs (x - geo.centreX);
        const float u = dx / mouthHalf();
        const float lens = std::pow (juce::jmax (0.0f, 1.0f - u * u), 0.7f);
        const float jaw = juce::jmax (lens, 1.0f - smoothstep (geo.jawHalfW * 0.55f, geo.jawHalfW, dx));
        const float v = smoothstep (geo.lipY, geo.lipY + 60.0f, y);
        const float wx = lens + (jaw - lens) * v;
        const float wy = 1.0f - smoothstep (geo.chinY, geo.fadeEndY, y);
        return wx * wy;
    }

    static juce::Colour mixc (juce::Colour a, juce::Colour b, float t) { return a.interpolatedWith (b, juce::jlimit (0.0f, 1.0f, t)); }

    void render()
    {
        out = src.createCopy();
        const float o = juce::jmax (open, mouthMin);
        if (o <= 0.0f) return;

        const float d = o * geo.maxOpen * mouthH;
        const int x0 = (int) (geo.centreX - geo.jawHalfW - 2), x1 = (int) (geo.centreX + geo.jawHalfW + 2);
        const int y0 = (int) (geo.lipY - 1), y1 = juce::jmin (src.getHeight() - 1, (int) geo.fadeEndY + 2);

        const juce::Image::BitmapData in (src, juce::Image::BitmapData::readOnly);
        juce::Image::BitmapData od (out, juce::Image::BitmapData::writeOnly);

        const juce::Colour teeth (0xffe8e2d4), throat (0xff1a0507), mouthRed (0xff5a1418), tongue (0xffb0545a);

        for (int x = juce::jmax (0, x0); x <= juce::jmin (src.getWidth() - 1, x1); ++x)
        {
            const float lip = lipYAt ((float) x);
            const float openHere = d * weight ((float) x, lip + 0.5f);     // gap height at this column
            for (int y = y0; y <= y1; ++y)
            {
                if ((float) y < lip) continue;
                const float disp = d * weight ((float) x, (float) y);
                const float sy = (float) y - disp;
                if (sy >= lip)
                {
                    const int iy = (int) sy;
                    const float f = sy - (float) iy;
                    const auto a = in.getPixelColour (x, iy), b = in.getPixelColour (x, juce::jmin (iy + 1, src.getHeight() - 1));
                    od.setPixelColour (x, y, a.interpolatedWith (b, f));
                }
                else
                {
                    const float t = openHere > 0.5f ? ((float) y - lip) / openHere : 0.0f;   // 0 top .. 1 bottom
                    const float side = std::abs ((float) x - geo.centreX) / mouthHalf();
                    juce::Colour c = mixc (mouthRed, throat, 1.0f - std::abs (t - 0.5f) * 2.0f);
                    if (t > 0.72f) c = mixc (c, tongue, (t - 0.72f) / 0.28f * 0.8f);
                    if (t < 0.24f && side < 0.66f && openHere > 5.0f)                        // upper teeth
                    {
                        const float gap = std::abs (std::fmod ((float) x - geo.centreX + 400.0f, 9.0f) - 4.5f) < 0.7f ? 0.35f : 0.0f;
                        c = mixc (teeth, teeth.darker (0.6f), side * 0.8f + t * 2.2f + gap);
                    }
                    c = c.darker (juce::jmin (1.0f, side) * 0.8f);                           // corners in shadow
                    const float edge = juce::jmin ((float) y - lip, lip + openHere - (float) y);
                    if (edge < 1.0f)
                        c = mixc (in.getPixelColour (x, (int) lip), c, juce::jmax (0.0f, edge));
                    od.setPixelColour (x, y, c);
                }
            }
        }
    }

    // soft-edged ellipse around the head (alpha mask), made once
    void makeHeadMask()
    {
        mask.assign ((size_t) (src.getWidth() * src.getHeight()), 0.0f);
        for (int y = 0; y < src.getHeight(); ++y)
            for (int x = 0; x < src.getWidth(); ++x)
            {
                const float dx = ((float) x - geo.headCentre.x) / geo.headRx, dy = ((float) y - geo.headCentre.y) / geo.headRy;
                const float d = std::sqrt (dx * dx + dy * dy);
                mask[(size_t) (y * src.getWidth() + x)] = 1.0f - smoothstep (0.86f, 1.0f, d);
            }
    }

    // the current face (with its mouth) cut out by the mask
    void makeHead()
    {
        head = juce::Image (juce::Image::ARGB, src.getWidth(), src.getHeight(), true);
        const juce::Image::BitmapData in (out, juce::Image::BitmapData::readOnly);
        juce::Image::BitmapData hd (head, juce::Image::BitmapData::writeOnly);
        for (int y = 0; y < src.getHeight(); ++y)
            for (int x = 0; x < src.getWidth(); ++x)
            {
                const float m = mask[(size_t) (y * src.getWidth() + x)];
                if (m > 0.0f) hd.setPixelColour (x, y, in.getPixelColour (x, y).withMultipliedAlpha (m));
            }
    }

    // cheap blur: shrink, then scale back up smoothly
    void makeBlur()
    {
        auto small = src.rescaled (src.getWidth() / 10, src.getHeight() / 10, juce::Graphics::highResamplingQuality);
        blurred = small.rescaled (src.getWidth(), src.getHeight(), juce::Graphics::highResamplingQuality);
    }

    juce::Image src, out, head, blurred;
    std::vector<float> mask;
    Geometry geo;
    Fx fx;
    float open = 0.0f, mouthW = 1.0f, mouthH = 1.0f, mouthMin = 0.0f;
    bool dirty = true, headDirty = true;
};
