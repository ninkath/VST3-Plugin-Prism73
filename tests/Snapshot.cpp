// Renders the PRISM 73 editor to a PNG. usage: Prism73_Snapshot out.png [era 0..2]
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "PluginEditor.h"

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::File outFile (argc > 1 ? argv[1] : "prism73.png");

    PrismProcessor proc;
    proc.setPlayConfigDetails (1, 2, 48000.0, 512);
    proc.setCurrentProgram (argc > 2 ? juce::String (argv[2]).getIntValue() : 0);
    if (auto* p = proc.apvts.getParameter ("gate")) p->setValueNotifyingHost (p->convertTo0to1 (-55.0f));
    proc.prepareToPlay (48000.0, 512);

    // Some playing so the meters show something
    juce::AudioBuffer<float> buf (2, 512);
    juce::MidiBuffer midi;
    for (int b = 0; b < 60; ++b)
    {
        for (int i = 0; i < 512; ++i)
        {
            const double t = ((b * 512 + i) % 24000) / 48000.0;
            const float v = 0.3f * (float) (std::exp (-t * 3.0) * std::sin (6.2831853 * 196.0 * t));
            buf.setSample (0, i, v); buf.setSample (1, i, v);
        }
        proc.processBlock (buf, midi);
    }

    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditorAndMakeActive());
    ed->setSize (RigPanel::designWidth, RigPanel::designHeight);

    auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
    outFile.deleteFile();
    juce::FileOutputStream os (outFile);
    juce::PNGImageFormat().writeImageToStream (img, os);
    std::printf ("wrote %s, era '%s', latency %d\n", outFile.getFullPathName().toRawUTF8(),
                 proc.getProgramName (proc.getCurrentProgram()).toRawUTF8(), proc.getLatencySamples());
    return 0;
}
