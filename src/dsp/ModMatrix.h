#pragma once
#include <juce_core/juce_core.h>

// Modulation sources. LFOs are bipolar (-1..1), the others unipolar (0..1).
namespace ModSource
{
    enum { modEnv, lfo1, lfo2, velocity, modWheel, aftertouch, count };
    inline bool isBipolar (int source) { return source == lfo1 || source == lfo2; }
}

// Modulation destinations. Saved in host projects as choice indices:
// append new ones at the end, never reorder (see CLAUDE.md).
namespace ModDest
{
    enum {
        none,
        pitch, osc1Pitch, osc2Pitch, osc3Pitch,
        osc1Volume, osc2Volume, osc3Volume,
        osc1PulseWidth, osc2PulseWidth, osc3PulseWidth,
        fm,
        hpCutoff, lpCutoff, lpResonance,
        amp, pan,
        count
    };
    juce::StringArray names(); // display names, in enum order

    // Scaling of a full (100 %) amount
    constexpr float pitchSemitones   = 12.0f;
    constexpr float pulseWidthRange  = 0.45f;
    constexpr float cutoffOctaves    = 10.0f;
}

// The fixed set of slots: each belongs to one source
namespace ModSlots
{
    constexpr int count = 9;
    struct Info { int source; int indexInSource; };
    constexpr Info table[count] = {
        { ModSource::modEnv, 0 },   { ModSource::modEnv, 1 },
        { ModSource::lfo1, 0 },     { ModSource::lfo1, 1 },
        { ModSource::lfo2, 0 },     { ModSource::lfo2, 1 },
        { ModSource::modWheel, 0 }, { ModSource::velocity, 0 }, { ModSource::aftertouch, 0 },
    };
    // Slot number of a source's n-th slot, -1 if it has none
    constexpr int find (int source, int indexInSource)
    {
        for (int i = 0; i < count; ++i)
            if (table[i].source == source && table[i].indexInSource == indexInSource)
                return i;
        return -1;
    }
}

// Destination and amount of every slot, set once per block.
// For LFO slots the amount already includes the LFO's depth.
struct ModRouting
{
    int   destination[ModSlots::count] = {};
    float amount     [ModSlots::count] = {};
};

// Result of the matrix for one voice at one moment
struct ModValues
{
    float dest[ModDest::count] = {}; // summed amount x source value per destination (amp unused)
    float ampMultiplier = 1.0f;      // 0..1
};

namespace ModMatrix
{
    // sources: current value of each ModSource
    void compute (const ModRouting& routing, const float (&sources)[ModSource::count], ModValues& out);
}
