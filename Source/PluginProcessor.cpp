#include "PluginProcessor.h"
#include "PluginEditor.h"

RKostProcessor::RKostProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "RKost", createLayout())
{
    for (int i = 0; i < rkost::maxSteps; ++i)
        stepParams[i] = apvts.getRawParameterValue (ids::step (i));
    pRate   = apvts.getRawParameterValue (ids::rate);
    pSteps  = apvts.getRawParameterValue (ids::numSteps);
    pLength = apvts.getRawParameterValue (ids::length);
    pA      = apvts.getRawParameterValue (ids::attack);
    pD      = apvts.getRawParameterValue (ids::decay);
    pS      = apvts.getRawParameterValue (ids::sustain);
    pR      = apvts.getRawParameterValue (ids::release);
    pDepth  = apvts.getRawParameterValue (ids::depth);
    pSwing  = apvts.getRawParameterValue (ids::swing);
    pTie    = apvts.getRawParameterValue (ids::tie);
    pStereo = apvts.getRawParameterValue (ids::stereo);
    pMix    = apvts.getRawParameterValue (ids::mix);
    pOut    = apvts.getRawParameterValue (ids::output);
    pBypass = apvts.getRawParameterValue (ids::bypass);
}

bool RKostProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return layouts.getMainInputChannelSet() == out;
}

void RKostProcessor::prepareToPlay (double sr, int samplesPerBlock)
{
    sampleRate = sr;
    engine.prepare (sr);
    fxEngine.prepare (sr);
    envBuffer.assign ((size_t) juce::jmax (512, samplesPerBlock), 0.0f);
    internalPpq = 0.0;
}

rkost::GateParams RKostProcessor::readParams() const
{
    rkost::GateParams p;
    for (int i = 0; i < rkost::maxSteps; ++i) p.steps[(size_t) i] = stepParams[i]->load() > 0.5f;
    p.rate      = (int) pRate->load();
    p.numSteps  = (int) pSteps->load();
    p.length    = pLength->load();
    p.attackMs  = pA->load();
    p.decayMs   = pD->load();
    p.sustain   = pS->load();
    p.releaseMs = pR->load();
    p.depth     = pDepth->load();
    p.swing     = pSwing->load();
    p.tie       = pTie->load() > 0.5f;
    p.stereo    = pStereo->load();
    p.mix       = pMix->load();
    p.outGain   = juce::Decibels::decibelsToGain (pOut->load());
    return p;
}

rkost::FxParams RKostProcessor::readFxParams() const
{
    auto v = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };
    rkost::FxParams f;
    f.formantOn = v (ids::formantOn) > 0.5f;  f.vowel = v (ids::vowel);  f.formantSweep = v (ids::formantSweep);  f.formantMix = v (ids::formantMix);
    f.phaserOn = v (ids::phaserOn) > 0.5f;    f.phaserRate = v (ids::phaserRate);  f.phaserDepth = v (ids::phaserDepth);
    f.phaserFeedback = v (ids::phaserFeedback);  f.phaserMix = v (ids::phaserMix);
    f.flangerOn = v (ids::flangerOn) > 0.5f;  f.flangerRate = v (ids::flangerRate);  f.flangerDepth = v (ids::flangerDepth);
    f.flangerFeedback = v (ids::flangerFeedback);  f.flangerMix = v (ids::flangerMix);
    f.delayOn = v (ids::delayOn) > 0.5f;      f.delayTime = (int) v (ids::delayTime);  f.delayFeedback = v (ids::delayFeedback);  f.delayMix = v (ids::delayMix);
    f.reverbOn = v (ids::reverbOn) > 0.5f;    f.reverbSize = v (ids::reverbSize);  f.reverbTone = v (ids::reverbTone);  f.reverbMix = v (ids::reverbMix);
    return f;
}

void RKostProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    for (int c = getTotalNumInputChannels(); c < getTotalNumOutputChannels(); ++c)
        buffer.clear (c, 0, n);

    // ---- tempo: follow the host when it plays, otherwise run an internal clock (host BPM or 140) ----
    double bpm = 140.0, ppq = internalPpq;
    bool hostPlaying = false;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) if (*b > 1.0) bpm = *b;
            if (pos->getIsPlaying())
                if (auto hp = pos->getPpqPosition()) { ppq = *hp; hostPlaying = true; }
        }
    const double ppqPerSample = bpm / (60.0 * sampleRate);
    uiBpm.store (bpm, std::memory_order_relaxed);
    internalPpq = (hostPlaying ? ppq : internalPpq) + ppqPerSample * n;

    if (pBypass->load() > 0.5f)
    {
        uiEnv.store (1.0f); uiStep.store (-1);
        return;
    }

    const auto p = readParams();
    const auto f = readFxParams();
    auto* const* ch = buffer.getArrayOfWritePointers();
    const int numCh = buffer.getNumChannels();

    // gate, then the effects, in chunks that fit the envelope buffer (hosts may send bigger blocks than promised)
    float* chunk[2] { nullptr, nullptr };
    for (int start = 0; start < n; start += (int) envBuffer.size())
    {
        const int len = juce::jmin ((int) envBuffer.size(), n - start);
        for (int c = 0; c < juce::jmin (2, numCh); ++c) chunk[c] = ch[c] + start;
        engine.process (chunk, juce::jmin (2, numCh), len, ppq + ppqPerSample * start, ppqPerSample, p, envBuffer.data());
        fxEngine.process (chunk, juce::jmin (2, numCh), len, envBuffer.data(), bpm, f);
    }

    uiPhaserLfo.store (fxEngine.phaserLfo(), std::memory_order_relaxed);
    uiFlangerLfo.store (fxEngine.flangerLfo(), std::memory_order_relaxed);
    uiVowel.store (fxEngine.vowel(), std::memory_order_relaxed);

    uiEnv.store (engine.envLeft(), std::memory_order_relaxed);
    uiEnvRight.store (engine.envRight(), std::memory_order_relaxed);
    uiStep.store (engine.currentStep(), std::memory_order_relaxed);
}

void RKostProcessor::setCurrentProgram (int index)
{
    const auto& list = factoryPresets();
    if (! juce::isPositiveAndBelow (index, (int) list.size())) return;
    currentProgram = index;
    currentPresetUi.store (index);
    applyPreset (apvts, list[(size_t) index]);
}

const juce::String RKostProcessor::getProgramName (int index)
{
    const auto& list = factoryPresets();
    if (! juce::isPositiveAndBelow (index, (int) list.size())) return {};
    return juce::String (list[(size_t) index].bank) + " - " + list[(size_t) index].name;
}

void RKostProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("preset", currentProgram, nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void RKostProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto tree = juce::ValueTree::fromXml (*xml);
            currentProgram = (int) tree.getProperty ("preset", 0);
            currentPresetUi.store (currentProgram);
            apvts.replaceState (tree);
            // re-announce every value: a switch the host had set to an in-between value (e.g. 0.3) would
            // otherwise keep showing that value in the host after the restore
            for (auto* param : getParameters())
                if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (param))
                    rp->sendValueChangedMessageToListeners (rp->getValue());
        }
}

juce::AudioProcessorEditor* RKostProcessor::createEditor() { return new RKostEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new RKostProcessor(); }
