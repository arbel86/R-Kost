// Dev tool: renders the editor to PNG files, no audio needed.
//   RKostSnapshot <output folder>
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"

static void setParam (RKostProcessor& p, const juce::String& id, float realValue)
{
    if (auto* prm = p.apvts.getParameter (id)) prm->setValueNotifyingHost (prm->convertTo0to1 (realValue));
}

static void shoot (juce::Component& c, const juce::File& f)
{
    auto img = c.createComponentSnapshot (c.getLocalBounds(), true, 1.0f);
    f.deleteFile();
    juce::FileOutputStream out (f);
    juce::PNGImageFormat().writeImageToStream (img, out);
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    const juce::File dir (argc > 1 ? juce::String (argv[1]) : juce::File::getCurrentWorkingDirectory().getFullPathName());
    RKostProcessor proc;
    proc.setCurrentProgram (0);
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    auto* editor = dynamic_cast<RKostEditor*> (ed.get());
    auto tick = [&] (int frames, float env) { for (int i = 0; i < frames; ++i) { proc.uiEnv.store (env); editor->snapshotTick(); } };

    proc.uiStep.store (4);
    tick (30, 1.0f);
    shoot (*editor, dir.getChildFile ("fx_none.png"));

    // delay + phaser: the gate pulsed a moment ago, so the echoes carry it
    setParam (proc, ids::delayOn, 1); setParam (proc, ids::delayFeedback, 0.6f); setParam (proc, ids::delayMix, 0.6f);
    setParam (proc, ids::phaserOn, 1);
    proc.uiPhaserLfo.store (0.3f);
    for (int i = 0; i < 120; ++i) tick (1, (i / 8) % 2 == 0 ? 1.0f : 0.0f);
    tick (1, 1.0f);
    shoot (*editor, dir.getChildFile ("fx_delay_phaser.png"));

    // formant (O) + flanger + reverb
    setParam (proc, ids::delayOn, 0); setParam (proc, ids::phaserOn, 0);
    setParam (proc, ids::formantOn, 1); setParam (proc, ids::flangerOn, 1); setParam (proc, ids::reverbOn, 1);
    proc.uiVowel.store (3.0f); proc.uiFlangerLfo.store (0.25f);
    tick (30, 0.8f);
    shoot (*editor, dir.getChildFile ("fx_formant_flanger_reverb.png"));

    // vowels close up: A E I O U
    for (int v = 0; v < 5; ++v)
    {
        setParam (proc, ids::flangerOn, 0); setParam (proc, ids::reverbOn, 0);
        proc.uiVowel.store ((float) v);
        tick (20, 0.8f);
        shoot (*editor, dir.getChildFile ("vowel_" + juce::String (v) + ".png"));
    }
    return 0;
}
