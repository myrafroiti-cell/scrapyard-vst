// Loads the built Scrapyard.vst3 like a DAW would, then checks:
//  1. silence when the host is stopped (no MIDI, Run off)
//  2. MIDI notes C1..G#1 make sound
//  3. tempo sync: with the host playing, sequencer hits land on the host's 16th-note grid
//     at two tempos, and the step follows the host's song position after a jump
//  4. state save / restore
//  5. editor opens; a snapshot is written to a PNG
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <iostream>

using namespace juce;

struct FakeHost : public AudioPlayHead
{
    double bpm = 120, ppq = 0;
    bool playing = false;
    Optional<PositionInfo> getPosition() const override
    {
        PositionInfo p;
        p.setBpm (bpm);
        p.setIsPlaying (playing);
        p.setPpqPosition (ppq);
        p.setTimeSignature (TimeSignature { 4, 4 });
        return p;
    }
};

static int failures = 0;
static void check (bool ok, const String& what)
{
    std::cout << (ok ? "  ok    " : "  FAIL  ") << what << std::endl;
    if (! ok) ++failures;
}

int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI gui;
    if (argc < 2) { std::cout << "usage: host_test <path to Scrapyard.vst3> [snapshot.png]\n"; return 2; }

    AudioPluginFormatManager fm;
    fm.addFormat (new VST3PluginFormat());
    OwnedArray<PluginDescription> found;
    VST3PluginFormat vst3;
    vst3.findAllTypesForFile (found, argv[1]);
    check (found.size() == 1, "VST3 found: " + (found.isEmpty() ? String ("none") : found[0]->name + " (" + found[0]->category + ")"));
    if (found.isEmpty()) return 1;
    check (found[0]->isInstrument, "registered as an instrument");

    String err;
    const double sr = 48000;
    const int block = 512;
    auto plugin = fm.createPluginInstance (*found[0], sr, block, err);
    check (plugin != nullptr, "instance created " + err);
    if (! plugin) return 1;

    FakeHost host;
    plugin->setPlayHead (&host);
    plugin->setPlayConfigDetails (0, 2, sr, block);
    plugin->prepareToPlay (sr, block);

    AudioBuffer<float> buf (2, block);
    MidiBuffer midi;

    auto runBlocks = [&] (int blocks, std::vector<float>* env = nullptr) {
        float peak = 0;
        for (int b = 0; b < blocks; ++b)
        {
            buf.clear();
            plugin->processBlock (buf, midi);
            midi.clear();
            const float m = buf.getMagnitude (0, block);
            peak = jmax (peak, m);
            if (env) env->push_back (m);
            if (host.playing) host.ppq += block / sr * host.bpm / 60.0;
        }
        return peak;
    };

    std::cout << "\nTransport" << std::endl;
    check (runBlocks (200) < 1e-4f, "silent while host is stopped");

    std::cout << "\nMIDI" << std::endl;
    for (int note = 36; note <= 44; ++note)
    {
        runBlocks (100);
        midi.addEvent (MidiMessage::noteOn (1, note, (uint8) 110), 100);
        const float pk = runBlocks (40);
        check (pk > 0.005f && pk <= 1.0f, MidiMessage::getMidiNoteName (note, true, true, 3) + " plays (peak " + String (pk, 3) + ")");
    }

    // Tempo sync: load a known pattern through the plugin state (Hat on steps 1, 5, 9, 13,
    // nothing else, Mutate 0) and check each hit starts on the exact sample the host grid predicts.
    {
        // The host wraps the plugin's own state in a VST3PluginState XML (base64 "IComponent").
        MemoryBlock hostState;
        plugin->getStateInformation (hostState);
        auto head = AudioProcessor::getXmlFromBinary (hostState.getData(), (int) hostState.getSize());
        auto* comp = head ? head->getChildByName ("IComponent") : nullptr;
        MemoryBlock inner;
        check (comp != nullptr && inner.fromBase64Encoding (comp->getAllSubText()), "plugin state found inside the VST3 host state");

        auto xml = AudioProcessor::getXmlFromBinary (inner.getData(), (int) inner.getSize());
        auto tree = ValueTree::fromXml (*xml);
        StringArray pads, voice;
        for (int s = 0; s < 16; ++s)
        {
            for (int q = 0; q < 8; ++q) pads.add (q == 2 && s % 4 == 0 ? "0.9" : "0");
            voice.add ("0"); voice.add ("0");
        }
        auto pat = tree.getChildWithName ("PATTERN");
        check (pat.isValid(), "pattern stored in plugin state");
        pat.setProperty ("pads", pads.joinIntoString (" "), nullptr);
        pat.setProperty ("voice", voice.joinIntoString (" "), nullptr);
        for (auto child : tree)
        {
            if (child["id"].toString() == "mutate" || child["id"].toString() == "space")
                child.setProperty ("value", 0.0, nullptr);
            if (child["id"].toString() == "mat3")
                child.setProperty ("value", 19, nullptr); // Hat: short, so each hit starts from silence
        }
        MemoryBlock newInner;
        AudioProcessor::copyXmlToBinary (*tree.createXml(), newInner);
        comp->deleteAllTextElements();
        comp->addTextElement (newInner.toBase64Encoding());
        MemoryBlock out;
        AudioProcessor::copyXmlToBinary (*head, out);
        plugin->setStateInformation (out.getData(), (int) out.getSize());
    }

    auto syncTest = [&] (double bpm, double startPpq) {
        runBlocks (600); // let tails die
        host.bpm = bpm; host.ppq = startPpq; host.playing = true;
        const int total = (int) (2 * 4 * 60.0 / bpm * sr);  // 2 bars
        std::vector<float> mono;
        while ((int) mono.size() < total)
        {
            buf.clear();
            plugin->processBlock (buf, midi);
            for (int i = 0; i < block; ++i) mono.push_back (std::abs (buf.getSample (0, i)) + std::abs (buf.getSample (1, i)));
            host.ppq += block / sr * bpm / 60.0;
        }
        host.playing = false;

        // expected kick positions: every beat (quarter note), relative to startPpq
        const double samplesPerBeat = 60.0 / bpm * sr;
        std::vector<double> expected;
        for (double beat = std::ceil (startPpq - 1e-9); (beat - startPpq) * samplesPerBeat < total - 2000; beat += 1.0)
            expected.push_back ((beat - startPpq) * samplesPerBeat);

        int hit = 0; double worst = 0;
        for (double e : expected)
        {
            // first sample above threshold after the expected position (search a 5 ms window from 1 ms early)
            const int from = jmax (0, (int) e - 48), to = jmin ((int) mono.size(), (int) e + 240);
            int first = -1;
            for (int i = from; i < to; ++i) if (mono[(size_t) i] > 0.01f) { first = i; break; }
            if (first >= 0)
            {
                // the plugin's look-ahead limiter adds a fixed 72-sample (1.5 ms) delay at 48 kHz
                const double err = std::abs ((first - 72) - e);
                worst = jmax (worst, err);
                if (err <= 4.0) ++hit; // < 0.1 ms: sub-sample step position + click rise time
            }
        }
        check (hit == (int) expected.size(),
               String (bpm, 0) + " BPM from PPQ " + String (startPpq, 2) + ": " + String (hit) + "/" + String ((int) expected.size())
               + " hits on the host's beat grid (worst error " + String (worst, 0) + " samples)");
    };

    std::cout << "\nTempo sync (sample-accurate)" << std::endl;
    syncTest (120.0, 0.0);
    syncTest (174.0, 0.0);
    syncTest (87.5, 0.0);
    syncTest (140.0, 2.0);   // song-position jump: host starts on beat 3
    syncTest (128.0, 7.25);  // host starts between steps; first hit must wait for the next beat

    std::cout << "\nState" << std::endl;
    MemoryBlock state;
    plugin->getStateInformation (state);
    check (state.getSize() > 100, "state saved (" + String ((int) state.getSize()) + " bytes)");
    plugin->setStateInformation (state.getData(), (int) state.getSize());
    MemoryBlock again;
    plugin->getStateInformation (again);
    check (again == state, "state restored identically");
    check (plugin->getParameters().size() >= 37 && plugin->getParameters().size() < 60, String (plugin->getParameters().size()) + " automatable parameters exposed");

    std::cout << "\nEditor" << std::endl;
    std::unique_ptr<AudioProcessorEditor> ed (plugin->createEditorIfNeeded());
    check (ed != nullptr, "editor opens (" + (ed ? String (ed->getWidth()) + "x" + String (ed->getHeight()) : String()) + ")");
    if (ed && argc > 2)
    {
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
        File out (argv[2]);
        out.deleteFile();
        FileOutputStream os (out);
        PNGImageFormat().writeImageToStream (img, os);
        std::cout << "  snapshot -> " << out.getFullPathName() << std::endl;
    }
    ed.reset();
    plugin->releaseResources();
    plugin.reset();

    std::cout << "\n" << (failures ? "FAILED: " + String (failures) : String ("ALL PASSED")) << std::endl;
    return failures ? 1 : 0;
}
