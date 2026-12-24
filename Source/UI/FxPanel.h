// R-Kost — one effect module: title, on/off switch, and a row of small knobs.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "Theme.h"

class FxModule final : public juce::Component
{
public:
    struct KnobSpec { const char* paramId; const char* label; const char* tip; };

    FxModule (juce::AudioProcessorValueTreeState& s, const juce::String& titleText, const char* onParamId,
              std::initializer_list<KnobSpec> specs, const juce::String& faceHint)
        : state (s), title (titleText), onParam (s.getRawParameterValue (onParamId))
    {
        power.setClickingTogglesState (true);
        power.setTooltip ("Turn " + titleText + " on / off. On the face: " + faceHint);
        powerAttach = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (s, onParamId, power);
        addAndMakeVisible (power);

        for (const auto& k : specs)
        {
            auto knob = std::make_unique<Knob>();
            knob->slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 56, 14);
            knob->slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
            knob->slider.setTooltip (k.tip);
            knob->attach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (s, k.paramId, knob->slider);
            knob->label.setText (k.label, juce::dontSendNotification);
            knob->label.setJustificationType (juce::Justification::centred);
            knob->label.setFont (theme::font (10.5f, true));
            knob->label.setColour (juce::Label::textColourId, theme::textDim);
            addAndMakeVisible (knob->slider);
            addAndMakeVisible (knob->label);
            knobs.push_back (std::move (knob));
        }
    }

    bool isOn() const { return onParam->load() > 0.5f; }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat().reduced (0.5f);
        const bool on = isOn();
        g.setColour (theme::panel);
        g.fillRoundedRectangle (r, 10.0f);
        g.setColour (on ? theme::lime.withAlpha (0.6f) : theme::lime.withAlpha (0.12f));
        g.drawRoundedRectangle (r, 10.0f, on ? 1.5f : 1.0f);
        g.setColour (on ? theme::lime : theme::teal);
        g.setFont (theme::font (12.0f, true));
        g.drawText (title, getLocalBounds().reduced (12, 8).removeFromTop (20), juce::Justification::centredLeft);
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (8, 8);
        auto top = r.removeFromTop (22);
        power.setBounds (top.removeFromRight (42).withSizeKeepingCentre (42, 20));
        r.removeFromTop (4);
        const int w = r.getWidth() / juce::jmax (1, (int) knobs.size());
        for (auto& k : knobs)
        {
            auto col = r.removeFromLeft (w);
            k->label.setBounds (col.removeFromTop (14));
            k->slider.setBounds (col);
        }
    }

    void refresh() { const bool on = isOn(); if (on != shownOn) { shownOn = on; repaint(); } }

private:
    struct Knob
    {
        juce::Slider slider { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow };
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attach;
    };

    juce::AudioProcessorValueTreeState& state;
    juce::String title;
    std::atomic<float>* onParam;
    juce::TextButton power { "ON" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> powerAttach;
    std::vector<std::unique_ptr<Knob>> knobs;
    bool shownOn = false;
};
