#pragma once
#include "Granulator.h"
#include "Materials.h"
#include "ModalPadVoice.h"
#include "Pattern.h"
#include "Random.h"
#include "effects/DcBlocker.h"
#include "effects/Drive.h"
#include "effects/FdnReverb.h"
#include "effects/Limiter.h"
#include "effects/Rust.h"
#include "effects/Shelf.h"
#include <array>
#include <cstddef>
#include <atomic>
#include <cstdint>

namespace scrap
{
/** Everything the engine reads each block. Plain values: the plugin layer fills it from its parameters. */
struct EngineParams
{
    // sound
    double timbre = 0.5, decay = 0.5, pitch = 0, drive = 0, rust = 0, space = 0.2, chaos = 0.2, volume = 0.8;
    // beat
    double density = 0.45, mutate = 0.2, voiceDensity = 0.5;
    int groove = 0;
    // voice granulator
    GrainParams grain;
    double voiceLevel = 0.6;
    // pads
    std::array<int, numPads> material { 0, 8, 16, 3, 4, 9, 6, 2 };
    std::array<bool, numPads + 1> solo {};   // index 8 = voice
};

/** Where the step sequencer is. barPhase runs 0..1 over one bar of sixteen 16th notes. */
struct Transport
{
    bool   running = false;
    double barPhase = 0;
    double phasePerSample = 0;
};

/** The complete instrument: 8 modal pads + voice granulator + 16-step pattern + master bus.
    Pure C++ with no JUCE dependency, so it can be tested or hosted anywhere. */
class ScrapyardEngine
{
public:
    static constexpr int voiceIndex = numPads; // trigger index of the voice-grain burst

    ScrapyardEngine();

    void prepare (double sampleRate);
    void reset();

    /** Queue a hit, applied on the next rendered sample. index 0..7 = pads, 8 = voice burst. */
    void trigger (int index, double velocity) noexcept;

    /** Restart the sequencer from the top of the bar on the next step change. */
    void restartSequence() noexcept { prevStep = -1; }

    /** Render `n` stereo samples. Returns the transport phase after the block. */
    double render (float* left, float* right, int n, const EngineParams& p, Transport t) noexcept;

    Pattern& pattern() noexcept { return pat; }
    Granulator& granulator() noexcept { return grains; }

    // read by the editor
    int currentStep() const noexcept { return uiStep.load (std::memory_order_relaxed); }
    uint32_t hitCount (int index) const noexcept { return uiHits[(std::size_t) index].load (std::memory_order_relaxed); }

private:
    void renderSample (double barPhase, bool running, const EngineParams& p, double& outL, double& outR) noexcept;

    double sr = 48000.0;
    Random rng { 0xC0FFEEu };
    Pattern pat;
    std::array<ModalPadVoice, numPads> pads;
    Granulator grains;

    fx::Drive drive;
    fx::Rust rust;
    fx::FdnReverb reverb;
    fx::DcBlocker dcL, dcR;
    fx::Shelf lowL, lowR, highL, highR;
    fx::Limiter limiter;

    std::array<double, numPads + 1> pending {};
    std::array<double, numPads + 1> soloGain {};
    int prevStep = -1;
    double soloCoef = 0.0015;

    std::atomic<int> uiStep { -1 };
    std::array<std::atomic<uint32_t>, numPads + 1> uiHits {};
};
} // namespace scrap
