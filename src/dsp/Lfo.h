#pragma once
#include <juce_core/juce_core.h>

// LFO shapes. The LFOs themselves are still global and hard-wired to amp and pitch;
// they become per-voice modulation sources in phase 3 (see ROADMAP.md).
namespace Lfo
{
    // phase 0..1 -> value -1..1. waveType: 0 sine, 1 saw, 2 square
    inline float shape (double phase, int waveType)
    {
        switch (waveType) {
            case 1:  return (float) (2.0 * phase - 1.0);
            case 2:  return phase < 0.5 ? 1.0f : -1.0f;
            default: return (float) std::sin (phase * juce::MathConstants<double>::twoPi);
        }
    }

    // Rate choices of the lfoAmp_rate / lfoPitch_rate parameters, in beats
    inline double rateInBeats (int rateIndex)
    {
        constexpr double rates[] = { 1.0, 0.5, 0.25, 0.125, 0.0625 };
        return rates[juce::jlimit (0, 4, rateIndex)];
    }
}
