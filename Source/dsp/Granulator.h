#pragma once
#include "ModalPadVoice.h"
#include "Random.h"
#include <vector>

namespace scrap
{
struct GrainParams
{
    double sizeMs  = 90;   // 10..500
    double pitch   = 0;    // semitones
    double spray   = 0.15; // 0..1  position + pitch scatter
    int    cloud   = 3;    // grains per burst, 1..8
    double reverse = 0.2;  // probability of a reversed grain
    double scan    = 0;    // 0..1  offset into the buffer
};

/** Bursts of Hann-windowed grains read from a mono "voice" buffer. */
class Granulator
{
public:
    static constexpr int maxGrains = 24;

    void prepare (double sampleRate);
    void reset();

    /** The voice buffer. Swap in a new one only from the audio thread (or while not processing). */
    std::vector<float>& buffer() noexcept { return voice; }

    /** Starts a burst of grains at normalised position `start` (0..1) with amplitude `amount`. */
    void burst (double amount, double start, const GrainParams& p, Random& rng);

    Stereo process();

    /** Read-only positions of the sounding grains, in samples (for display). */
    int activePositions (float* dest, int maxCount) const noexcept;

private:
    struct Grain { bool active = false; double pos = 0, inc = 1, age = 0, len = 0, amp = 0, delay = 0, pan = 0; };

    double sr = 48000.0;
    std::vector<float> voice;
    Grain grains[maxGrains];
};
} // namespace scrap
