// Headless test for the DSP core (no JUCE): hits every material, runs the
// sequencer for 8 bars at 174 BPM, checks the output and writes a WAV to listen to.
#include "../Source/dsp/ScrapyardEngine.h"
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <vector>

static void writeWav (const char* path, const std::vector<float>& l, const std::vector<float>& r, int sr)
{
    std::ofstream f (path, std::ios::binary);
    auto u32 = [&] (uint32_t v) { f.write ((const char*) &v, 4); };
    auto u16 = [&] (uint16_t v) { f.write ((const char*) &v, 2); };
    const uint32_t n = (uint32_t) l.size(), bytes = n * 4;
    f.write ("RIFF", 4); u32 (36 + bytes); f.write ("WAVEfmt ", 8);
    u32 (16); u16 (1); u16 (2); u32 ((uint32_t) sr); u32 ((uint32_t) sr * 4); u16 (4); u16 (16);
    f.write ("data", 4); u32 (bytes);
    for (uint32_t i = 0; i < n; ++i)
    {
        int16_t a = (int16_t) std::lround (std::fmax (-1.f, std::fmin (1.f, l[i])) * 32767);
        int16_t b = (int16_t) std::lround (std::fmax (-1.f, std::fmin (1.f, r[i])) * 32767);
        f.write ((const char*) &a, 2); f.write ((const char*) &b, 2);
    }
}

int main (int argc, char** argv)
{
    const int sr = 48000, block = 256;
    scrap::ScrapyardEngine engine;
    engine.prepare (sr);
    scrap::EngineParams p;
    scrap::Random rng (7);
    engine.pattern().dice (p.density, p.groove, p.voiceDensity, rng);

    std::vector<float> L, R;
    std::vector<float> bl (block), br (block);
    int failures = 0;

    auto run = [&] (int samples, scrap::Transport& t, const char* label) {
        float peak = 0; bool bad = false;
        for (int done = 0; done < samples; done += block)
        {
            t.barPhase = engine.render (bl.data(), br.data(), block, p, t);
            for (int i = 0; i < block; ++i)
            {
                if (! std::isfinite (bl[i]) || ! std::isfinite (br[i])) bad = true;
                peak = std::fmax (peak, std::fmax (std::fabs (bl[i]), std::fabs (br[i])));
            }
            L.insert (L.end(), bl.begin(), bl.end());
            R.insert (R.end(), br.begin(), br.end());
        }
        const bool ok = ! bad && peak > 0.005f && peak <= 1.0f;
        if (! ok) ++failures;
        std::printf ("%-28s peak %.3f %s\n", label, peak, ok ? "ok" : (bad ? "NaN!" : "FAIL"));
    };

    // 1. every material, one hit each on pad 0
    scrap::Transport stopped;
    for (int m = 0; m < scrap::numMaterials; ++m)
    {
        p.material[0] = m;
        engine.trigger (0, 0.9);
        run (sr / 2, stopped, scrap::materials()[(size_t) m].name);
    }
    p.material = scrap::kitMaterials (scrap::Kit::Scrapyard);

    // 2. voice grain burst
    engine.trigger (scrap::ScrapyardEngine::voiceIndex, 0.9);
    run (sr / 2, stopped, "Voice burst");

    // 3. sequencer synced to a 174 BPM host, DnB kit, 8 bars
    p.material = scrap::kitMaterials (scrap::Kit::DrumAndBass);
    p.groove = 1;
    engine.pattern().dice (p.density, p.groove, p.voiceDensity, rng);
    scrap::Transport host { true, 0.0, 174.0 / 60.0 / 4.0 / sr };
    engine.restartSequence();
    run ((int) (8 * 4 * 60.0 / 174.0 * sr), host, "Sequencer 174 BPM x8 bars");

    // 4. everything cranked
    p.drive = 1; p.rust = 1; p.space = 1; p.volume = 1; p.chaos = 1;
    run (sr * 2, host, "All effects maxed");

    writeWav (argc > 1 ? argv[1] : "scrapyard_test.wav", L, R, sr);
    std::printf ("%s\n", failures ? "FAILED" : "ALL PASSED");
    return failures ? 1 : 0;
}
