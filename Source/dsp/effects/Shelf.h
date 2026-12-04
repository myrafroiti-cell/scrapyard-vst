#pragma once
#include "Common.h"
#include <algorithm>
#include <cmath>
#include <vector>

namespace scrap::fx
{
/** RBJ shelving biquad (transposed direct form II). */
class Shelf
{
public:
    enum class Type { Low, High };

    void prepare (double sampleRate, Type type, double freq, double gainDb)
    {
        const double A = std::pow (10.0, gainDb / 40.0);
        const double w = twoPi * freq / sampleRate;
        const double c = std::cos (w), al = std::sin (w) * 0.70710678, sq = 2.0 * std::sqrt (A) * al;
        double b0, b1, b2, a0, a1, a2;
        if (type == Type::Low)
        {
            b0 = A * ((A + 1) - (A - 1) * c + sq);
            b1 = 2 * A * ((A - 1) - (A + 1) * c);
            b2 = A * ((A + 1) - (A - 1) * c - sq);
            a0 = (A + 1) + (A - 1) * c + sq;
            a1 = -2 * ((A - 1) + (A + 1) * c);
            a2 = (A + 1) + (A - 1) * c - sq;
        }
        else
        {
            b0 = A * ((A + 1) + (A - 1) * c + sq);
            b1 = -2 * A * ((A - 1) + (A + 1) * c);
            b2 = A * ((A + 1) + (A - 1) * c - sq);
            a0 = (A + 1) - (A - 1) * c + sq;
            a1 = 2 * ((A - 1) - (A + 1) * c);
            a2 = (A + 1) - (A - 1) * c - sq;
        }
        nb0 = b0 / a0; nb1 = b1 / a0; nb2 = b2 / a0; na1 = a1 / a0; na2 = a2 / a0;
        reset();
    }

    void reset() { z1 = z2 = 0; }

    double process (double x) noexcept
    {
        const double y = nb0 * x + z1;
        z1 = nb1 * x - na1 * y + z2;
        z2 = nb2 * x - na2 * y;
        return y;
    }

private:
    double nb0 = 1, nb1 = 0, nb2 = 0, na1 = 0, na2 = 0, z1 = 0, z2 = 0;
};
} // namespace scrap::fx
