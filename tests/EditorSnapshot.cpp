// Renders the plug-in editor offscreen to a PNG (compiled straight from the sources).
#include "../Source/plugin/PluginProcessor.h"
#include <juce_gui_basics/juce_gui_basics.h>
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter();
int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    std::unique_ptr<juce::AudioProcessor> p (createPluginFilter());
    p->prepareToPlay (48000, 512);
    if (argc > 3)
    {
        auto* sp = dynamic_cast<ScrapyardProcessor*> (p.get());
        const bool ok = sp->loadVoiceFile (juce::File (argv[3]));
        std::printf ("voice load: %s (%d samples, %s)\n", ok ? "ok" : "FAILED", (int) sp->displayVoice().size(), sp->voiceName().toRawUTF8());
        juce::AudioBuffer<float> vb (2, 512); juce::MidiBuffer vm;
        vm.addEvent (juce::MidiMessage::noteOn (1, 44, (juce::uint8) 120), 0);
        float pk = 0;
        for (int i = 0; i < 60; ++i) { vb.clear(); sp->processBlock (vb, vm); vm.clear(); pk = std::max (pk, vb.getMagnitude (0, 512)); }
        std::printf ("voice grains after load: peak %.3f %s\n", pk, pk > 0.005f ? "ok" : "FAILED");
    }
    std::unique_ptr<juce::AudioProcessorEditor> ed (p->createEditor());
    // light a few pads so the flash state is visible
    juce::AudioBuffer<float> b (2, 512); juce::MidiBuffer m;
    m.addEvent (juce::MidiMessage::noteOn (1, 38, (juce::uint8) 100), 0);
    p->processBlock (b, m);
    juce::Thread::sleep (50);
    ed->setBounds (ed->getBounds()); // layout
    auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, argc > 2 ? std::atof (argv[2]) : 1.0f);
    juce::File out (argv[1]); out.deleteFile();
    juce::FileOutputStream os (out);
    juce::PNGImageFormat().writeImageToStream (img, os);
    ed.reset(); p.reset();
    return 0;
}
