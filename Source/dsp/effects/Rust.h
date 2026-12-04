#pragma once
#include "Common.h"
#include <algorithm>
#include <cmath>
#include <vector>

namespace scrap::fx
{
/** Ring modulator that rises in pitch with the amount, plus sample-and-hold
    decimation in the top half of the range. */
class Rust
{
public:
    void prepare (double sampleRate) { sr = sampleRate; reset(); }
    void reset() { phase = 0; count = 0; holdL = holdR = 0; }

    void process (double& l, double& r, double rust) noexcept
    {
        phase += 40.0 * std::pow (2.0, rust * 6.0) / sr;
        phase -= std::floor (phase);
        const double rm = std::sin (twoPi * phase);
        const double m = rust * 0.85;
        l += (l * rm - l) * m;
        r += (r * rm - r) * m;

        const int holdN = 1 + (int) std::floor (std::max (rust - 0.5, 0.0) * 30.0);
        if (++count >= holdN) { count = 0; holdL = l; holdR = r; }
        l = holdL;
        r = holdR;
    }

private:
    double sr = 48000, phase = 0, holdL = 0, holdR = 0;
    int count = 0;
};
} // namespace scrap::fx
