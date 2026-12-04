#pragma once
#include "../dsp/Materials.h"
#include <juce_audio_processors/juce_audio_processors.h>

namespace scrap::params
{
// Knob definitions: id, label, min, max, default, integer?
struct KnobDef { const char* id; const char* label; float min, max, def; bool integer; };

inline const std::vector<KnobDef>& soundKnobs()
{
    static const std::vector<KnobDef> k {
        { "timbre", "Timbre", 0, 1, 0.5f, false }, { "decay", "Decay", 0, 1, 0.5f, false },
        { "pitch", "Pitch", -24, 24, 0, true },     { "drive", "Drive", 0, 1, 0, false },
        { "rust", "Rust", 0, 1, 0, false },         { "space", "Space", 0, 1, 0.2f, false },
        { "chaos", "Chaos", 0, 1, 0.2f, false },    { "volume", "Volume", 0, 1, 0.8f, false } };
    return k;
}

inline const std::vector<KnobDef>& voiceKnobs()
{
    static const std::vector<KnobDef> k {
        { "gsize", "Grain", 10, 500, 90, false },   { "gpitch", "V pitch", -24, 24, 0, true },
        { "gspray", "Spray", 0, 1, 0.15f, false },  { "gcloud", "Cloud", 1, 8, 3, true },
        { "grev", "Reverse", 0, 1, 0.2f, false },   { "gscan", "Scan", 0, 1, 0, false },
        { "glevel", "Voice vol", 0, 1, 0.6f, false } };
    return k;
}

inline const std::vector<KnobDef>& beatKnobs()
{
    static const std::vector<KnobDef> k {
        { "density", "Density", 0, 1, 0.45f, false }, { "mutate", "Mutate", 0, 1, 0.2f, false },
        { "gdens", "V density", 0, 1, 0.5f, false } };
    return k;
}

inline juce::String materialId (int pad) { return "mat" + juce::String (pad + 1); }
inline juce::String soloId (int index)   { return "solo" + juce::String (index + 1); } // 9 = voice
inline const char* groove = "groove";
inline const char* run = "run";

inline juce::StringArray materialNames()
{
    juce::StringArray s;
    for (auto& m : materials()) s.add (m.name);
    return s;
}

inline juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    auto addKnobs = [&] (const std::vector<KnobDef>& defs) {
        for (auto& d : defs)
        {
            if (d.integer)
                layout.add (std::make_unique<AudioParameterInt> (ParameterID { d.id, 1 }, d.label, (int) d.min, (int) d.max, (int) d.def));
            else
                layout.add (std::make_unique<AudioParameterFloat> (ParameterID { d.id, 1 }, d.label, NormalisableRange<float> (d.min, d.max), d.def));
        }
    };
    addKnobs (soundKnobs());
    addKnobs (voiceKnobs());
    addKnobs (beatKnobs());

    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { groove, 1 }, "Groove",
                                                        StringArray { "Scrapyard", "Drum & Bass", "Half-time" }, 0));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { run, 1 }, "Run when host stopped", false));

    const auto& kit = kitMaterials (Kit::Scrapyard);
    for (int i = 0; i < numPads; ++i)
        layout.add (std::make_unique<AudioParameterChoice> (ParameterID { materialId (i), 1 },
                                                            "Pad " + String (i + 1) + " sound", materialNames(), kit[(size_t) i]));
    for (int i = 0; i <= numPads; ++i)
        layout.add (std::make_unique<AudioParameterBool> (ParameterID { soloId (i), 1 },
                                                          i == numPads ? String ("Solo voice") : "Solo pad " + String (i + 1), false));
    return layout;
}
} // namespace scrap::params
