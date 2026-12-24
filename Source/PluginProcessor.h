#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "Parameters.h"
#include "Presets.h"

class RKostProcessor final : public juce::AudioProcessor
{
public:
    RKostProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 8.0; }   // delay + reverb tails

    // factory presets are also exposed as host programs
    int getNumPrograms() override { return (int) factoryPresets().size(); }
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;

    // for the UI (written by the audio thread)
    std::atomic<float> uiEnv { 0.0f }, uiEnvRight { 0.0f };
    std::atomic<int>   uiStep { -1 };
    std::atomic<int>   currentPresetUi { 0 };
    std::atomic<double> uiBpm { 140.0 };
    std::atomic<float> uiPhaserLfo { 0.0f }, uiFlangerLfo { 0.0f }, uiVowel { 1.0f };

private:
    rkost::GateParams readParams() const;
    rkost::FxParams readFxParams() const;

    rkost::GateEngine engine;
    rkost::FxEngine fxEngine;
    std::vector<float> envBuffer;
    double sampleRate = 44100.0;
    double internalPpq = 0.0;
    int currentProgram = 0;

    std::atomic<float>* stepParams[rkost::maxSteps] {};
    std::atomic<float>* pRate = nullptr, * pSteps = nullptr, * pLength = nullptr, * pA = nullptr, * pD = nullptr,
                      * pS = nullptr, * pR = nullptr, * pDepth = nullptr, * pSwing = nullptr, * pTie = nullptr,
                      * pStereo = nullptr, * pMix = nullptr, * pOut = nullptr, * pBypass = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RKostProcessor)
};
