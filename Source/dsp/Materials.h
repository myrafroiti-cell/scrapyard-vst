#pragma once
#include <array>

namespace scrap
{
/** One sound recipe: a bank of six damped resonators excited by filtered noise,
    a click, optional crackle and grain modulation, plus an optional sine "thump". */
struct Material
{
    const char* name;
    const char* description;
    double f0;            // base frequency of the resonator bank (Hz)
    double modalDecay;    // resonator decay (s)
    double ratio[6];      // partial ratios
    double noiseDecay;    // exciter noise decay (s)
    double noiseCutoff;   // exciter low-pass (Hz)
    double noiseMix;      // how much raw exciter goes to the output
    double crackle;       // crackle density (events per sample at 48 kHz)
    double thumpFreq;     // sine thump frequency (Hz), 0 = off
    double thumpDecay;    // sine thump decay (s)
    double modeGain;      // resonator input gain
    double attack;        // exciter attack (s)
    double outGain;       // output level
    double grainRate;     // granular amplitude modulation rate (Hz), 0 = off
    double pitchEnv;      // thump pitch-envelope depth
    double pitchEnvTime;  // thump pitch-envelope time (s)
    double thumpDrive;    // thump saturation, 0 = clean
    double tilt;          // per-partial gain tilt
};

constexpr int numMaterials = 24;
constexpr int numPads = 8;

const std::array<Material, numMaterials>& materials();

/** Factory kits: material index for each of the 8 pads. */
enum class Kit { Scrapyard = 0, DrumAndBass = 1, HalfTime = 2 };
const std::array<int, numPads>& kitMaterials (Kit kit);

/** Stereo position of each pad, -1 (left) .. +1 (right). */
double padPan (int pad);
} // namespace scrap
