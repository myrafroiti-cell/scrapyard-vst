#include "ModalPadVoice.h"
#include <algorithm>
#include <cmath>

namespace scrap
{
static constexpr double twoPi = 6.283185307179586;
static constexpr double pi = 3.141592653589793;

void ModalPadVoice::prepare (double sampleRate)
{
    sr = sampleRate;
    reset();
}

void ModalPadVoice::reset()
{
    mat = &materials()[0];
    for (auto& m : modes) m = {};
    age = clickLen = vel = noiseLp = crackleLp = 0;
    thumpPhase = thumpFreq = 0;
    decayMul = 1;
    grainCount = 0; grainTarget = 1; grainPeriod = 1; grainSmooth = 0;
}

void ModalPadVoice::trigger (int materialIndex, double velocity, const SoundMacros& m, Random& rng)
{
    materialIndex = std::clamp (materialIndex, 0, numMaterials - 1);
    mat = &materials()[(std::size_t) materialIndex];
    const auto& M = *mat;
    const double t = m.timbre;

    grainCount = 0;
    grainTarget = 1;
    grainPeriod = sr / std::max (M.grainRate, 0.001) * (0.5 + rng.uni());

    const double fj = std::pow (2.0, rng.noise() * m.chaos * 0.25);
    const double dj = 1.0 + rng.noise() * m.chaos * 0.5;
    const double f0 = M.f0 * m.pitchMul * fj;
    const double stretch = 0.8 + 0.5 * t;

    for (int k = 0; k < 6; ++k)
    {
        auto& md = modes[k];
        const double rk = std::pow (M.ratio[k], stretch) * (1.0 + rng.noise() * m.chaos * 0.05);
        const double fk = f0 * rk;

        if (fk < 0.45 * sr)
        {
            const double dk = M.modalDecay * m.decayMul * dj * std::pow (1.0 / (k + 1), 1.6 * (1.0 - t));
            const double r = std::exp (-6.9 / (dk * sr));
            const double w = twoPi * fk / sr;
            const double rolloff = 1.0 + (fk / 8000.0) * (fk / 8000.0);
            md.b1 = 2.0 * r * std::cos (w);
            md.b2 = -r * r;
            md.g = M.modeGain * (1.0 / (1.0 + k * (1.0 - t) * 1.2)) * (1.0 + M.tilt * k) * std::sin (w) / rolloff;
        }
        else
        {
            md = {};
        }
    }

    age = 0;
    clickLen = std::max (2.0, sr * (0.0005 - 0.0004 * t));
    grainSmooth = 1;
    vel = velocity;
    thumpPhase = 0;
    thumpFreq = M.thumpFreq * m.pitchMul * fj;
    decayMul = m.decayMul;
}

Stereo ModalPadVoice::process (double t, Random& rng)
{
    const auto& M = *mat;

    // exciter envelope
    const double att = M.attack * sr;
    double env = (att > 0 && age < att) ? age / att
                                        : std::exp (-6.9 * (age - att) / (M.noiseDecay * sr));

    // granular amplitude modulation ("grit")
    if (M.grainRate > 0)
    {
        grainCount += 1;
        if (grainCount >= grainPeriod)
        {
            grainCount = 0;
            grainPeriod = sr / M.grainRate * (0.5 + rng.uni());
            const double u = rng.uni();
            grainTarget = u * u;
        }
        grainSmooth += (grainTarget - grainSmooth) * (1.0 - std::exp (-1.0 / (0.003 * sr)));
        env *= grainSmooth;
    }

    // noise + crackle through a one-pole low-pass
    const double nz = rng.noise();
    double cr = 0;
    if (rng.uni() < M.crackle * 48000.0 / sr)
        cr = rng.noise() > 0 ? 1.0 : -1.0;

    const double fc = std::min (M.noiseCutoff * (0.5 + t), 0.45 * sr);
    const double a = 1.0 - std::exp (-twoPi * fc / sr);
    noiseLp += a * (nz - noiseLp);
    crackleLp += a * (cr * 2.0 / std::sqrt (std::max (a, 0.02)) - crackleLp);

    const double exn = (noiseLp + crackleLp) * env * vel;
    double x = exn * 0.15;
    if (age < clickLen)
        x += vel * std::sin (pi * age / clickLen) * (pi / (2.0 * clickLen));

    // resonator bank, odd partials leaning right, even partials leaning left
    double sumL = 0, sumR = 0;
    for (int k = 0; k < 6; ++k)
    {
        auto& md = modes[k];
        double y = md.b1 * md.y1 + md.b2 * md.y2 + md.g * x;
        if (std::abs (y) < 1e-12) y = 0;
        md.y2 = md.y1;
        md.y1 = y;
        const double sp = (k & 1) ? 0.35 : -0.35;
        sumL += y * (1.0 - sp);
        sumR += y * (1.0 + sp);
    }

    const double norm = 1.0 / (1.0 + 0.9 * t);
    double l = sumL * norm + M.noiseMix * exn;
    double r = sumR * norm + M.noiseMix * exn;

    // sine thump with pitch envelope and optional saturation
    if (thumpFreq > 0)
    {
        const double fr = thumpFreq * (1.0 + M.pitchEnv * std::exp (-age / (M.pitchEnvTime * sr)));
        thumpPhase += fr / sr;
        thumpPhase -= std::floor (thumpPhase);
        double th = 0.8 * vel * std::sin (twoPi * thumpPhase)
                    * std::exp (-6.9 * age / (M.thumpDecay * decayMul * sr));
        if (M.thumpDrive > 0)
            th = std::tanh (th * M.thumpDrive) / std::tanh (0.8 * M.thumpDrive) * 0.8;
        l += th;
        r += th;
    }

    age = std::min (age + 1.0, 1.0e7);
    return { l * M.outGain, r * M.outGain };
}
} // namespace scrap
