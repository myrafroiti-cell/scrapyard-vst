#include "Babble.h"
#include "Random.h"
#include <algorithm>
#include <cmath>

namespace scrap
{
std::vector<float> makeBabble (double sr, unsigned seed)
{
    static constexpr double pi = 3.141592653589793;
    static constexpr double vowels[6][3] { { 730, 1090, 2440 }, { 270, 2290, 3010 }, { 300, 870, 2240 },
                                           { 530, 1840, 2480 }, { 660, 1720, 2410 }, { 440, 1020, 2240 } };
    Random rng (seed);
    const int n = (int) std::floor (sr * 3);
    std::vector<float> out ((std::size_t) n);
    double st[3][2] {};
    double ph = 0;
    int vi = 0;
    const int syllable = std::max (1, (int) std::floor (sr * 0.22));

    for (int i = 0; i < n; ++i)
    {
        const double t = i / sr;
        if (i % syllable == 0)
            vi = (vi + 1 + (int) std::floor (rng.uni() * 4)) % 6;

        const double f0 = 105 + 35 * std::sin (t * 2.1) + 20 * std::sin (t * 7.3);
        ph += f0 / sr;
        double src = 0;
        if (ph >= 1) { ph -= 1; src = 1; }
        src += rng.noise() * 0.03;

        const double syl = std::pow (std::max (0.0, std::sin (pi * std::fmod (t * 4.5, 1.0))), 0.6)
                           * (std::fmod (t, 1.4) < 1.15 ? 1.0 : 0.05);
        double y = 0;
        for (int k = 0; k < 3; ++k)
        {
            const double r = std::exp (-pi * (60 + k * 40) / sr);
            const double w = 2 * pi * vowels[vi][k] / sr;
            const double o = (1 - r) * src + 2 * r * std::cos (w) * st[k][0] - r * r * st[k][1];
            st[k][1] = st[k][0];
            st[k][0] = o;
            y += o / (k + 1);
        }
        out[(std::size_t) i] = (float) (y * syl);
    }

    float peak = 0;
    for (float v : out) peak = std::max (peak, std::abs (v));
    if (peak > 0)
        for (auto& v : out) v *= 0.9f / peak;
    return out;
}
} // namespace scrap
