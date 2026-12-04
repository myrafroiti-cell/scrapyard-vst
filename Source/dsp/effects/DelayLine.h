#pragma once
#include <algorithm>
#include <cmath>
#include <vector>

namespace scrap::fx
{
/** Fractional delay line (linear interpolation). Read before write each sample. */
class DelayLine
{
public:
    void setSize (int n) { buf.assign ((size_t) std::max (n, 4), 0.0); w = 0; }
    void reset() { std::fill (buf.begin(), buf.end(), 0.0); w = 0; }

    double read (double delay) const noexcept
    {
        const int n = (int) buf.size();
        const double p = (double) w - delay;
        const int i = (int) std::floor (p);
        const double f = p - i;
        const double a = buf[(size_t) (((i % n) + n) % n)];
        const double b = buf[(size_t) ((((i + 1) % n) + n) % n)];
        return a * (1.0 - f) + b * f;
    }

    void write (double x) noexcept
    {
        w = (w + 1) % (int) buf.size();
        buf[(size_t) w] = x;
    }

private:
    std::vector<double> buf = std::vector<double> (4, 0.0);
    int w = 0;
};
} // namespace scrap::fx
