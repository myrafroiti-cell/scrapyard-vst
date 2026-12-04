#pragma once
#include <algorithm>
#include <cmath>
#include <vector>

namespace scrap::fx
{
/** One-pole DC blocker. */
class DcBlocker
{
public:
    void reset() { x1 = y1 = 0; }
    double process (double x) noexcept { const double y = x - x1 + 0.995 * y1; x1 = x; y1 = y; return y; }
private:
    double x1 = 0, y1 = 0;
};
} // namespace scrap::fx
