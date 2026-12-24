// R-Kost — colours (taken from the jacket in the photo: lime, teal, blue) and the knob look.
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace theme
{
inline const juce::Colour bg      { 0xff0e1012 };
inline const juce::Colour panel   { 0xff171a1d };
inline const juce::Colour panelHi { 0xff22272b };
inline const juce::Colour lime    { 0xffb8f03a };
inline const juce::Colour teal    { 0xff2fd0c8 };
inline const juce::Colour blue    { 0xff2f7de0 };
inline const juce::Colour text    { 0xffe6ece8 };
inline const juce::Colour textDim { 0xff8a948e };

inline juce::Font font (float h, bool bold = false)
{
    return juce::Font (juce::FontOptions (h, bold ? juce::Font::bold : juce::Font::plain));
}
}

class RKostLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    RKostLookAndFeel()
    {
        using namespace juce;
        setColour (Slider::textBoxTextColourId, theme::text);
        setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
        setColour (Slider::textBoxBackgroundColourId, Colours::transparentBlack);
        setColour (ComboBox::backgroundColourId, theme::panelHi);
        setColour (ComboBox::textColourId, theme::text);
        setColour (ComboBox::outlineColourId, theme::lime.withAlpha (0.4f));
        setColour (ComboBox::arrowColourId, theme::lime);
        setColour (PopupMenu::backgroundColourId, theme::panel);
        setColour (PopupMenu::textColourId, theme::text);
        setColour (PopupMenu::highlightedBackgroundColourId, theme::lime.withAlpha (0.25f));
        setColour (PopupMenu::highlightedTextColourId, theme::lime);
        setColour (PopupMenu::headerTextColourId, theme::teal);
        setColour (TextButton::buttonColourId, theme::panelHi);
        setColour (TextButton::buttonOnColourId, theme::lime);
        setColour (TextButton::textColourOffId, theme::text);
        setColour (TextButton::textColourOnId, theme::bg);
        setColour (TooltipWindow::backgroundColourId, theme::panelHi);
        setColour (TooltipWindow::textColourId, theme::text);
    }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override
    {
        using namespace juce;
        auto r = Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (4.0f);
        const float size = jmin (r.getWidth(), r.getHeight());
        r = r.withSizeKeepingCentre (size, size);
        const auto c = r.getCentre();
        const float radius = size * 0.5f, track = 4.0f;
        const float angle = startAngle + pos * (endAngle - startAngle);

        Path bgArc;
        bgArc.addCentredArc (c.x, c.y, radius - track, radius - track, 0.0f, startAngle, endAngle, true);
        g.setColour (theme::panelHi.brighter (0.15f));
        g.strokePath (bgArc, PathStrokeType (track, PathStrokeType::curved, PathStrokeType::rounded));

        Path valArc;
        valArc.addCentredArc (c.x, c.y, radius - track, radius - track, 0.0f, startAngle, angle, true);
        g.setGradientFill (ColourGradient (theme::teal, r.getX(), r.getBottom(), theme::lime, r.getRight(), r.getY(), false));
        g.strokePath (valArc, PathStrokeType (track, PathStrokeType::curved, PathStrokeType::rounded));

        const float knobR = radius - track * 2.6f;
        g.setGradientFill (ColourGradient (theme::panelHi.brighter (0.25f), c.x, c.y - knobR, theme::bg, c.x, c.y + knobR, false));
        g.fillEllipse (Rectangle<float> (knobR * 2, knobR * 2).withCentre (c));

        const Point<float> tip (c.x + std::sin (angle) * (knobR - 3.0f), c.y - std::cos (angle) * (knobR - 3.0f));
        g.setColour (theme::lime);
        g.drawLine ({ c.getPointOnCircumference (knobR * 0.25f, angle), tip }, 2.2f);
    }

    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down) override
    {
        auto r = b.getLocalBounds().toFloat().reduced (0.5f);
        const bool on = b.getToggleState();
        g.setColour (on ? theme::lime : (down ? theme::panelHi.brighter (0.2f) : (over ? theme::panelHi.brighter (0.1f) : theme::panelHi)));
        g.fillRoundedRectangle (r, 5.0f);
        g.setColour ((on ? theme::lime : theme::lime.withAlpha (0.35f)));
        g.drawRoundedRectangle (r, 5.0f, 1.0f);
    }

    juce::Font getTextButtonFont (juce::TextButton&, int h) override { return theme::font (juce::jmin (13.0f, (float) h * 0.55f), true); }
    juce::Font getComboBoxFont (juce::ComboBox&) override { return theme::font (14.0f, true); }
    juce::Font getPopupMenuFont() override { return theme::font (14.0f); }
    juce::Label* createSliderTextBox (juce::Slider& s) override
    {
        auto* l = LookAndFeel_V4::createSliderTextBox (s);
        l->setFont (theme::font (12.0f));
        l->setColour (juce::Label::outlineColourId, juce::Colours::transparentBlack);
        l->setColour (juce::Label::outlineWhenEditingColourId, theme::lime);
        l->setColour (juce::Label::textColourId, theme::text);
        return l;
    }
};
