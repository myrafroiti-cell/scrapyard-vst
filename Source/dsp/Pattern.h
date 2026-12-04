#pragma once
#include "Materials.h"
#include "Random.h"
#include <array>
#include <atomic>
#include <cstddef>

namespace scrap
{
/** The 16-step pattern: 8 pad rows plus one voice-grain row.
    Every cell is an atomic float, so the editor can draw it and edit it while the
    audio thread reads and mutates it, without locks. A value of 0 means the step is off;
    otherwise it is the hit velocity. Voice steps also carry a start position (0..1). */
class Pattern
{
public:
    static constexpr int steps = 16;

    float pad (int step, int row) const noexcept           { return padCells[idx (step, row)].load (std::memory_order_relaxed); }
    void  setPad (int step, int row, float v) noexcept      { padCells[idx (step, row)].store (v, std::memory_order_relaxed); }
    float voice (int step) const noexcept                   { return voiceVel[(std::size_t) step].load (std::memory_order_relaxed); }
    float voiceStart (int step) const noexcept              { return voicePos[(std::size_t) step].load (std::memory_order_relaxed); }
    void  setVoice (int step, float vel, float start) noexcept
    {
        voiceVel[(std::size_t) step].store (vel, std::memory_order_relaxed);
        voicePos[(std::size_t) step].store (start, std::memory_order_relaxed);
    }

    void clear() noexcept;

    /** New random beat, biased towards the chosen groove (0 Scrapyard, 1 Drum & Bass, 2 Half-time). */
    void dice (double density, int groove, double voiceDensity, Random& rng) noexcept;

    /** New random voice-grain row only ("Chop voice"). */
    void diceVoice (double voiceDensity, Random& rng) noexcept;

    /** Small random changes, applied once per bar while playing. */
    void mutate (double amount, double density, int groove, Random& rng) noexcept;

private:
    static std::size_t idx (int step, int row) noexcept { return (std::size_t) (step * numPads + row); }
    float rollPad (int step, int row, double density, int groove, Random& rng) const noexcept;

    std::array<std::atomic<float>, steps * numPads> padCells {};
    std::array<std::atomic<float>, steps> voiceVel {};
    std::array<std::atomic<float>, steps> voicePos {};
};
} // namespace scrap
