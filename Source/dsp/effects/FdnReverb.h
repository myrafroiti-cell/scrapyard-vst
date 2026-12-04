#pragma once
#include "DelayLine.h"
#include <algorithm>
#include <cmath>
#include <vector>

namespace scrap::fx
{
/** 8-line feedback delay network with a Hadamard mixing matrix and damping. */
class FdnReverb
{
public:
    void prepare (double sampleRate)
    {
        scale = sampleRate / 48000.0;
        for (auto& d : lines) d.setSize ((int) std::ceil (2600 * scale) + 8);
        reset();
    }

    void reset()
    {
        for (auto& d : lines) d.reset();
        std::fill (std::begin (lp), std::end (lp), 0.0);
    }

    /** Adds the wet signal to l and r. */
    void process (double& l, double& r, double space) noexcept
    {
        static constexpr double taps[8] { 1123, 1291, 1453, 1621, 1847, 2063, 2297, 2531 };
        const double in = (l + r) * 0.18;
        const double fb = 0.76 + 0.17 * space;
        const double damp = 0.32;

        double raw[8];
        for (int i = 0; i < 8; ++i)
        {
            raw[i] = lines[i].read (taps[i] * scale);
            lp[i] += damp * (raw[i] - lp[i]);
        }

        // 8x8 Hadamard transform of the damped taps
        const double b0 = lp[0] + lp[1], b1 = lp[0] - lp[1], b2 = lp[2] + lp[3], b3 = lp[2] - lp[3];
        const double b4 = lp[4] + lp[5], b5 = lp[4] - lp[5], b6 = lp[6] + lp[7], b7 = lp[6] - lp[7];
        const double c0 = b0 + b2, c2 = b0 - b2, c1 = b1 + b3, c3 = b1 - b3;
        const double c4 = b4 + b6, c6 = b4 - b6, c5 = b5 + b7, c7 = b5 - b7;
        const double s = 0.35355339 * fb;

        lines[0].write ( in + (c0 + c4) * s);
        lines[1].write (-in + (c1 + c5) * s);
        lines[2].write ( in + (c2 + c6) * s);
        lines[3].write (-in + (c3 + c7) * s);
        lines[4].write ( in + (c0 - c4) * s);
        lines[5].write (-in + (c1 - c5) * s);
        lines[6].write ( in + (c2 - c6) * s);
        lines[7].write (-in + (c3 - c7) * s);

        const double wl = (raw[0] + raw[2] + raw[4] + raw[6]) * 0.5;
        const double wr = (raw[1] + raw[3] + raw[5] + raw[7]) * 0.5;
        l += wl * space * 1.2;
        r += wr * space * 1.2;
    }

private:
    DelayLine lines[8];
    double lp[8] {};
    double scale = 1.0;
};
} // namespace scrap::fx
