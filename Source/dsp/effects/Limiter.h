#pragma once
#include "DelayLine.h"
#include <algorithm>
#include <cmath>
#include <vector>

namespace scrap::fx
{
/** Look-ahead peak limiter (ceiling 0.89) followed by a soft clip at 0.95. */
class Limiter
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        lookahead = 72.0 * sampleRate / 48000.0;
        dl.setSize ((int) std::ceil (lookahead) + 8);
        dr.setSize ((int) std::ceil (lookahead) + 8);
        relEnv = std::exp (-1.0 / (0.25 * sr));
        attCoef = 1.0 - std::exp (-1.0 / (0.0007 * sr));
        relCoef = 1.0 - std::exp (-1.0 / (0.12 * sr));
        reset();
    }

    void reset() { dl.reset(); dr.reset(); env = 0; gain = 1; }

    void process (double& l, double& r) noexcept
    {
        const double peak = std::max (std::abs (l), std::abs (r));
        env = std::max (peak, env * relEnv);
        const double target = env > 0.89 ? 0.89 / env : 1.0;
        gain += (target - gain) * (target < gain ? attCoef : relCoef);

        const double ol = dl.read (lookahead) * gain;
        const double orr = dr.read (lookahead) * gain;
        dl.write (l);
        dr.write (r);
        l = softClip (ol);
        r = softClip (orr);
    }

private:
    static double softClip (double x) noexcept
    {
        const double a = std::abs (x);
        if (a < 0.95) return x;
        return (x < 0 ? -1.0 : 1.0) * (0.95 + 0.05 * std::tanh ((a - 0.95) / 0.05));
    }

    DelayLine dl, dr;
    double sr = 48000, lookahead = 72, env = 0, gain = 1, relEnv = 0, attCoef = 0, relCoef = 0;
};
} // namespace scrap::fx
