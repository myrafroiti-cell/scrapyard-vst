#pragma once
#include "Materials.h"
#include "Random.h"

namespace scrap
{
/** Per-trigger macro settings shared by all pads. */
struct SoundMacros
{
    double timbre   = 0.5;  // 0..1  brightness / partial stretch
    double decayMul = 1.0;  // multiplier from the Decay knob
    double pitchMul = 1.0;  // multiplier from the Pitch knob
    double chaos    = 0.2;  // 0..1  per-hit randomisation
};

struct Stereo { double l = 0, r = 0; };

/** One pad: modal resonator bank + noise/click exciter + crackle + grain AM + sine thump. */
class ModalPadVoice
{
public:
    void prepare (double sampleRate);
    void reset();

    void trigger (int materialIndex, double velocity, const SoundMacros& m, Random& rng);

    /** Renders one sample (already scaled by the material's output gain). */
    Stereo process (double timbre, Random& rng);

private:
    struct Mode { double b1 = 0, b2 = 0, g = 0, y1 = 0, y2 = 0; };

    double sr = 48000.0;
    const Material* mat = nullptr;

    Mode modes[6];
    double age = 0, clickLen = 0, vel = 0, noiseLp = 0, crackleLp = 0;
    double thumpPhase = 0, thumpFreq = 0, decayMul = 1;
    double grainCount = 0, grainTarget = 1, grainPeriod = 1, grainSmooth = 0;
};
} // namespace scrap
