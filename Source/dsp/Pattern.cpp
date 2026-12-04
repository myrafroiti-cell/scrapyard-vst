#include "Pattern.h"
#include <algorithm>
#include <cmath>

namespace scrap
{
namespace
{
/** Hit likelihood per step, for each pad row in each groove: bias[groove][row][step]. */
struct BiasTable
{
    double v[3][numPads][16];

    static void fill (double* row, double base) { std::fill (row, row + 16, base); }
    static void repeat (double* row, std::initializer_list<double> cycle)
    {
        const std::size_t n = cycle.size();
        for (std::size_t s = 0; s < 16; ++s) row[s] = *(cycle.begin() + (s % n));
    }
    static void accents (double* row, double base, std::initializer_list<std::pair<int, double>> hits)
    {
        fill (row, base);
        for (auto [s, val] : hits) row[s] = val;
    }

    BiasTable()
    {
        // Groove 0: Scrapyard
        repeat (v[0][0], { 0.5, 0.6, 1.4, 0.6 });
        { const double r[16] { 0.7, 0.45, 0.45, 0.7, 0.45, 0.45, 1.2, 0.45, 0.45, 0.7, 0.45, 0.45, 0.7, 0.45, 1.2, 0.7 };
          std::copy (r, r + 16, v[0][1]); }
        repeat (v[0][2], { 2.2, 0.25, 0.25, 0.25, 1.8, 0.25, 0.25, 0.25 });
        repeat (v[0][3], { 0.7, 1.4 });
        repeat (v[0][4], { 0.8, 0.8, 0.8, 1.3 });
        accents (v[0][5], 0.2, { { 4, 1.5 }, { 12, 1.5 } });
        accents (v[0][6], 0.3, { { 14, 1.2 } });
        accents (v[0][7], 0.12, { { 0, 1.2 }, { 8, 0.6 } });

        // Groove 1: Drum & Bass
        repeat (v[1][0], { 1.8, 1.1 });
        accents (v[1][1], 0.15, { { 7, 1.0 }, { 9, 1.0 }, { 15, 1.0 } });
        accents (v[1][2], 0.06, { { 0, 2.5 }, { 2, 0.3 }, { 6, 0.25 }, { 10, 2.2 }, { 11, 0.4 } });
        accents (v[1][3], 0.08, { { 6, 1.0 }, { 14, 1.0 } });
        fill (v[1][4], 0.6);
        accents (v[1][5], 0.05, { { 4, 3.0 }, { 12, 3.0 } });
        accents (v[1][6], 0.04, { { 0, 2.5 }, { 10, 1.0 } });
        accents (v[1][7], 0.12, { { 15, 0.8 } });

        // Groove 2: Half-time
        repeat (v[2][0], { 0.9, 0.04, 0.25, 0.04 });
        accents (v[2][1], 0.03, { { 6, 0.5 }, { 14, 0.5 } });
        accents (v[2][2], 0.02, { { 0, 2.5 }, { 3, 0.2 }, { 11, 0.5 } });
        accents (v[2][3], 0.02, { { 12, 0.5 } });
        fill (v[2][4], 0.08);
        accents (v[2][5], 0.02, { { 8, 3.0 } });
        accents (v[2][6], 0.02, { { 0, 1.5 } });
        accents (v[2][7], 0.02, { { 4, 0.3 } });
    }
};

const BiasTable& bias()
{
    static const BiasTable table;
    return table;
}
} // namespace

void Pattern::clear() noexcept
{
    for (auto& c : padCells) c.store (0, std::memory_order_relaxed);
    for (auto& c : voiceVel) c.store (0, std::memory_order_relaxed);
}

float Pattern::rollPad (int step, int row, double density, int groove, Random& rng) const noexcept
{
    groove = std::clamp (groove, 0, 2);
    const double u = rng.uni();
    const double p = std::clamp (density * bias().v[groove][row][step], 0.0, 0.97);
    return u < p ? (float) (0.55 + 0.45 * rng.uni()) : 0.0f;
}

void Pattern::dice (double density, int groove, double voiceDensity, Random& rng) noexcept
{
    for (int s = 0; s < steps; ++s)
        for (int q = 0; q < numPads; ++q)
            setPad (s, q, rollPad (s, q, density, groove, rng));
    diceVoice (voiceDensity, rng);
}

void Pattern::diceVoice (double voiceDensity, Random& rng) noexcept
{
    for (int s = 0; s < steps; ++s)
    {
        const double u = rng.uni();
        const double p = std::clamp (voiceDensity * ((s & 1) ? 0.9 : 0.6), 0.0, 0.95);
        const float vel = u < p ? (float) (0.6 + 0.4 * rng.uni()) : 0.0f;
        setVoice (s, vel, (float) rng.uni());
    }
}

void Pattern::mutate (double amount, double density, int groove, Random& rng) noexcept
{
    if (amount <= 0) return;

    const int flips = (int) std::floor (amount * 6 + rng.uni());
    for (int i = 0; i < std::min (flips, 7); ++i)
    {
        const int s = std::clamp ((int) std::floor (rng.uni() * 16), 0, 15);
        const int q = std::clamp ((int) std::floor (rng.uni() * 8), 0, 7);
        setPad (s, q, rollPad (s, q, density, groove, rng));
    }

    if (rng.uni() < amount)
    {
        const int s = std::clamp ((int) std::floor (rng.uni() * 16), 0, 15);
        voicePos[(std::size_t) s].store ((float) rng.uni(), std::memory_order_relaxed);
    }
}
} // namespace scrap
