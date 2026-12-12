#pragma once
#include <juce_core/juce_core.h>

namespace Lfo
{
    // Shapes, in the order of the lfoAmp_wave / lfoPitch_wave choice lists (append only)
    enum { sine = 0, saw = 1, square = 2, triangle = 3, sampleAndHold = 4, numShapes = 5 };

    // Deterministic random value (-1..1) for a cycle number, so every voice sharing
    // an LFO sees the same sample & hold steps without sharing state
    inline float randomForCycle (juce::int64 cycle, int seed)
    {
        auto x = (juce::uint64) cycle * 0x9E3779B97F4A7C15ull + (juce::uint64) seed * 0xD1B54A32D192ED03ull;
        x ^= x >> 31;
        x *= 0xBF58476D1CE4E5B9ull;
        x ^= x >> 29;
        return (float) ((double) (x >> 40) / 16777216.0) * 2.0f - 1.0f; // top 24 bits -> 0..1 -> -1..1
    }

    // totalPhase: LFO position in cycles, not wrapped (the integer part numbers the cycles)
    inline float value (int shape, double totalPhase, int seed)
    {
        const double cycle = std::floor (totalPhase);
        const double p = totalPhase - cycle;
        switch (shape) {
            case saw:           return (float) (2.0 * p - 1.0);
            case square:        return p < 0.5 ? 1.0f : -1.0f;
            case triangle:      return (float) (p < 0.25 ? 4.0 * p : (p < 0.75 ? 2.0 - 4.0 * p : 4.0 * p - 4.0));
            case sampleAndHold: return randomForCycle ((juce::int64) cycle, seed);
            default:            return (float) std::sin (p * juce::MathConstants<double>::twoPi);
        }
    }

    // Synced rate choices of the lfoAmp_rate / lfoPitch_rate parameters, in beats
    inline double rateInBeats (int rateIndex)
    {
        constexpr double rates[] = { 1.0, 0.5, 0.25, 0.125, 0.0625 };
        return rates[juce::jlimit (0, 4, rateIndex)];
    }
}

// One LFO as the voices see it for the current block
struct LfoParams
{
    int    shape          = Lfo::sine;
    double cyclesPerSample = 0.0;
    bool   retrigger      = false; // per-voice phase, restarted on each note
    double blockStartPhase = 0.0;  // shared phase (in cycles) at the first sample of the block
};
