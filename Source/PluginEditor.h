// R-Kost — editor.
//   left:  the face (mouth opens with the gate)
//   right: header (title, preset bar, bypass)
//          PATTERN: tools (random / invert / shift / clear) + 32-step grid
//          RHYTHM:  rate, steps, length, swing, depth
//          ENVELOPE: curve + attack, decay, sustain, release, tie
//          OUTPUT:  stereo, mix, output + R-Bell logo (link to SoundCloud)
//   bottom: effects row (formant, phaser, flanger, delay, reverb)
#pragma once

#include "PluginProcessor.h"
#include "UI/Theme.h"
#include "UI/FaceView.h"
#include "UI/Controls.h"
#include "UI/FxPanel.h"
#include "UI/LogoLink.h"

class RKostEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit RKostEditor (RKostProcessor&);
    ~RKostEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void snapshotTick() { timerCallback(); }   // used by the snapshot dev tool

private:
    struct Knob
    {
        juce::Slider slider { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow };
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attach;
    };

    void timerCallback() override;
    void addKnob (Knob&, const char* paramId, const juce::String& name, const juce::String& tip);
    void placeKnob (Knob&, juce::Rectangle<int>);
    void loadPreset (int index);
    int  matchingPreset() const;
    void showSizeMenu();
    float scale() const;
    void patternTool (int which);   // 0 random 1 invert 2 shift left 3 shift right 4 clear
    void updateFaceFx();            // tells the face what the effects are doing

    RKostProcessor& proc;
    RKostLookAndFeel lnf;
    juce::TooltipWindow tooltips { this, 600 };

    FaceView face;
    StepGrid grid;
    EnvelopeView envView;
    PresetBar presetBar;
    LogoLink logoLink;

    juce::ComboBox rateBox;
    juce::Label rateLabel;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> rateAttach;

    Knob steps, length, swing, depth, attack, decay, sustain, release, stereo, mix, output;

    juce::TextButton tieButton { "TIE" }, bypassButton { "BYPASS" }, sizeButton { "100%" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> tieAttach, bypassAttach;
    juce::TextButton toolRandom { "RANDOM" }, toolInvert { "INVERT" }, toolLeft { "<<" }, toolRight { ">>" }, toolClear { "CLEAR" };

    std::unique_ptr<FxModule> formantFx, phaserFx, flangerFx, delayFx, reverbFx;
    std::array<float, 600> envHistory {};   // gate envelope, one value per frame (60 fps), for the delay echoes
    int envPos = 0;

    juce::Rectangle<int> faceArea, patternArea, rhythmArea, envArea, outArea;
    float mouth = 0.0f;
    int slowTick = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RKostEditor)
};
