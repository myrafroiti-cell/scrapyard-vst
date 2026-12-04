#pragma once
#include <cstdint>

namespace scrap
{
/** Small, allocation-free xorshift generator, safe to use on the audio thread.
    Each thread that needs randomness owns its own instance. */
class Random
{
public:
    explicit Random (uint32_t seed = 0x9E3779B9u) : state (seed ? seed : 1u) {}

    void seed (uint32_t s) noexcept { state = s ? s : 1u; }

    uint32_t next() noexcept
    {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        return state;
    }

    /** Uniform in [0, 1). */
    double uni() noexcept { return (next() >> 8) * (1.0 / 16777216.0); }

    /** Uniform in [-1, 1). */
    double noise() noexcept { return uni() * 2.0 - 1.0; }

private:
    uint32_t state;
};
} // namespace scrap
