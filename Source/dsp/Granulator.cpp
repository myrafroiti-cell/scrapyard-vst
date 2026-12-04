#include "Granulator.h"
#include <algorithm>
#include <cmath>

namespace scrap
{
static constexpr double twoPi = 6.283185307179586;

static inline double wrapRange (double x, double lo, double hi)
{
    const double r = hi - lo;
    if (r <= 0) return lo;
    return lo + std::fmod (std::fmod (x - lo, r) + r, r);
}

void Granulator::prepare (double sampleRate)
{
    sr = sampleRate;
    reset();
}

void Granulator::reset()
{
    for (auto& g : grains) g = {};
}

void Granulator::burst (double amount, double start, const GrainParams& p, Random& rng)
{
    const double vl = (double) voice.size();
    if (amount <= 0 || vl <= 64) return;

    const double len = std::max (p.sizeMs * sr / 1000.0, 32.0);
    const int n = std::max (1, p.cloud);
    int made = 0;

    for (auto& g : grains)
    {
        if (made >= n) break;
        if (g.active) continue;

        double inc = std::pow (2.0, (p.pitch + rng.noise() * p.spray * 2.0) / 12.0);
        const double pos = wrapRange (start + p.scan + rng.noise() * p.spray * 0.25, 0, 1) * vl;
        if (rng.uni() < p.reverse) inc = -inc;

        g.active = true;
        g.pos = pos;
        g.inc = inc;
        g.age = 0;
        g.len = len;
        g.amp = amount / std::sqrt ((double) n);
        g.delay = made * len * 0.35 * (0.5 + rng.uni());
        g.pan = rng.noise() * 0.6;
        ++made;
    }
}

Stereo Granulator::process()
{
    Stereo out;
    const int n = (int) voice.size();
    if (n <= 64) return out;
    const double vl = (double) n;
    const float* v = voice.data();

    for (auto& g : grains)
    {
        if (! g.active) continue;
        if (g.delay > 0) { g.delay -= 1; continue; }
        if (g.age >= g.len) { g.active = false; continue; }

        const double pos = wrapRange (g.pos, 0, vl);
        int i = (int) pos;
        if (i >= n) i = n - 1;
        const double fr = pos - i;
        const double xm1 = v[(i - 1 + n) % n], x0 = v[i], x1 = v[(i + 1) % n], x2 = v[(i + 2) % n];

        // 4-point Hermite interpolation
        const double c1 = 0.5 * (x1 - xm1);
        const double c2 = xm1 - 2.5 * x0 + 2.0 * x1 - 0.5 * x2;
        const double c3 = 0.5 * (x2 - xm1) + 1.5 * (x0 - x1);
        const double s = ((c3 * fr + c2) * fr + c1) * fr + x0;

        const double w = 0.5 - 0.5 * std::cos (twoPi * g.age / g.len);
        const double a = s * w * g.amp;
        out.l += a * std::sqrt (0.5 * (1.0 - g.pan));
        out.r += a * std::sqrt (0.5 * (1.0 + g.pan));

        g.pos = pos + g.inc;
        g.age += 1;
    }
    return out;
}

int Granulator::activePositions (float* dest, int maxCount) const noexcept
{
    int c = 0;
    for (const auto& g : grains)
        if (g.active && g.delay <= 0 && c < maxCount)
            dest[c++] = (float) g.pos;
    return c;
}
} // namespace scrap
