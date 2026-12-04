#include "ScrapyardEngine.h"
#include "Babble.h"
#include <algorithm>
#include <cmath>

namespace scrap
{
ScrapyardEngine::ScrapyardEngine()
{
    soloGain.fill (1.0);
}

void ScrapyardEngine::prepare (double sampleRate)
{
    sr = sampleRate;
    for (auto& v : pads) v.prepare (sr);
    grains.prepare (sr);
    rust.prepare (sr);
    reverb.prepare (sr);
    lowL.prepare (sr, fx::Shelf::Type::Low, 110, 6);
    lowR.prepare (sr, fx::Shelf::Type::Low, 110, 6);
    highL.prepare (sr, fx::Shelf::Type::High, 5000, -5);
    highR.prepare (sr, fx::Shelf::Type::High, 5000, -5);
    limiter.prepare (sr);
    // the original smoothing constant was tuned at 48 kHz; keep the same time constant at any rate
    soloCoef = 1.0 - std::pow (1.0 - 0.0015, 48000.0 / sr);
    if (grains.buffer().empty())
        grains.buffer() = makeBabble (sr);
    reset();
}

void ScrapyardEngine::reset()
{
    for (auto& v : pads) v.reset();
    grains.reset();
    rust.reset();
    reverb.reset();
    dcL.reset(); dcR.reset();
    lowL.reset(); lowR.reset(); highL.reset(); highR.reset();
    limiter.reset();
    pending.fill (0);
    prevStep = -1;
}

void ScrapyardEngine::trigger (int index, double velocity) noexcept
{
    if (index >= 0 && index <= numPads)
        pending[(std::size_t) index] = std::max (pending[(std::size_t) index], velocity);
}

double ScrapyardEngine::render (float* left, float* right, int n, const EngineParams& p, Transport t) noexcept
{
    double phase = t.barPhase;
    for (int i = 0; i < n; ++i)
    {
        double l, r;
        renderSample (phase, t.running, p, l, r);
        left[i] = (float) l;
        right[i] = (float) r;
        if (t.running)
        {
            phase += t.phasePerSample;
            if (phase >= 1.0) phase -= 1.0;
        }
    }
    uiStep.store (t.running ? prevStep : -1, std::memory_order_relaxed);
    return phase;
}

void ScrapyardEngine::renderSample (double barPhase, bool running, const EngineParams& p,
                                    double& outL, double& outR) noexcept
{
    // ---- sequencer --------------------------------------------------------
    const int step = std::clamp ((int) std::floor (barPhase * 16), 0, 15);
    const bool newStep = running && step != prevStep;

    if (running && step < prevStep)
        pat.mutate (p.mutate, p.density, p.groove, rng);

    std::array<double, numPads + 1> trig = pending;
    pending.fill (0);
    double grainStart = rng.uni();

    if (newStep)
    {
        for (int q = 0; q < numPads; ++q)
            if (const double v = pat.pad (step, q); v > 0)
                trig[(std::size_t) q] = std::max (trig[(std::size_t) q], v);

        if (const double v = pat.voice (step); v > 0)
        {
            trig[voiceIndex] = std::max (trig[voiceIndex], v);
            grainStart = pat.voiceStart (step);
        }
    }
    if (running) prevStep = step;

    // ---- pads -------------------------------------------------------------
    const SoundMacros macros { p.timbre, std::pow (2.0, (p.decay - 0.5) * 4.0), std::pow (2.0, p.pitch / 12.0), p.chaos };
    bool anySolo = false;
    for (bool s : p.solo) anySolo = anySolo || s;

    double sumL = 0, sumR = 0;
    for (int i = 0; i < numPads; ++i)
    {
        if (trig[(std::size_t) i] > 0)
        {
            pads[(std::size_t) i].trigger (p.material[(std::size_t) i], trig[(std::size_t) i], macros, rng);
            uiHits[(std::size_t) i].fetch_add (1, std::memory_order_relaxed);
        }

        const Stereo v = pads[(std::size_t) i].process (p.timbre, rng);
        const double target = (! anySolo || p.solo[(std::size_t) i]) ? 1.0 : 0.0;
        auto& g = soloGain[(std::size_t) i];
        g += (target - g) * soloCoef;
        const double pan = padPan (i);
        sumL += v.l * std::sqrt (0.5 * (1.0 - pan)) * g;
        sumR += v.r * std::sqrt (0.5 * (1.0 + pan)) * g;
    }

    // ---- voice granulator -------------------------------------------------
    if (trig[voiceIndex] > 0)
    {
        grains.burst (trig[voiceIndex], grainStart, p.grain, rng);
        uiHits[voiceIndex].fetch_add (1, std::memory_order_relaxed);
    }
    {
        const Stereo gv = grains.process();
        const double target = (! anySolo || p.solo[voiceIndex]) ? 1.0 : 0.0;
        auto& g = soloGain[voiceIndex];
        g += (target - g) * soloCoef;
        const double lvl = p.voiceLevel * p.voiceLevel * 3.0 * g;
        sumL += gv.l * lvl;
        sumR += gv.r * lvl;
    }

    // ---- master bus -------------------------------------------------------
    double L = sumL * 0.5, R = sumR * 0.5;
    drive.process (L, R, p.drive);
    rust.process (L, R, p.rust);
    reverb.process (L, R, p.space);

    L = highL.process (lowL.process (dcL.process (L)));
    R = highR.process (lowR.process (dcR.process (R)));

    const double vol = p.volume * p.volume * 2.2;
    L *= vol;
    R *= vol;
    limiter.process (L, R);

    outL = L;
    outR = R;
}
} // namespace scrap
