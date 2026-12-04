#pragma once
#include <algorithm>
#include <cmath>
#include <vector>

namespace scrap::fx
{
/** tanh saturation, blended in quickly over the first 20% of the knob. */
class Drive
{
public:
    void process (double& l, double& r, double drive) const noexcept
    {
        if (drive <= 0) return;
        const double g = 1.0 + drive * 15.0;
        const double m = std::min (drive * 5.0, 1.0);
        l += (std::tanh (l * g) * 0.6 - l) * m;
        r += (std::tanh (r * g) * 0.6 - r) * m;
    }
};
} // namespace scrap::fx
